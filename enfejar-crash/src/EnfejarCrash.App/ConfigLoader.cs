using System;
using EnfejarCrash.Engine;
using System.IO;
using System.Text.Json;

namespace EnfejarCrash.App;

/// <summary>Reads config.json from next to the .exe (falls back to defaults).</summary>
internal static class ConfigLoader
{
    public static TacticalConfig Load()
    {
        try
        {
            string file = Path.Combine(AppContext.BaseDirectory, "config.json");
            if (File.Exists(file))
            {
                var cfg = JsonSerializer.Deserialize<TacticalConfig>(File.ReadAllText(file));
                if (cfg != null) return cfg;
            }
        }
        catch { /* ignore and use defaults */ }
        return new TacticalConfig();
    }
}
