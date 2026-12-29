using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Threading;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.Wpf;

namespace MemoryOrb;

public class OrbWindow : Window
{
    private readonly WebView2CompositionControl _webView;
    private IntPtr _hwnd;
    private bool _jsReady;
    private bool _cleaning;
    private bool _contextMenuOpen;
    private bool _isDragging;
    private bool _isCollapsed;
    private bool _stripExitArmed;
    private bool _topmost = true;
    private string? _dockSide;
    private IntPtr _dockMonitor;
    private double _anchorTang;
    private double _leaveMs;
    private string? _lastEdgeHint;

    private readonly DispatcherTimer _tickTimer;
    private readonly DispatcherTimer _memTimer;
    private long _lastTickMs;
    private MemStatus _lastMem;

    private readonly AppConfigData _config;
    private readonly EventWaitHandle? _showEvent;

    // Drag baseline (physical pixels)
    private int _downCursorX, _downCursorY, _downWinX, _downWinY;

    // Slide tween
    private bool _tweenActive;
    private int _tweenSX, _tweenSY, _tweenEX, _tweenEY, _tweenDur;
    private long _tweenStartTick;
    private Func<double, double>? _tweenEase;
    private Action? _tweenDone;

    // Context menu items
    private MenuItem? _miClean, _miDock, _miAutoStart, _miTopmost, _miExit;

    public OrbWindow(EventWaitHandle? showEvent)
    {
        _showEvent = showEvent;
        _config = AppConfig.Load();
        if (!_config.AutoStartInitialized)
        {
            var pref = AppConfig.GetInstallerAutoStartPreference();
            if (pref.HasValue)
            {
                if (pref.Value) AppConfig.SetAutoStart(true);
            }
            else if (!AppConfig.IsAutoStartEnabled())
            {
                AppConfig.SetAutoStart(true);
            }
            _config.AutoStartInitialized = true;
            AppConfig.Save(_config);
        }
        _topmost = _config.Topmost;

        Width = 120;
        Height = 120;
        WindowStyle = WindowStyle.None;
        AllowsTransparency = true;
        Background = Brushes.Transparent;
        Topmost = _topmost;
        ShowInTaskbar = false;
        ShowActivated = false;
        ResizeMode = ResizeMode.NoResize;
        Title = "霞云内存球";

        _webView = new WebView2CompositionControl
        {
            DefaultBackgroundColor = System.Drawing.Color.Transparent,
            HorizontalAlignment = HorizontalAlignment.Stretch,
            VerticalAlignment = VerticalAlignment.Stretch
        };
        Content = _webView;

        _lastMem = MemoryCleaner.GetStatus();

        SourceInitialized += OnSourceInitialized;
        Loaded += OnLoaded;
        CompositionTarget.Rendering += OnRenderTween;
        Closed += (_, _) =>
        {
            CompositionTarget.Rendering -= OnRenderTween;
            SaveConfigNow();
            try { _webView.Dispose(); } catch { }
        };

        _lastTickMs = Environment.TickCount64;
        _tickTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(28) };
        _tickTimer.Tick += OnTick;
        _tickTimer.Start();

