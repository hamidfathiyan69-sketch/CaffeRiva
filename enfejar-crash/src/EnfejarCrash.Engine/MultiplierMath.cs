using System.Linq;

namespace EnfejarCrash.Engine;

/// <summary>
/// The consolidated Tactical Engine. Predicts the NEXT crash multiplier from
/// history, then suggests a LOWER / EARLIER ("عقب‌تر") cashout via a safety margin.
/// A read of ~2.55x -> suggests ~1.90x. This is a cushion, NOT a prediction.
/// Ported 1:1 from the TS / JS tactical engine used by the other deliverables.
/// </summary>
public static class MultiplierMath
{
    public static double Clamp(double v, double a, double b) => Math.Max(a, Math.Min(b, v));

    public static double Avg(double[] a) => a.Length == 0 ? 0 : a.Average();

    public static double Median(double[] a)
    {
        if (a.Length == 0) return 0;
        var s = a.OrderBy(x => x).ToArray();
        int m = s.Length / 2;
        return s.Length % 2 == 1 ? s[m] : (s[m - 1] + s[m]) / 2.0;
    }

    /// <summary>Robust to the long right tail of crash distributions.</summary>
    public static double Harmonic(double[] a)
    {
        if (a.Length == 0) return 0;
        double inv = a.Sum(v => 1.0 / Math.Max(v, 0.01));
        return a.Length / inv;
    }

    /// <summary>Exponential weights, recent rounds count more.</summary>
    public static double WeightedMean(double[] a)
    {
        if (a.Length == 0) return 0;
        double ws = 0, vs = 0;
        for (int i = 0; i < a.Length; i++)
        {
            double w = Math.Pow(0.85, a.Length - 1 - i);
            ws += w;
            vs += w * a[i];
        }
        return vs / ws;
    }

    public static double Ema(double[] a, double alpha = 0.25)
    {
        if (a.Length == 0) return 0;
        double e = a[0];
        for (int i = 1; i < a.Length; i++) e = alpha * a[i] + (1 - alpha) * e;
        return e;
    }

    public static double StdDev(double[] a)
    {
        if (a.Length < 2) return 0;
        double m = Avg(a);
        return Math.Sqrt(a.Average(v => (v - m) * (v - m)));
    }

    private const double Edge = 0.99; // 1% house edge -> realistic heavy-tailed distribution

    public static double SampleCrash()
    {
        double u = Random.Shared.NextDouble();
        return Clamp(Math.Round(Edge / (1 - u), 2), 1.0, 100.0);
    }

    public static Prediction PredictNext(double[] history, string strategy = "balanced")
    {
        int n = history.Length;
        if (n == 0) return new Prediction(2.0, 0.0, strategy);

        var w = history.Skip(Math.Max(0, n - 40)).ToArray();
        double wm = WeightedMean(w), md = Median(w), em = Ema(history), hm = Harmonic(w);

        double value;
        if (strategy == "conservative") value = 0.6 * hm + 0.4 * md;
        else if (strategy == "aggressive") value = 0.7 * wm + 0.3 * em;
        else value = 0.35 * wm + 0.3 * md + 0.2 * em + 0.15 * hm;

        value = Clamp(value, 1.01, 30);

        // confidence rises with consistency; bounded so crash data isn't always "noisy"
        double cv = StdDev(w) / (Avg(w) == 0 ? 1 : Avg(w));
        double confidence = Clamp(1 - cv / 5, 0.15, 1);
        return new Prediction(value, confidence, strategy);
    }

    public static Tactical TacticalCashout(double pred, double confidence, double marginPct)
    {
        double volAdj = Clamp((1 - confidence) * 8, 0, 8); // uncertain -> a bit more conservative
        double margin = Clamp(marginPct + volAdj, 5, 80);
        double cashout = Clamp(pred * (1 - margin / 100), 1.01, pred); // always <= prediction
        return new Tactical(cashout, margin);
    }

    public static ForecastStep[] Forecast(double[] history, double margin, string strategy, int horizon)
    {
        var sim = history.ToList();
        var outp = new List<ForecastStep>();
        for (int k = 1; k <= horizon; k++)
        {
            var p = PredictNext(sim.ToArray(), strategy);
            var t = TacticalCashout(p.Value, p.Confidence, margin);
            outp.Add(new ForecastStep(k, t.Cashout, p.Confidence, p.Value));
            sim.Add(p.Value);
        }
        return outp.ToArray();
    }
}

public record Prediction(double Value, double Confidence, string Method);
public record Tactical(double Cashout, double MarginPct);
public record ForecastStep(int Step, double Cashout, double Conf, double Pred);
