using System.Diagnostics;

namespace MemoryOrb;

public record MemStatus(int LoadPercent, double TotalGB, double AvailGB);
public record CleanResult(int BeforePct, int AfterPct, double FreedGB, double AvailGB, double TotalGB, int TrimmedProcesses);

public static class MemoryCleaner
{
    private static readonly HashSet<string> SkipNames = new(StringComparer.OrdinalIgnoreCase)
    {
        "Idle", "System", "Registry", "Memory Compression", "Secure System",
        "smss", "csrss", "wininit", "winlogon", "lsass", "lsaiso", "services",
        "fontdrvhost", "dwm"
    };

    public static MemStatus GetStatus()
    {
        var ms = new NativeMethods.MEMORYSTATUSEX
        {
            dwLength = (uint)System.Runtime.InteropServices.Marshal.SizeOf<NativeMethods.MEMORYSTATUSEX>()
        };
        if (NativeMethods.GlobalMemoryStatusEx(ref ms))
        {
            double totalGB = ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
            double availGB = ms.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
            int pct = (int)Math.Clamp(ms.dwMemoryLoad, 0u, 100u);
            return new MemStatus(pct, totalGB, availGB);
        }
        return new MemStatus(50, 64, 32);
    }

    public static CleanResult Clean()
    {
        var before = GetStatus();
        int currentPid = Environment.ProcessId;
        int trimmed = 0;
        IntPtr negOne = new(-1);

        Process[] procs;
        try { procs = Process.GetProcesses(); }
        catch { procs = Array.Empty<Process>(); }

        foreach (var p in procs)
        {
            try
            {
                if (p.Id <= 4 || p.Id == currentPid || SkipNames.Contains(p.ProcessName))
                    continue;

                IntPtr h = NativeMethods.OpenProcess(
                    NativeMethods.PROCESS_SET_QUOTA | NativeMethods.PROCESS_QUERY_LIMITED_INFORMATION,
                    false, p.Id);

                if (h == IntPtr.Zero)
                {
                    h = NativeMethods.OpenProcess(NativeMethods.PROCESS_SET_QUOTA, false, p.Id);
                }

                if (h != IntPtr.Zero)
                {
                    try
                    {
                        bool ok = NativeMethods.EmptyWorkingSet(h);
                        if (!ok)
                            ok = NativeMethods.SetProcessWorkingSetSize(h, negOne, negOne);
                        if (ok) trimmed++;
                    }
                    finally
                    {
                        NativeMethods.CloseHandle(h);
                    }
                }
            }
            catch
            {
                // Protected or exited processes are expected; skip silently.
            }
            finally
            {
                p.Dispose();
            }
        }

        GC.Collect(GC.MaxGeneration, GCCollectionMode.Optimized, false);
        NativeMethods.SetProcessWorkingSetSize(NativeMethods.GetCurrentProcess(), negOne, negOne);

        Thread.Sleep(140);
        var after = GetStatus();
        double freed = Math.Max(0.0, after.AvailGB - before.AvailGB);
        return new CleanResult(before.LoadPercent, after.LoadPercent, freed, after.AvailGB, after.TotalGB, trimmed);
    }
}
