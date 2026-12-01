using System;
using System.IO;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Threading;

namespace EnfejarCrash.App;

internal static class Diag
{
    private static readonly string Path = System.IO.Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "EnfejarCrash", "startup.log");

    public static void Log(string s)
    {
        try
        {
            Directory.CreateDirectory(System.IO.Path.GetDirectoryName(Path)!);
            File.AppendAllText(Path, $"[{DateTime.Now:HH:mm:ss}] {s}\n");
        }
        catch { /* ignore */ }
    }
}

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
        Diag.Log("App.OnStartup reached");
        base.OnStartup(e);
        DispatcherUnhandledException += (_, ev) => ShowError(ev.Exception);
        AppDomain.CurrentDomain.UnhandledException += (_, ev) =>
            ShowError(ev.ExceptionObject as Exception ?? new Exception("Unknown error"));
        TaskScheduler.UnobservedTaskException += (_, ev) =>
        {
            ShowError(ev.Exception);
            ev.SetObserved();
        };
    }

    private void ShowError(Exception? ex)
    {
        Diag.Log("UNHANDLED: " + (ex?.ToString() ?? "unknown"));
        try
        {
            string dir = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                "EnfejarCrash");
            Directory.CreateDirectory(dir);
            File.AppendAllText(Path.Combine(dir, "crash.log"),
                $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {ex}\n");
        }
        catch { /* ignore logging failure */ }

        MessageBox.Show(
            ex?.ToString() ?? "Unknown error",
            "Enfejar Tactical — Error",
            MessageBoxButton.OK,
            MessageBoxImage.Error);
    }
}
