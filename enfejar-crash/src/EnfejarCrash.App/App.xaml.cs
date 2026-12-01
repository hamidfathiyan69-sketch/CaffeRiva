using System;
using System.IO;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Threading;

namespace EnfejarCrash.App;

public partial class App : Application
{
    protected override void OnStartup(StartupEventArgs e)
    {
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
