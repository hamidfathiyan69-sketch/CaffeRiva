using System.Windows;
using System.Windows.Input;

namespace EnfejarCrash.App;

public partial class HudWindow : Window
{
    public HudWindow() => InitializeComponent();

    public void Update(double cashout)
    {
        Num.Text = cashout.ToString("0.00") + "x";
    }

    private void Border_MouseDown(object sender, MouseButtonEventArgs e)
    {
        if (e.LeftButton == MouseButtonState.Pressed) DragMove();
    }
}
