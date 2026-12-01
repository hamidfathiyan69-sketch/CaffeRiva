using EnfejarCrash.Engine;
using Microsoft.Web.WebView2.Core;
using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Threading.Tasks;
using System.Timers;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;

namespace EnfejarCrash.App;

public partial class MainWindow : Window
{
    private readonly List<double> _history = new();
    private readonly HudWindow _hud = new();
    private readonly TacticalConfig _cfg;
    private Timer? _simTimer;
    private bool _ready; // true only after the constructor finishes (ignore XAML-load events)

    public MainWindow()
    {
        InitializeComponent();
        _cfg = ConfigLoader.Load();
        _hud.Opacity = _cfg.HudOpacity;
        _hud.Show();
        for (int i = 0; i < 40; i++) _history.Add(MultiplierMath.SampleCrash());
        MarginSlider.Value = _cfg.Percent;
        MarginLabel.Content = $"{_cfg.Percent:0}%";
        // make sure the window is actually on-screen and focused
        this.Left = Math.Max(80, SystemParameters.WorkArea.Left + 80);
        this.Top = Math.Max(80, SystemParameters.WorkArea.Top + 80);
        this.WindowState = WindowState.Normal;
        this.Activate();
        Diag.Log("MainWindow constructed; history seeded=" + _history.Count);
        _ready = true; // from now on, control events are real user input
        Loaded += async (_, __) => await InitWebView();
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
            // WebView2 runtime missing / init failure should NOT kill the monitor.
            MessageBox.Show(
                "WebView2 init failed: " + ex.Message +
                "\n\nThe monitor (HUD) still works — use the Sim toggle or the Add box." +
                "\nInstall the WebView2 Runtime if you want the in-app browser.",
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
        string strat = ((ComboBoxItem)StrategyCombo.SelectedItem)?.Content?.ToString() ?? "balanced";
        var pred = MultiplierMath.PredictNext(_history.ToArray(), strat);
        var tac = MultiplierMath.TacticalCashout(pred.Value, pred.Confidence, _cfg.Percent);
        _hud.Update(new HudModel(
            tac.Cashout, pred.Value, tac.MarginPct, pred.Confidence, _history.Count, strat));
    }

    private void SimBtn_Click(object sender, RoutedEventArgs e)
    {
        if (_simTimer == null)
        {
            _simTimer = new Timer(2200);
            _simTimer.Elapsed += (_, __) =>
                Dispatcher.Invoke(() => PushHistory(MultiplierMath.SampleCrash()));
            _simTimer.Start();
            SimBtn.Content = "Sim: on";
        }
        else
        {
            _simTimer.Stop();
            _simTimer.Dispose();
            _simTimer = null;
            SimBtn.Content = "Sim: off";
        }
    }

    private void MarginSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
    {
        // During XAML load the Slider's initial Value fires this handler before
        // MarginLabel / StrategyCombo / _cfg exist -> ignore until ready.
        if (!_ready) return;
        if (MarginLabel == null || StrategyCombo == null || _cfg == null) return;
        _cfg.Percent = MarginSlider.Value;
        MarginLabel.Content = $"{MarginSlider.Value:0}%";
        Recompute();
    }

    private void StrategyCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready) return; // ignore the XAML-load selection event
        Recompute();
    }

    private void AddBtn_Click(object sender, RoutedEventArgs e)
    {
        if (double.TryParse(AddBox.Text, out double v)) PushHistory(v);
        AddBox.Text = "";
    }
}

internal sealed class WebMsg
{
    public string? Type { get; set; }
    public double Value { get; set; }
}
