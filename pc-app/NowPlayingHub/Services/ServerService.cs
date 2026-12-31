using System.Net.Http;
using System.Text.Json;

namespace NowPlayingHub;

/// <summary>
/// Relais entre le serveur domestique et la carte : lit son API d'état (lecture seule, port 8090) et envoie un résumé.
/// Relevé toutes les 5 s quand la page est affichée sur la carte, sinon toutes les 30 s.
/// </summary>
public sealed class ServerService
{
    readonly AppConfig _cfg;
    readonly EspClient _esp;
    readonly SyncService _sync;
    readonly HttpClient _http = new(new HttpClientHandler { UseProxy = false }) { Timeout = TimeSpan.FromSeconds(6), MaxResponseContentBufferSize = 2_000_000 };
    readonly SemaphoreSlim _wake = new(0, 1);

    public string StatusText { get; private set; } = "";

    // Temps de réponse de chaque site : une mesure par minute, les 30 dernières gardées.
    sealed class Probe { public int Http; public readonly List<int> Ms = new(); }
    readonly Dictionary<string, Probe> _probes = new();
    DateTime _probedAt = DateTime.MinValue;

    async Task ProbeAsync(JsonElement status, Uri server, CancellationToken ct)
    {
        if ((DateTime.UtcNow - _probedAt).TotalSeconds < 60) return;
        _probedAt = DateTime.UtcNow;
        var targets = Props(status, "projets")
            .Select(p => (p.Name, Url: Uri.TryCreate(Str(p.Value, "adresse"), UriKind.Absolute, out var u) && u.Host == server.Host ? u : null)).ToList();
        foreach (var gone in _probes.Keys.Except(targets.Select(t => t.Name)).ToList()) _probes.Remove(gone);
        await Task.WhenAll(targets.Where(t => t.Url != null).Select(async t =>
        {
            int http = -1, ms = -1;
            var sw = System.Diagnostics.Stopwatch.StartNew();
            try
            {
                using var r = await _http.GetAsync(t.Url, HttpCompletionOption.ResponseHeadersRead, ct);
                http = (int)r.StatusCode; ms = (int)Math.Min(sw.ElapsedMilliseconds, 9999);
            }
            catch (Exception) when (!ct.IsCancellationRequested) { }
            lock (_probes)
            {
                if (!_probes.TryGetValue(t.Name, out var p)) _probes[t.Name] = p = new Probe();
                p.Http = http; p.Ms.Add(ms);
                if (p.Ms.Count > 30) p.Ms.RemoveAt(0);
            }
        }));
    }

    public ServerService(AppConfig cfg, EspClient esp, SyncService sync) { _cfg = cfg; _esp = esp; _sync = sync; }

    public void Refresh() { try { _wake.Release(); } catch (SemaphoreFullException) { } }

    /// Accepte « 192.168.1.50 », « 192.168.1.50:8090 » ou une adresse http complète.
    public static Uri? ParseAddress(string? text)
    {
        var s = (text ?? "").Trim();
        if (s.Length == 0) return null;
        if (!s.Contains("://")) s = "http://" + s;
        if (!Uri.TryCreate(s, UriKind.Absolute, out var u) || u.Scheme is not ("http" or "https")) return null;
        var b = new UriBuilder(u);
        if (u.IsDefaultPort && u.Scheme == "http" && !s[7..].Contains(":80")) b.Port = 8090;
        if (b.Path is "" or "/") b.Path = "/api/statut";
        return b.Uri;
    }

    public async Task RunAsync(CancellationToken ct)
    {
        bool sentOff = false, failed = false;
        while (!ct.IsCancellationRequested)
        {
            var url = ParseAddress(_cfg.ServerAddress);
            try
            {
                if (url == null)
                {
                    StatusText = "";
                    if (!sentOff && _sync.EspOnline) sentOff = await _esp.PostServerAsync(new { on = false });
                }
                else
                {
                    sentOff = false;
                    object payload;
                    try
                    {
                        using var doc = JsonDocument.Parse(await _http.GetStringAsync(url, ct));
                        await ProbeAsync(doc.RootElement, url, ct);
                        payload = Summary(doc.RootElement, url.Host, out var text);
                        StatusText = text;
                        failed = false;
                    }
                    catch (Exception e) when (!ct.IsCancellationRequested)
                    {
                        if (!failed) Log.Write("serveur : " + e.Message);
                        failed = true;
                        StatusText = "Le serveur ne répond pas à " + url.GetLeftPart(UriPartial.Path);
                        payload = new { on = true, ok = false };
                    }
                    if (_sync.EspOnline) await _esp.PostServerAsync(payload);
                }
            }
            catch (Exception e) when (!ct.IsCancellationRequested) { Log.Write("envoi des stats du serveur : " + e.Message); }

            bool watched = _sync.EspOnline && _sync.Info?.Screen is "server" or "pages";
            try { await _wake.WaitAsync(TimeSpan.FromSeconds(!_sync.EspOnline || watched ? 5 : 30), ct); }
            catch (OperationCanceledException) { break; }
        }
    }

