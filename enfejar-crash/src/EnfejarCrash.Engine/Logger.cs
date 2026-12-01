using System;
using System.IO;

namespace EnfejarCrash.Engine;

/// <summary>Tiny ring-buffer console + file logger (no external deps).</summary>
public sealed class Logger
{
    private readonly string _path;
    private int _count;

    public Logger(string? path = null)
    {
        _path = path ?? Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
            "EnfejarCrash", "log.txt");
        try { Directory.CreateDirectory(Path.GetDirectoryName(_path)!); } catch { }
    }

    public void Info(string msg) => Write("INFO", msg);
    public void Warn(string msg) => Write("WARN", msg);
    public void Error(string msg) => Write("ERR ", msg);

    private void Write(string level, string msg)
    {
        var line = $"[{DateTime.Now:HH:mm:ss}] {level} {msg}";
        Console.WriteLine(line);
        try
        {
            File.AppendAllText(_path, line + Environment.NewLine);
            if (++_count > 500) { _count = 0; } // keep it simple; rotate externally if needed
        }
        catch { }
    }
}
