using System.Runtime;
using System.Windows;
using System.Windows.Threading;

namespace NowPlayingHub;

public partial class App : Application
{
    Mutex? _mutex;
    EventWaitHandle? _showEvent;
    AppServices? _svc;
    TrayIcon? _tray;
    ShellViewModel? _shell;
    MainWindow? _win;
    Rect? _bounds;
    bool _maximized, _hintShown, _quitting;

    protected override void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        _mutex = new Mutex(true, "NowPlayingHub.Singleton", out bool first);
        _showEvent = new EventWaitHandle(false, EventResetMode.AutoReset, "NowPlayingHub.Show");
        if (!first)
        {
            _showEvent.Set();
            Shutdown();
            return;
        }

        ShutdownMode = ShutdownMode.OnExplicitShutdown;
        AppDomain.CurrentDomain.UnhandledException += (s, a) => Log.Write("FATAL " + a.ExceptionObject);
        TaskScheduler.UnobservedTaskException += (s, a) => { Log.Write("TASK " + a.Exception); a.SetObserved(); };
        DispatcherUnhandledException += (s, a) => { Log.Write("UI " + a.Exception); a.Handled = true; };

        // Rendu logiciel : Direct3D garde ~45 Mo de pilote graphique en mémoire, même fenêtre fermée.
        System.Windows.Media.RenderOptions.ProcessRenderMode = System.Windows.Interop.RenderMode.SoftwareOnly;
        ThemeManager.Apply(ThemeManager.SystemIsDark());
        _svc = new AppServices();
        _shell = new ShellViewModel(_svc);

        _tray = new TrayIcon(_svc, ShowMain, Quit);

        var th = new Thread(() =>
        {
            while (true)
            {
                _showEvent.WaitOne();
                Dispatcher.BeginInvoke(new Action(ShowMain));
            }
        }) { IsBackground = true, Name = "NPH-show" };
        th.Start();

        _svc.Start();
        if (!e.Args.Contains("--tray")) ShowMain();
    }

    void ShowMain()
    {
        if (_quitting || _shell == null) return;
        if (_win == null)
        {
            _win = new MainWindow { DataContext = _shell };
            if (_bounds is Rect b)
            {
                _win.WindowStartupLocation = WindowStartupLocation.Manual;
                _win.Left = b.Left; _win.Top = b.Top; _win.Width = b.Width; _win.Height = b.Height;
                if (_maximized) _win.WindowState = WindowState.Maximized;
            }
            _win.Closing += OnWindowClosing;
            _win.Closed += OnWindowClosed;
            MainWindow = _win;
            _win.Show();
        }
        if (_win.WindowState == WindowState.Minimized) _win.WindowState = WindowState.Normal;
        _win.Activate();
    }

    void OnWindowClosing(object? sender, System.ComponentModel.CancelEventArgs e)
    {
        if (_win == null) return;
        // Valide le champ en cours d'édition (liaisons mises à jour à la perte du focus).
        System.Windows.Input.FocusManager.SetFocusedElement(_win, null);
        // RestoreBounds n'est plus lisible une fois la fenêtre détruite.
        var b = _win.RestoreBounds;
        _bounds = b.IsEmpty ? null : b;
        _maximized = _win.WindowState == WindowState.Maximized;
    }

    // La fenêtre est détruite (et non masquée) : inutile de garder l'interface en mémoire dans la zone de notification.
    void OnWindowClosed(object? sender, EventArgs e)
    {
        if (_win == null) return;
        _win.Closed -= OnWindowClosed;
        _win.DataContext = null;
        _win = null;
        if (_quitting) return;
        if (_svc?.Cfg.CloseToTray != true) { Quit(); return; }

        if (!_hintShown) { _hintShown = true; _tray?.Hint("Now Playing Hub reste actif dans la zone de notification."); }
        Dispatcher.BeginInvoke(DispatcherPriority.ApplicationIdle, new Action(FreeUiMemory));
    }

    void FreeUiMemory()
    {
        if (_win != null) return;
        GCSettings.LargeObjectHeapCompactionMode = GCLargeObjectHeapCompactionMode.CompactOnce;
        GC.Collect(GC.MaxGeneration, GCCollectionMode.Aggressive, true, true);
        GC.WaitForPendingFinalizers();
        GC.Collect(GC.MaxGeneration, GCCollectionMode.Aggressive, true, true);
    }

    void Quit()
    {
        if (_quitting) return;
        _quitting = true;
        _win?.Close();
        Shutdown();
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _tray?.Dispose();
        _svc?.Dispose();
        base.OnExit(e);
    }
}
