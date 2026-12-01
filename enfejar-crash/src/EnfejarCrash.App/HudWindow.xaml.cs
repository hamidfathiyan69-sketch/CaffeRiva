using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;

namespace EnfejarCrash.App;

public partial class HudWindow : Window
{
    public HudWindow() => InitializeComponent();

    public void Update(HudModel m)
    {
        Num.Text = m.Cashout.ToString("0.00") + "x";
        Pred.Text = "pred " + m.Predicted.ToString("0.00") + "x";
        MarginTxt.Text = "-" + m.Margin.ToString("0") + "%";
        Conf.Text = (m.Confidence * 100).ToString("0") + "%";
        Strat.Text = m.Strategy;
    }

    private void Border_MouseDown(object sender, MouseButtonEventArgs e)
    {
        if (e.LeftButton == MouseButtonState.Pressed) DragMove();
    }

    private void CloseBtn_Click(object sender, RoutedEventArgs e) => Hide();
}
