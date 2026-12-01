using EnfejarCrash.Engine;
using Microsoft.Web.WebView2.Core;
using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Input;

namespace EnfejarCrash.App;

public partial class MainWindow : Window
{
    private readonly List<double> _history = new();
    private readonly HudWindow _hud = new();
    private readonly TacticalConfig _cfg;

    // Fixed tactical settings (kept simple — just show the number).
    private const double Margin = 25;          // safety margin %  (2.55x -> ~1.90x)
    private const string Strategy = "balanced";

    public MainWindow()
    {
        InitializeComponent();
        _cfg = ConfigLoader.Load();
        _hud.Opacity = _cfg.HudOpacity;
        for (int i = 0; i < 40; i++) _history.Add(MultiplierMath.SampleCrash());
        this.Left = Math.Max(80, SystemParameters.WorkArea.Left + 80);
        this.Top = Math.Max(80, SystemParameters.WorkArea.Top + 80);
        this.WindowState = WindowState.Normal;
        this.Activate();
        Diag.Log("MainWindow constructed; history seeded=" + _history.Count);
        Loaded += async (_, __) =>
        {
            // 'this' is shown now, so it can own the HUD. The HUD then floats
            // above the game browser only, NOT above every other program.
            _hud.Owner = this;
            _hud.Show();
            await InitWebView();
        };
    }

    private async Task InitWebView()
    {
        try
        {
            await WebView.EnsureCoreWebView2Async();
            WebView.CoreWebView2!.WebMessageReceived += OnWebMessage;
            await WebView.CoreWebView2.AddScriptToExecuteOnDocumentCreatedAsync(
                EnfejarCrash.App.WebViewHelpers.InjectedScript.Script);
            WebView.CoreWebView2.Navigate(_cfg.Home);
            Recompute();
            Diag.Log("WebView initialized, navigating to " + _cfg.Home);
        }
        catch (Exception ex)
        {
            Diag.Log("WebView init failed: " + ex.Message);
            MessageBox.Show(
                "WebView2 init failed: " + ex.Message +
                "\n\nInstall the WebView2 Runtime if you want the in-app browser.",
                "Enfejar Tactical",
                MessageBoxButton.OK,
                MessageBoxImage.Warning);
            Recompute();
        }
    }

    private void GoBtn_Click(object sender, RoutedEventArgs e) => Navigate(UrlBox.Text);

    private void Navigate(string url)
    {
        if (string.IsNullOrWhiteSpace(url)) return;
        if (!url.StartsWith("http", StringComparison.OrdinalIgnoreCase)) url = "https://" + url;
        WebView.CoreWebView2?.Navigate(url);
    }

    private void OnWebMessage(object? sender, CoreWebView2WebMessageReceivedEventArgs e)
    {
        try
        {
            var msg = JsonSerializer.Deserialize<WebMsg>(e.WebMessageAsJson);
            if (msg != null && msg.Type == "round") PushHistory(msg.Value);
        }
        catch { /* ignore malformed messages */ }
    }

    private void PushHistory(double v)
    {
        if (!double.IsFinite(v) || v <= 0) return;
        v = Math.Round(v, 2);
        if (v < 1 || v > 1000) return;
        if (_history.Count > 119) _history.RemoveAt(0);
        _history.Add(v);
        Recompute();
    }

    private void Recompute()
    {
        var pred = MultiplierMath.PredictNext(_history.ToArray(), Strategy);
        var tac = MultiplierMath.TacticalCashout(pred.Value, pred.Confidence, Margin);
        _hud.Update(tac.Cashout); // just the one number
    }
}

internal sealed class WebMsg
{
    public string? Type { get; set; }
    public double Value { get; set; }
}
