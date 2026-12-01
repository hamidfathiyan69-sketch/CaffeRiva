namespace EnfejarCrash.Engine;

/// <summary>Loaded from config.json next to the .exe.</summary>
public class TacticalConfig
{
    public double DefaultMultiplier { get; set; } = 2.0;
    public double Min { get; set; } = 1.01;
    public double Max { get; set; } = 1000;
    public double Percent { get; set; } = 25;   // base tactical margin %
    public bool Enabled { get; set; } = true;
    public string Strategy { get; set; } = "balanced"; // conservative | balanced | aggressive
    public string Home { get; set; } = "https://games.parsiga.co";
    public double HudOpacity { get; set; } = 0.9;
}
