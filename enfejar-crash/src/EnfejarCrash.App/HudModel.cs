namespace EnfejarCrash.App;

/// <summary>Snapshot pushed from the engine to the floating HUD.</summary>
public record HudModel(
    double Cashout,
    double Predicted,
    double Margin,
    double Confidence,
    int Samples,
    string Strategy);