        _memTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(1000) };
        _memTimer.Tick += (_, _) => PushMemStatus();
        _memTimer.Start();

        BuildContextMenu();
    }

    private double GetDpiScale()
    {
        if (_hwnd == IntPtr.Zero) return 1.5;
        uint dpi = NativeMethods.GetDpiForWindow(_hwnd);
        return dpi == 0 ? 1.5 : dpi / 96.0;
    }

    private void MoveWindowPhys(int x, int y)
    {
        if (_hwnd == IntPtr.Zero) return;
        NativeMethods.SetWindowPos(_hwnd, IntPtr.Zero, x, y, 0, 0,
            NativeMethods.SWP_NOSIZE | NativeMethods.SWP_NOZORDER |
            NativeMethods.SWP_NOACTIVATE | NativeMethods.SWP_NOOWNERZORDER);
    }

    private NativeMethods.RECT GetWindowRectPhys()
    {
        NativeMethods.RECT r = new();
        if (_hwnd != IntPtr.Zero) NativeMethods.GetWindowRect(_hwnd, out r);
        return r;
    }

    private static NativeMethods.RECT GetWorkAreaAt(int x, int y)
    {
        var pt = new NativeMethods.POINT { X = x, Y = y };
        IntPtr mon = NativeMethods.MonitorFromPoint(pt, NativeMethods.MONITOR_DEFAULTTONEAREST);
        var mi = new NativeMethods.MONITORINFO { cbSize = System.Runtime.InteropServices.Marshal.SizeOf<NativeMethods.MONITORINFO>() };
        if (NativeMethods.GetMonitorInfo(mon, ref mi)) return mi.rcWork;
        return new NativeMethods.RECT { Left = 0, Top = 0, Right = 1920, Bottom = 1040 };
    }

    private NativeMethods.RECT GetWorkAreaOfMonitor(IntPtr mon)
    {
        var mi = new NativeMethods.MONITORINFO { cbSize = System.Runtime.InteropServices.Marshal.SizeOf<NativeMethods.MONITORINFO>() };
        if (mon != IntPtr.Zero && NativeMethods.GetMonitorInfo(mon, ref mi)) return mi.rcWork;
        var r = GetWindowRectPhys();
        return GetWorkAreaAt(r.Left + r.Width / 2, r.Top + r.Height / 2);
    }

    private static IntPtr MonitorAtPoint(int x, int y) =>
        NativeMethods.MonitorFromPoint(new NativeMethods.POINT { X = x, Y = y }, NativeMethods.MONITOR_DEFAULTTONEAREST);

    private void OnSourceInitialized(object? sender, EventArgs e)
    {
        _hwnd = new WindowInteropHelper(this).Handle;
        var src = HwndSource.FromHwnd(_hwnd);
        src?.AddHook(WndProcHook);

        double dpi = GetDpiScale();
        int initW = (int)Math.Round(Width * dpi), initH = (int)Math.Round(Height * dpi);

        if (!string.IsNullOrEmpty(_config.DockSide) && IsValidSide(_config.DockSide))
        {
            _dockSide = _config.DockSide;
            int defX = (int)(GetPrimaryWorkArea().Right - initW - 40 * dpi);
            int defY = (int)(GetPrimaryWorkArea().Bottom - initH - 40 * dpi);
            _dockMonitor = MonitorAtPoint(_config.LeftPhys ?? defX, _config.TopPhys ?? defY);
            var wa = GetWorkAreaOfMonitor(_dockMonitor);
            _anchorTang = _config.AnchorTang ?? (_dockSide is "left" or "right" ? (wa.Top + wa.Bottom) / 2.0 : (wa.Left + wa.Right) / 2.0);
            _isCollapsed = true;
            _stripExitArmed = false;
            var (cx, cy) = GetDockPosPhys(_dockSide, true);
            MoveWindowPhys(cx, cy);
            // Ensure window stays flush even if initial HWND size differed before first layout
            Dispatcher.InvokeAsync(() =>
            {
                var (nx, ny) = GetDockPosPhys(_dockSide, true);
                MoveWindowPhys(nx, ny);
            }, DispatcherPriority.Loaded);
        }
        else if (_config.LeftPhys.HasValue && _config.TopPhys.HasValue && IsPositionVisible(_config.LeftPhys.Value, _config.TopPhys.Value, initW, initH))
        {
            MoveWindowPhys(_config.LeftPhys.Value, _config.TopPhys.Value);
        }
        else
        {
            var wa = GetPrimaryWorkArea();
            MoveWindowPhys(wa.Right - initW - (int)(36 * dpi), wa.Bottom - initH - (int)(44 * dpi));
        }
    }

    private static NativeMethods.RECT GetPrimaryWorkArea()
    {
        var mi = new NativeMethods.MONITORINFO { cbSize = System.Runtime.InteropServices.Marshal.SizeOf<NativeMethods.MONITORINFO>() };
        IntPtr mon = NativeMethods.MonitorFromPoint(new NativeMethods.POINT { X = 1, Y = 1 }, NativeMethods.MONITOR_DEFAULTTONEAREST);
        if (NativeMethods.GetMonitorInfo(mon, ref mi)) return mi.rcWork;
        return new NativeMethods.RECT { Left = 0, Top = 0, Right = 2560, Bottom = 1392 };
    }

    private static bool IsPositionVisible(int x, int y, int w, int h)
    {
        var wa = GetWorkAreaAt(x + w / 2, y + h / 2);
        return x + w > wa.Left - 100 && x < wa.Right + 100 && y + h > wa.Top - 100 && y < wa.Bottom + 100;
    }

    private static bool IsValidSide(string? s) => s is "left" or "right" or "top" or "bottom";

    private static int ToStripSide(string side) => side switch
    {
        "left" => 0,
        "right" => 1,
        "top" => 2,
        "bottom" => 3,
        _ => 1
    };

    private IntPtr WndProcHook(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam, ref bool handled)
    {
        if (msg == NativeMethods.WM_MOUSEACTIVATE)
        {
            handled = true;
            return NativeMethods.MA_NOACTIVATE;
        }
        return IntPtr.Zero;
    }

    private async void OnLoaded(object sender, RoutedEventArgs e)
    {
        try
        {
            Directory.CreateDirectory(AppConfig.WebViewDataDir);
            var options = new CoreWebView2EnvironmentOptions(
                "--disable-background-timer-throttling --disable-renderer-backgrounding --disable-features=CalculateNativeWinOcclusion");
            var env = await CoreWebView2Environment.CreateAsync(null, AppConfig.WebViewDataDir, options);
            await _webView.EnsureCoreWebView2Async(env);

            var s = _webView.CoreWebView2.Settings;
            s.AreDefaultContextMenusEnabled = false;
            s.AreBrowserAcceleratorKeysEnabled = false;
            s.IsStatusBarEnabled = false;
            s.IsZoomControlEnabled = false;
            s.AreDevToolsEnabled = false;

            _webView.CoreWebView2.AddWebResourceRequestedFilter("https://memoryorb.local/*", CoreWebView2WebResourceContext.All);
            _webView.CoreWebView2.WebResourceRequested += (_, wre) =>
            {
                try
                {
                    using var s = typeof(OrbWindow).Assembly.GetManifestResourceStream("MemoryOrb.index.html");
                    if (s == null) return;
                    var ms = new MemoryStream();
                    s.CopyTo(ms);
                    ms.Position = 0;
                    wre.Response = env.CreateWebResourceResponse(ms, 200, "OK",
                        "Content-Type: text/html; charset=utf-8\nCache-Control: no-store\nAccess-Control-Allow-Origin: *");
                }
                catch (Exception ex)
                {
                    LogError("WebResourceRequested", ex);
                }
            };
            _webView.CoreWebView2.NavigationStarting += (_, ne) =>
            {
                if (!ne.Uri.StartsWith("https://memoryorb.local/", StringComparison.OrdinalIgnoreCase))
                    ne.Cancel = true;
            };
            _webView.CoreWebView2.WebMessageReceived += OnWebMessage;
            await _webView.CoreWebView2.AddScriptToExecuteOnDocumentCreatedAsync(
                "window.addEventListener('error',function(e){try{chrome.webview.postMessage({type:'jsError',msg:String(e.message||e)+' @'+String(e.filename)+':'+String(e.lineno)});}catch(_){}});" +
                "window.addEventListener('unhandledrejection',function(e){try{chrome.webview.postMessage({type:'jsError',msg:'rejection: '+String(e.reason)});}catch(_){}});" +
                "(function(){var ce=console.error;console.error=function(){try{chrome.webview.postMessage({type:'jsError',msg:Array.prototype.slice.call(arguments).map(String).join(' ')});}catch(_){}ce.apply(console,arguments);};})();");
            _webView.CoreWebView2.Navigate("https://memoryorb.local/index.html");

            if (_showEvent != null)
            {
                var thread = new Thread(() =>
                {
                    try
                    {
                        while (true)
                        {
                            _showEvent.WaitOne();
                            Dispatcher.InvokeAsync(() =>
                            {
                                if (_isCollapsed) ExpandFromDock();
                                BringToFrontNoActivate();
                            });
                        }
                    }
                    catch { }
                }) { IsBackground = true };
                thread.Start();
            }
        }
        catch (Exception ex)
        {
            LogError("WebView init failed", ex);
        }
    }

    public static void LogError(string context, Exception ex)
    {
        try
        {
            Directory.CreateDirectory(AppConfig.AppDataDir);
            File.AppendAllText(Path.Combine(AppConfig.AppDataDir, "error.log"),
                $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {context}: {ex}\r\n");
        }
        catch { }
    }

    private void PostToJs(object payload)
    {
        try
        {
            if (_webView.CoreWebView2 != null)
                _webView.CoreWebView2.PostWebMessageAsJson(JsonSerializer.Serialize(payload));
        }
        catch { }
    }

    private void PushMemStatus()
    {
        if (!_jsReady || _cleaning) return;
        _lastMem = MemoryCleaner.GetStatus();
        PostToJs(new
        {
            type = "mem",
            pct = _lastMem.LoadPercent,
            availGB = Math.Round(_lastMem.AvailGB, 1),
            totalGB = Math.Round(_lastMem.TotalGB, 1)
        });
    }

    private void SendDockVisual()
    {
        if (_dockSide == null) return;
        PostToJs(new { type = "dockVisual", collapsed = _isCollapsed, stripSide = ToStripSide(_dockSide) });
    }

    private void SendEdgeHint(string? side)
    {
        string s = side ?? "";
        if (_lastEdgeHint == s) return;
        _lastEdgeHint = s;
        PostToJs(new { type = "edgeHint", side = s });
    }

    private void OnWebMessage(object? sender, CoreWebView2WebMessageReceivedEventArgs e)
    {
        try
        {
            using var doc = JsonDocument.Parse(e.WebMessageAsJson);
            var root = doc.RootElement;
            string type = root.GetProperty("type").GetString() ?? "";

            switch (type)
            {
                case "ready":
                    _jsReady = true;
                    BringToFrontNoActivate();
                    _lastMem = MemoryCleaner.GetStatus();
                    PostToJs(new
                    {
                        type = "init",
                        pct = _lastMem.LoadPercent,
                        availGB = Math.Round(_lastMem.AvailGB, 1),
                        totalGB = Math.Round(_lastMem.TotalGB, 1),
                        collapsed = _isCollapsed,
                        stripSide = _dockSide != null ? ToStripSide(_dockSide) : 1
                    });
                    break;
                case "pointerDown":
                    CaptureDragBaseline();
                    break;
                case "dragStart":
                    _isDragging = true;
                    CancelTween();
                    if (_isCollapsed)
                    {
                        _isCollapsed = false;
                        SendDockVisual();
                    }
                    _leaveMs = 0;
                    break;
                case "dragMove":
                    if (_isDragging) ApplyDragMove();
                    break;
                case "dragEnd":
                    if (_isDragging) EndDrag();
                    break;
                case "dragCancel":
                    if (_isDragging)
                    {
                        _isDragging = false;
                        SendEdgeHint(null);
                        EnsureInsideWorkArea();
                        SaveConfigNow();
                    }
                    break;
                case "click":
                    if (!_contextMenuOpen) TriggerClean();
                    break;
                case "stripClick":
                    if (_isCollapsed) ExpandFromDock();
                    break;
                case "contextMenu":
                    ShowContextMenu();
                    break;
                case "cleanAnimDone":
                    _cleaning = false;
                    PushMemStatus();
                    break;
                case "jsError":
                    File.AppendAllText(Path.Combine(AppConfig.AppDataDir, "web_console.log"),
                        $"[{DateTime.Now:HH:mm:ss}] {root.GetProperty("msg").GetString()}\r\n");
                    break;

            }
        }
        catch (Exception ex)
        {
            LogError("WebMessage handling", ex);
        }
    }

    private void CaptureDragBaseline()
    {
        NativeMethods.GetCursorPos(out var cur);
        var r = GetWindowRectPhys();
        _downCursorX = cur.X;
        _downCursorY = cur.Y;
        _downWinX = r.Left;
        _downWinY = r.Top;
    }

    private void ApplyDragMove()
    {
        NativeMethods.GetCursorPos(out var cur);
        int tx = _downWinX + (cur.X - _downCursorX);
        int ty = _downWinY + (cur.Y - _downCursorY);
        var r = GetWindowRectPhys();

        var wa = GetWorkAreaAt(cur.X, cur.Y);
        double dpi = GetDpiScale();
        double snap = 22 * dpi;

        string? hint = null;
        double bestSnapDist = double.MaxValue;

        double dl = Math.Abs(tx - wa.Left);
        double dr = Math.Abs((tx + r.Width) - wa.Right);
        double dt = Math.Abs(ty - wa.Top);
        double db = Math.Abs((ty + r.Height) - wa.Bottom);

        if (dl <= snap && dl < bestSnapDist) { tx = wa.Left; bestSnapDist = dl; hint = "left"; }
        if (dr <= snap && dr < bestSnapDist) { tx = wa.Right - r.Width; bestSnapDist = dr; hint = "right"; }
        if (dt <= snap && dt < bestSnapDist) { ty = wa.Top; bestSnapDist = dt; hint = "top"; }
        if (db <= snap && db < bestSnapDist) { ty = wa.Bottom - r.Height; bestSnapDist = db; hint = "bottom"; }

        int maxTx = Math.Max(wa.Left, wa.Right - r.Width);
        int maxTy = Math.Max(wa.Top, wa.Bottom - r.Height);
        tx = Math.Clamp(tx, wa.Left, maxTx);
        ty = Math.Clamp(ty, wa.Top, maxTy);

        if (hint == null)
        {
            if (Math.Abs(tx - wa.Left) < 2) hint = "left";
            else if (Math.Abs(tx - maxTx) < 2) hint = "right";
            else if (Math.Abs(ty - wa.Top) < 2) hint = "top";
            else if (Math.Abs(ty - maxTy) < 2) hint = "bottom";
        }

        MoveWindowPhys(tx, ty);
        SendEdgeHint(hint);
    }

    private void EndDrag()
    {
        _isDragging = false;
        SendEdgeHint(null);

        var r = GetWindowRectPhys();
        var wa = GetWorkAreaAt(r.Left + r.Width / 2, r.Top + r.Height / 2);
        double dpi = GetDpiScale();
        double threshold = 32 * dpi;

        double dLeft = Math.Abs(r.Left - wa.Left);
        double dRight = Math.Abs(r.Right - wa.Right);
        double dTop = Math.Abs(r.Top - wa.Top);
        double dBottom = Math.Abs(r.Bottom - wa.Bottom);

        string best = "left";
        double minD = dLeft;
        if (dRight < minD) { minD = dRight; best = "right"; }
        if (dTop < minD) { minD = dTop; best = "top"; }
        if (dBottom < minD) { minD = dBottom; best = "bottom"; }

        if (minD <= threshold)
        {
            DockToEdge(best);
        }
        else
        {
            _dockSide = null;
            _isCollapsed = false;
            _leaveMs = 0;
            EnsureInsideWorkArea();
            PostToJs(new { type = "dockVisual", collapsed = false, stripSide = 1 });
            SaveConfigNow();
        }
    }

    private void DockToEdge(string side)
    {
        _dockSide = side;
        _isCollapsed = false;
        _leaveMs = 0;

        var r = GetWindowRectPhys();
        _dockMonitor = MonitorAtPoint(r.Left + r.Width / 2, r.Top + r.Height / 2);
        var wa = GetWorkAreaOfMonitor(_dockMonitor);

        if (side is "left" or "right")
        {
            _anchorTang = r.Top + r.Height / 2.0;
        }
        else
        {
            _anchorTang = r.Left + r.Width / 2.0;
        }

        ClampAnchor(wa, r);
        SendDockVisual();
        SaveConfigNow();

        var (ex, ey) = GetDockPosPhys(side, false);
        StartTween(ex, ey, 180, EaseOutCubic, CollapseToStrip);
    }

    private void ClampAnchor(NativeMethods.RECT wa, NativeMethods.RECT r)
    {
        if (_dockSide is "left" or "right")
        {
            double min = wa.Top + r.Height / 2.0;
            double max = wa.Bottom - r.Height / 2.0;
            _anchorTang = max >= min ? Math.Clamp(_anchorTang, min, max) : (wa.Top + wa.Bottom) / 2.0;
        }
        else
        {
            double min = wa.Left + r.Width / 2.0;
            double max = wa.Right - r.Width / 2.0;
            _anchorTang = max >= min ? Math.Clamp(_anchorTang, min, max) : (wa.Left + wa.Right) / 2.0;
        }
    }

    private (int x, int y) GetDockPosPhys(string side, bool collapsed)
    {
        var r = GetWindowRectPhys();
        var wa = GetWorkAreaOfMonitor(_dockMonitor);
        ClampAnchor(wa, r);

        if (side == "left")
            return (wa.Left, (int)Math.Round(_anchorTang - r.Height / 2.0));
        if (side == "right")
            return (wa.Right - r.Width, (int)Math.Round(_anchorTang - r.Height / 2.0));
        if (side == "top")
            return ((int)Math.Round(_anchorTang - r.Width / 2.0), wa.Top);
        return ((int)Math.Round(_anchorTang - r.Width / 2.0), wa.Bottom - r.Height);
    }

    private void CollapseToStrip()
    {
        if (_dockSide == null) return;
        CancelTween();
        _isCollapsed = true;
        _stripExitArmed = false;
        _leaveMs = 0;
        SendDockVisual();
        SaveConfigNow();
    }

    private void ExpandFromDock()
    {
        if (_dockSide == null) return;
        CancelTween();
        _isCollapsed = false;
        _stripExitArmed = false;
        _leaveMs = 0;
        BringToFrontNoActivate();
        SendDockVisual();
        SaveConfigNow();
    }

    private void UnDockKeepFloating()
    {
        CancelTween();
        _dockSide = null;
        _isCollapsed = false;
        _leaveMs = 0;
        PostToJs(new { type = "dockVisual", collapsed = false, stripSide = 1 });
        var (ex, ey) = GetUnDockFloatPos();
        StartTween(ex, ey, 320, EaseOutCubic, SaveConfigNow);
    }

    private (int x, int y) GetUnDockFloatPos()
    {
        var r = GetWindowRectPhys();
        var wa = GetWorkAreaOfMonitor(_dockMonitor);
        double dpi = GetDpiScale();
        int margin = (int)(36 * dpi);
        int tx = Math.Clamp(r.Left, wa.Left + margin, Math.Max(wa.Left + margin, wa.Right - r.Width - margin));
        int ty = Math.Clamp(r.Top, wa.Top + margin, Math.Max(wa.Top + margin, wa.Bottom - r.Height - margin));
        return (tx, ty);
    }

    private void EnsureInsideWorkArea()
    {
        var r = GetWindowRectPhys();
        var wa = GetWorkAreaAt(r.Left + r.Width / 2, r.Top + r.Height / 2);
        int nx = Math.Clamp(r.Left, wa.Left, Math.Max(wa.Left, wa.Right - r.Width));
        int ny = Math.Clamp(r.Top, wa.Top, Math.Max(wa.Top, wa.Bottom - r.Height));
        if (nx != r.Left || ny != r.Top)
            StartTween(nx, ny, 200, EaseOutCubic, SaveConfigNow);
        else
            SaveConfigNow();
    }

    private void DockToNearestEdge()
    {
        var r = GetWindowRectPhys();
        var wa = GetWorkAreaAt(r.Left + r.Width / 2, r.Top + r.Height / 2);
        double dLeft = Math.Abs(r.Left - wa.Left);
        double dRight = Math.Abs(r.Right - wa.Right);
        double dTop = Math.Abs(r.Top - wa.Top);
        double dBottom = Math.Abs(r.Bottom - wa.Bottom);
        string best = "left";
        double minD = dLeft;
        if (dRight < minD) { minD = dRight; best = "right"; }
        if (dTop < minD) { minD = dTop; best = "top"; }
        if (dBottom < minD) { minD = dBottom; best = "bottom"; }
        DockToEdge(best);
    }

    private void BringToFrontNoActivate()
    {
        if (_hwnd == IntPtr.Zero) return;
        IntPtr after = _topmost ? new IntPtr(NativeMethods.HWND_TOPMOST) : new IntPtr(NativeMethods.HWND_NOTOPMOST);
        NativeMethods.SetWindowPos(_hwnd, after, 0, 0, 0, 0,
            NativeMethods.SWP_NOSIZE | NativeMethods.SWP_NOMOVE |
            NativeMethods.SWP_NOACTIVATE | NativeMethods.SWP_NOOWNERZORDER);
    }

    private void OnTick(object? sender, EventArgs e)
    {
        long now = Environment.TickCount64;
        double dtMs = now - _lastTickMs;
        _lastTickMs = now;
        if (dtMs <= 0 || dtMs > 1000) dtMs = 28;

        if (_contextMenuOpen || _isDragging || _tweenActive || _hwnd == IntPtr.Zero) return;

        NativeMethods.GetCursorPos(out var cur);

        if (_isCollapsed && _dockSide != null)
        {
            var wa = GetWorkAreaOfMonitor(_dockMonitor);
            var r = GetWindowRectPhys();
            double dpi = GetDpiScale();
            double cy = r.Top + r.Height / 2.0;
            double cx = r.Left + r.Width / 2.0;

            bool IsInBand(double band, double halfLen) => _dockSide switch
            {
                "left" => cur.X >= wa.Left - 1 && cur.X <= wa.Left + band && Math.Abs(cur.Y - cy) <= halfLen,
                "right" => cur.X <= wa.Right + 1 && cur.X >= wa.Right - band && Math.Abs(cur.Y - cy) <= halfLen,
                "top" => cur.Y >= wa.Top - 1 && cur.Y <= wa.Top + band && Math.Abs(cur.X - cx) <= halfLen,
                "bottom" => cur.Y <= wa.Bottom + 1 && cur.Y >= wa.Bottom - band && Math.Abs(cur.X - cx) <= halfLen,
                _ => false
            };

            double stripScale = r.Width / (240.0 * dpi);
            double band = Math.Max(14 * dpi * stripScale, 9 * dpi);
            double halfLen = Math.Max(94 * dpi * stripScale, 38 * dpi);
            bool inside = IsInBand(band, halfLen);
            bool inWide = IsInBand(band + 5 * dpi, halfLen + 10 * dpi);

            if (!inWide) _stripExitArmed = true;
            if (inside && _stripExitArmed)
            {
                _stripExitArmed = false;
                ExpandFromDock();
            }
        }
        else if (_dockSide != null)
        {
            var r = GetWindowRectPhys();
            double dpi = GetDpiScale();
            double pad = 4 * dpi;
            bool inside = cur.X >= r.Left - pad && cur.X <= r.Right + pad &&
                          cur.Y >= r.Top - pad && cur.Y <= r.Bottom + pad;

            if (inside || _cleaning) _leaveMs = 0;
            else _leaveMs += dtMs;

            if (_leaveMs >= 700)
            {
                _leaveMs = 0;
                CollapseToStrip();
            }
        }
    }

    private void StartTween(int ex, int ey, int durMs, Func<double, double> ease, Action? done)
    {
        CancelTween();
        var r = GetWindowRectPhys();
        if (Math.Abs(r.Left - ex) < 1 && Math.Abs(r.Top - ey) < 1)
        {
            done?.Invoke();
            return;
        }

        _tweenSX = r.Left; _tweenSY = r.Top;
        _tweenEX = ex; _tweenEY = ey;
        _tweenDur = Math.Max(1, durMs);
        _tweenEase = ease;
        _tweenDone = done;
        _tweenStartTick = Environment.TickCount64;
        _tweenActive = true;
    }

    private void CancelTween()
    {
        _tweenActive = false;
        _tweenDone = null;
    }

    private void OnRenderTween(object? sender, EventArgs e)
    {
        if (!_tweenActive) return;
        double t = (Environment.TickCount64 - _tweenStartTick) / (double)_tweenDur;
        double clamped = Math.Clamp(t, 0.0, 1.0);
        double ev = _tweenEase != null ? _tweenEase(clamped) : clamped;
        int x = (int)Math.Round(_tweenSX + (_tweenEX - _tweenSX) * ev);
        int y = (int)Math.Round(_tweenSY + (_tweenEY - _tweenSY) * ev);
        MoveWindowPhys(x, y);

        if (t >= 1.0)
        {
            var done = _tweenDone;
            CancelTween();
            done?.Invoke();
        }
    }

    private static double EaseOutCubic(double t) => 1 - Math.Pow(1 - t, 3);
    private static double EaseOutQuart(double t) => 1 - Math.Pow(1 - t, 4);
    private static double EaseInOutCubic(double t) =>
        t < 0.5 ? 4 * t * t * t : 1 - Math.Pow(-2 * t + 2, 3) / 2;

    public void TriggerClean()
    {
        if (_cleaning) return;

        if (_isCollapsed && _dockSide != null)
        {
            ExpandFromDock();
            var delay = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(420) };
            delay.Tick += (_, _) => { delay.Stop(); TriggerClean(); };
            delay.Start();
            return;
        }

        _cleaning = true;
        _lastMem = MemoryCleaner.GetStatus();
        PostToJs(new { type = "startClean", beforePct = _lastMem.LoadPercent });

        Task.Run(() =>
        {
            CleanResult res;
            try { res = MemoryCleaner.Clean(); }
            catch (Exception ex) { LogError("MemoryCleaner.Clean", ex); res = new CleanResult(_lastMem.LoadPercent, MemoryCleaner.GetStatus().LoadPercent, 0, _lastMem.AvailGB, _lastMem.TotalGB, 0); }

            Dispatcher.InvokeAsync(() =>
            {
                _lastMem = new MemStatus(res.AfterPct, res.TotalGB, res.AvailGB);
                PostToJs(new
                {
                    type = "cleanResult",
                    afterPct = res.AfterPct,
                    freedGB = Math.Round(res.FreedGB, 2),
                    availGB = Math.Round(res.AvailGB, 1),
                    totalGB = Math.Round(res.TotalGB, 1)
                });
            });
        });

        // Watchdog so state never gets stuck
        var watchdog = new DispatcherTimer { Interval = TimeSpan.FromSeconds(8) };
        watchdog.Tick += (_, _) => { watchdog.Stop(); _cleaning = false; };
        watchdog.Start();
    }

    private void BuildContextMenu()
    {
        const string xaml = @"
<ContextMenu xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
             xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'
             FontFamily='Microsoft YaHei UI' FontSize='13'>
  <ContextMenu.Resources>
    <Style TargetType='MenuItem'>
      <Setter Property='Foreground' Value='#FFF7F2FC'/>
      <Setter Property='Padding' Value='11,7'/>
      <Setter Property='Template'>
        <Setter.Value>
          <ControlTemplate TargetType='MenuItem'>
            <Border x:Name='Bd' Background='Transparent' CornerRadius='6' Padding='{TemplateBinding Padding}'>
              <Grid>
                <Grid.ColumnDefinitions>
                  <ColumnDefinition Width='20'/>
                  <ColumnDefinition Width='*'/>
                </Grid.ColumnDefinitions>
                <TextBlock x:Name='Check' Text='✓' Foreground='#FFFF9EC4' FontSize='12' VerticalAlignment='Center' Visibility='Collapsed'/>
                <ContentPresenter Grid.Column='1' ContentSource='Header' VerticalAlignment='Center'/>
              </Grid>
            </Border>
            <ControlTemplate.Triggers>
              <Trigger Property='IsChecked' Value='True'>
                <Setter TargetName='Check' Property='Visibility' Value='Visible'/>
              </Trigger>
              <Trigger Property='IsHighlighted' Value='True'>
                <Setter TargetName='Bd' Property='Background' Value='#42FF7BAE'/>
              </Trigger>
            </ControlTemplate.Triggers>
          </ControlTemplate>
        </Setter.Value>
      </Setter>
    </Style>
    <Style TargetType='Separator'>
      <Setter Property='Template'>
        <Setter.Value>
          <ControlTemplate TargetType='Separator'>
            <Border Height='1' Background='#2EFF9EC8' Margin='8,3'/>
          </ControlTemplate>
        </Setter.Value>
      </Setter>
    </Style>
  </ContextMenu.Resources>
  <ContextMenu.Template>
    <ControlTemplate TargetType='ContextMenu'>
      <Border Background='#F22A163C' BorderBrush='#66FF9BC8' BorderThickness='1' CornerRadius='10' Padding='5'>
        <StackPanel IsItemsHost='True'/>
      </Border>
    </ControlTemplate>
  </ContextMenu.Template>
  <MenuItem x:Name='miClean' Header='立即清理内存'/>
  <MenuItem x:Name='miDock' Header='贴边收起成霞光'/>
  <Separator/>
  <MenuItem x:Name='miAutoStart' Header='开机自动启动' IsCheckable='True'/>
  <MenuItem x:Name='miTopmost' Header='始终置顶显示' IsCheckable='True'/>
  <Separator/>
  <MenuItem x:Name='miExit' Header='退出'/>
</ContextMenu>";

        var menu = (ContextMenu)XamlReader.Parse(xaml);
        menu.PlacementTarget = this;
        menu.Placement = PlacementMode.MousePoint;
        menu.Opened += (_, _) => { _contextMenuOpen = true; };
        menu.Closed += (_, _) => { _contextMenuOpen = false; _leaveMs = 0; };

        _miClean = (MenuItem)menu.FindName("miClean");
        _miDock = (MenuItem)menu.FindName("miDock");
        _miAutoStart = (MenuItem)menu.FindName("miAutoStart");
        _miTopmost = (MenuItem)menu.FindName("miTopmost");
        _miExit = (MenuItem)menu.FindName("miExit");

        _miClean.Click += (_, _) => TriggerClean();
        _miDock.Click += (_, _) =>
        {
            if (_dockSide != null) UnDockKeepFloating();
            else DockToNearestEdge();
        };
        _miAutoStart.Click += (_, _) =>
        {
            AppConfig.SetAutoStart(_miAutoStart.IsChecked);
            _miAutoStart.IsChecked = AppConfig.IsAutoStartEnabled();
        };
        _miTopmost.Click += (_, _) =>
        {
            _topmost = _miTopmost.IsChecked;
            Topmost = _topmost;
            BringToFrontNoActivate();
            SaveConfigNow();
        };
        _miExit.Click += (_, _) => Close();

        _menu = menu;
    }

    private ContextMenu? _menu;

    private void ShowContextMenu()
    {
        if (_menu == null) return;
        if (_menu.IsOpen)
        {
            _menu.IsOpen = false;
            _contextMenuOpen = false;
            return;
        }
        if (_miDock != null)
            _miDock.Header = _dockSide != null ? "取消贴边并展开" : "贴边收起成霞光";
        if (_miAutoStart != null)
            _miAutoStart.IsChecked = AppConfig.IsAutoStartEnabled();
        if (_miTopmost != null)
            _miTopmost.IsChecked = _topmost;

        _contextMenuOpen = true;
        _menu.IsOpen = true;
    }

    private void SaveConfigNow()
    {
        if (_hwnd == IntPtr.Zero) return;
        var r = GetWindowRectPhys();
        if (_dockSide != null)
        {
            var (ex, ey) = GetDockPosPhys(_dockSide, false);
            _config.LeftPhys = ex;
            _config.TopPhys = ey;
            _config.DockSide = _dockSide;
            _config.AnchorTang = _anchorTang;
        }
        else
        {
            _config.LeftPhys = r.Left;
            _config.TopPhys = r.Top;
            _config.DockSide = null;
        }
        _config.Topmost = _topmost;
        AppConfig.Save(_config);
    }
}