    static double Num(JsonElement e, string name, double def = 0) =>
        e.ValueKind == JsonValueKind.Object && e.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.Number ? v.GetDouble() : def;
    static string Str(JsonElement e, string name) =>
        e.ValueKind == JsonValueKind.Object && e.TryGetProperty(name, out var v) && v.ValueKind == JsonValueKind.String ? v.GetString() ?? "" : "";
    static JsonElement Obj(JsonElement e, string name) => e.ValueKind == JsonValueKind.Object && e.TryGetProperty(name, out var v) ? v : default;
    static IEnumerable<JsonElement> List(JsonElement e, string name) => Obj(e, name) is { ValueKind: JsonValueKind.Array } a ? a.EnumerateArray() : Enumerable.Empty<JsonElement>();
    static IEnumerable<JsonProperty> Props(JsonElement e, string name) => Obj(e, name) is { ValueKind: JsonValueKind.Object } o ? o.EnumerateObject() : Enumerable.Empty<JsonProperty>();

    object Summary(JsonElement d, string host, out string text)
    {
        const double Go = 1e9, Gio = 1073741824;
        var machine = Obj(d, "machine"); var cpu = Obj(d, "cpu"); var mem = Obj(d, "memoire"); var gpu = Obj(d, "gpu_stats");
        var name = Str(machine, "nom");
        if (name.Length == 0) name = "Serveur";
        name = char.ToUpper(name[0]) + name[1..];

        var temps = List(d, "temperatures").ToList();
        double temp = temps.Where(t => Str(t, "nom").StartsWith("Package", StringComparison.OrdinalIgnoreCase)).Select(t => Num(t, "celsius", -1)).DefaultIfEmpty(-1).First();
        if (temp < 0) temp = temps.Where(t => Str(t, "nom").StartsWith("Core", StringComparison.OrdinalIgnoreCase)).Select(t => Num(t, "celsius", -1)).DefaultIfEmpty(-1).Max();
        var disks = List(d, "disques").ToList();
        var disk = disks.FirstOrDefault(x => Str(x, "point") == "/");
        double load = List(cpu, "charge").Where(x => x.ValueKind == JsonValueKind.Number).Select(x => x.GetDouble()).FirstOrDefault();
        // Les ponts virtuels (docker…) recomptent le trafic de la vraie carte réseau.
        var net = List(d, "reseau").Where(x => Str(x, "interface") is var n && (n.StartsWith("en") || n.StartsWith("eth") || n.StartsWith("wl"))).ToList();
        var services = Props(d, "services").Where(p => p.Value.ValueKind == JsonValueKind.String).Select(p => (p.Name, State: p.Value.GetString())).ToList();
        var bad = services.Where(s => s.State is not ("active" or "activating" or "reloading" or "not-found")).ToList();
        var projects = Props(d, "projets").Select(p => new
            {
                n = Cut(p.Name, 20), e = Cut(Str(p.Value, "etat"), 14), m = Cut(Str(p.Value, "message"), 50),
                s = Str(p.Value, "etat") switch { "en ligne" => 1, "construction" or "attente" => 2, _ => 0 },
                p = (int)Num(p.Value, "port"), d = (long)Num(p.Value, "date"),
                h = _probes.TryGetValue(p.Name, out var pr) ? pr.Http : 0, t = pr?.Ms.ToArray() ?? Array.Empty<int>()
            })
            .OrderBy(p => p.s).ToList();   // les pannes d'abord
        int down = projects.Count(p => p.s == 0);

        text = $"{name} en ligne · processeur {Num(cpu, "usage_pct"):0} % · {projects.Count} projets"
             + (down + bad.Count > 0 ? $" · {down + bad.Count} en panne" : "");
        return new
        {
            on = true, ok = true, host = Cut(host, 22), name = Cut(name, 18), os = Cut(Str(machine, "systeme").Replace("GNU/Linux ", ""), 30),
            up = (long)Num(machine, "allume_depuis_s"),
            cpu = Math.Round(Num(cpu, "usage_pct"), 1), load = Math.Round(load, 2), temp = (int)Math.Round(temp),
            ramU = Math.Round(Num(mem, "utilise") / Gio, 1), ramT = Math.Round(Num(mem, "total") / Gio, 1),
            dskU = Math.Round(Num(disk, "utilise") / Go, 1), dskT = Math.Round(Num(disk, "total") / Go, 1),
            gpu = (int)Math.Round(Num(gpu, "usage_pct", -1)), gpuT = (int)Math.Round(Num(gpu, "celsius", -1)),
            rx = (long)net.Sum(x => Num(x, "recu_octets_s")), tx = (long)net.Sum(x => Num(x, "envoye_octets_s")),
            svcN = services.Count(s => s.State == "active"), nBad = bad.Count, bad = Cut(string.Join(", ", bad.Select(s => s.Name)), 36),
            proj = projects.Take(10)
        };
    }

    static string Cut(string s, int max) => s.Length <= max ? s : s[..max];
}
