using System.IO;
using System.Threading;
using System.Windows;

namespace MemoryOrb;

public static class Program
{
    private const string MutexName = "Local\\MemoryOrb_FloatingBall_SingleInstance";
    private const string ShowEventName = "Local\\MemoryOrb_FloatingBall_Show";

    [STAThread]
    public static void Main()
    {
        using var mutex = new Mutex(true, MutexName, out bool createdNew);
        if (!createdNew)
        {
            try
            {
                if (EventWaitHandle.TryOpenExisting(ShowEventName, out var ev))
                {
                    ev.Set();
                    ev.Dispose();
                }
            }
            catch { }
            return;
        }

        try
        {
            Directory.CreateDirectory(AppConfig.AppDataDir);
        }
        catch { }

        AppDomain.CurrentDomain.UnhandledException += (_, e) =>
        {
            if (e.ExceptionObject is Exception ex)
                OrbWindow.LogError("UnhandledException", ex);
        };

        var app = new Application();
        app.DispatcherUnhandledException += (_, e) =>
        {
            OrbWindow.LogError("DispatcherUnhandledException", e.Exception);
            e.Handled = true;
        };

        EventWaitHandle? showEvent = null;
        try { showEvent = new EventWaitHandle(false, EventResetMode.AutoReset, ShowEventName); }
        catch { }

        var win = new OrbWindow(showEvent);
        app.Run(win);
        GC.KeepAlive(mutex);
    }
}
