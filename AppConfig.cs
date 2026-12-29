using System.IO;
using System.Text.Json;
using Microsoft.Win32;

namespace MemoryOrb;

public class AppConfigData
{
    public int? LeftPhys { get; set; }
    public int? TopPhys { get; set; }
    public string? DockSide { get; set; }
    public double? AnchorTang { get; set; }
    public bool Topmost { get; set; } = true;
    public bool AutoStartInitialized { get; set; }
}

public static class AppConfig
{
    public static readonly string AppDataDir = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MemoryOrb");

    public static readonly string ConfigPath = Path.Combine(AppDataDir, "config.json");
    public static readonly string WebViewDataDir = Path.Combine(AppDataDir, "WebView2Data");
    private const string RunKeyPath = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string StartupApprovedPath = @"Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run";
    private const string ValueName = "MemoryOrb";

    public static AppConfigData Load()
    {
        try
        {
            if (File.Exists(ConfigPath))
            {
                string json = File.ReadAllText(ConfigPath);
                var data = JsonSerializer.Deserialize<AppConfigData>(json);
                if (data != null) return data;
            }
        }
        catch { }
        return new AppConfigData();
    }

    public static void Save(AppConfigData data)
    {
        try
        {
            Directory.CreateDirectory(AppDataDir);
            File.WriteAllText(ConfigPath, JsonSerializer.Serialize(data, new JsonSerializerOptions { WriteIndented = true }));
        }
        catch { }
    }

    public static bool? GetInstallerAutoStartPreference()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(@"Software\MemoryOrb", false);
            var val = key?.GetValue("AutoStartPreference");
            if (val is int n) return n != 0;
            if (val is string s && int.TryParse(s, out int sn)) return sn != 0;
            return null;
        }
        catch
        {
            return null;
        }
    }

    public static bool IsAutoStartEnabled()
    {
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(RunKeyPath, false);
            var val = key?.GetValue(ValueName) as string;
            if (string.IsNullOrWhiteSpace(val)) return false;

            using var approved = Registry.CurrentUser.OpenSubKey(StartupApprovedPath, false);
            if (approved?.GetValue(ValueName) is byte[] bytes && bytes.Length > 0)
            {
                return bytes[0] == 2;
            }
            return true;
        }
        catch
        {
            return false;
        }
    }

    public static void SetAutoStart(bool enable)
    {
        try
        {
            using var key = Registry.CurrentUser.CreateSubKey(RunKeyPath, true);
            if (enable)
            {
                string exe = Environment.ProcessPath ?? System.Diagnostics.Process.GetCurrentProcess().MainModule!.FileName!;
                key.SetValue(ValueName, $"\"{exe}\"", RegistryValueKind.String);

                using var approved = Registry.CurrentUser.CreateSubKey(StartupApprovedPath, true);
                approved.SetValue(ValueName, new byte[] { 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, RegistryValueKind.Binary);
            }
            else
            {
                key.DeleteValue(ValueName, false);
                using var approved = Registry.CurrentUser.OpenSubKey(StartupApprovedPath, true);
                approved?.DeleteValue(ValueName, false);
            }
        }
        catch { }
    }
}
