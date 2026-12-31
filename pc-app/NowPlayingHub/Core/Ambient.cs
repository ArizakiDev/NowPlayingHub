using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;

namespace NowPlayingHub;

/// <summary>
/// Fond coloré de la fenêtre, derrière les panneaux de verre. Le flou est calculé une seule fois par morceau
/// sur une image minuscule (24 Ko) puis étiré : aucun BlurEffect à recalculer à chaque image affichée.
/// </summary>
public static class Ambient
{
    const int W = 96, H = 64, FadeRows = 7;

    public static ImageSource Build(byte[]? cover, Color accent, bool dark)
    {
        var px = (cover != null ? FromCover(cover) : null) ?? FromAccent(accent);
        for (int pass = 0; pass < 3; pass++) { Blur(px, W, H, 1, W, 9); Blur(px, H, W, W, 1, 7); }
        Balance(px, dark);
        return ToBitmap(px);
    }

    /// Une seule teinte, peu saturée : la pochette ne donne que ses ombres et sa couleur moyenne.
    static void Balance(float[] px, bool dark)
    {
        const float Sat = 0.22f;
        float mb = 0, mg = 0, mr = 0;
        for (int i = 0; i < px.Length; i += 3) { mb += px[i]; mg += px[i + 1]; mr += px[i + 2]; }
        float n = px.Length / 3f; mb /= n; mg /= n; mr /= n;
        float ml = Math.Max(24, 0.114f * mb + 0.587f * mg + 0.299f * mr);
        float Tint(float m) => 1 + Math.Clamp((m - ml) / ml, -1, 1) * (dark ? Sat : Sat / 4);
        float kb = Tint(mb), kg = Tint(mg), kr = Tint(mr);
        for (int i = 0; i < px.Length; i += 3)
        {
            float lum = 0.114f * px[i] + 0.587f * px[i + 1] + 0.299f * px[i + 2];
            float l = dark ? 22 + 34 * lum / 256 : 226 + 18 * lum / 256;
            px[i] = l * kb; px[i + 1] = l * kg; px[i + 2] = l * kr;
        }
    }

    static float[]? FromCover(byte[] data)
    {
        try
        {
            using var ms = new MemoryStream(data);
            var bmp = new BitmapImage();
            bmp.BeginInit();
            bmp.CacheOption = BitmapCacheOption.OnLoad;
            bmp.DecodePixelWidth = W;
            bmp.StreamSource = ms;
            bmp.EndInit();
            var src = new FormatConvertedBitmap(bmp, PixelFormats.Bgr32, null, 0);
            int sw = src.PixelWidth, sh = src.PixelHeight;
            var raw = new byte[sw * sh * 4];
            src.CopyPixels(raw, sw * 4, 0);

            var px = new float[W * H * 3];
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                {
                    int s = (y * sh / H * sw + x * sw / W) * 4, d = (y * W + x) * 3;
                    px[d] = raw[s]; px[d + 1] = raw[s + 1]; px[d + 2] = raw[s + 2];
                }
            return px;
        }
        catch (Exception e) { Log.Write("fond : " + e.Message); return null; }
    }

    static float[] FromAccent(Color c)
    {
        var px = new float[W * H * 3];
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
            {
                int d = (y * W + x) * 3;
                float k = 0.8f - 0.6f * y / H;   // même teinte partout, un peu plus claire en haut
                px[d] = c.B * k; px[d + 1] = c.G * k; px[d + 2] = c.R * k;
            }
        return px;
    }

    /// Flou moyen glissant le long d'un axe (n pixels espacés de step, répété sur lines lignes espacées de stride).
    static void Blur(float[] px, int n, int lines, int step, int stride, int radius)
    {
        var line = new float[n];
        for (int l = 0; l < lines; l++)
            for (int ch = 0; ch < 3; ch++)
            {
                int o = l * stride * 3 + ch, inc = step * 3;
                for (int i = 0; i < n; i++) line[i] = px[o + i * inc];
                float sum = 0;
                for (int i = -radius; i <= radius; i++) sum += line[Math.Clamp(i, 0, n - 1)];
                for (int i = 0; i < n; i++)
                {
                    px[o + i * inc] = sum / (2 * radius + 1);
                    sum += line[Math.Min(n - 1, i + radius + 1)] - line[Math.Max(0, i - radius)];
                }
            }
    }

    static ImageSource ToBitmap(float[] px)
    {
        var o = new byte[W * H * 4];
        var rnd = new Random(1);   // tramage : évite les bandes visibles dans les dégradés sombres
        for (int y = 0; y < H; y++)
        {
            float a = Math.Min(1f, (y + 0.5f) / FadeRows);   // fondu sous la barre de titre
            for (int x = 0; x < W; x++)
            {
                int s = (y * W + x) * 3, d = (y * W + x) * 4;
                for (int c = 0; c < 3; c++) o[d + c] = (byte)Math.Min(255 * a, Math.Clamp(px[s + c], 0, 255) * a + rnd.NextSingle());
                o[d + 3] = (byte)(255 * a);
            }
        }
        var bmp = BitmapSource.Create(W, H, 96, 96, PixelFormats.Pbgra32, null, o, W * 4);
        bmp.Freeze();
        return bmp;
    }
}
