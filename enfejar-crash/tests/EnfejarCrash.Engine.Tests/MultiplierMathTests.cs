using EnfejarCrash.Engine;
using Xunit;

namespace EnfejarCrash.Engine.Tests;

public class MultiplierMathTests
{
    [Fact]
    public void TacticalCashout_IsBelowPrediction()
    {
        var t = MultiplierMath.TacticalCashout(2.55, 0.9, 25);
        Assert.True(t.Cashout < 2.55);
        Assert.Equal(1.91, Math.Round(t.Cashout, 2)); // 2.55 * (1 - 0.25)
    }

    [Fact]
    public void TacticalCashout_NeverBelowMin()
    {
        var t = MultiplierMath.TacticalCashout(1.02, 0.1, 60);
        Assert.True(t.Cashout >= 1.01);
    }

    [Fact]
    public void PredictNext_StableHistory_HighConfidence()
    {
        double[] h = { 2.1, 2.2, 2.0, 2.3, 2.2, 2.4, 2.1, 2.3, 2.2, 2.4 };
        var p = MultiplierMath.PredictNext(h, "balanced");
        Assert.True(p.Confidence > 0.5);
        Assert.InRange(p.Value, 1.5, 3.0);
    }

    [Fact]
    public void Clamp_Works()
    {
        Assert.Equal(5.0, MultiplierMath.Clamp(99, 1, 5));
        Assert.Equal(1.0, MultiplierMath.Clamp(0.2, 1, 5));
    }

    [Fact]
    public void Forecast_HasHorizonSteps_AllBelowPrediction()
    {
        double[] h = { 2.1, 2.2, 2.0, 2.3, 2.2 };
        var f = MultiplierMath.Forecast(h, 25, "balanced", 3);
        Assert.Equal(3, f.Length);
        Assert.All(f, step => Assert.True(step.Cashout <= step.Pred));
    }
}
