using System.Globalization;
using System.Numerics;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Component;
using CUE4Parse.UE4.Assets.Exports.Component.StaticMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;

// The names of the parts of a map, such as A Main, and the boxes where each one is. Only text and numbers, for the trainer (docs/TRAINER.md).
sealed partial class Map {
    // What a property with an enum says, without the name of the enum: "ECalloutRegion::Main" is Main.
    static string Said(UObject? o, Func<string, bool> which) {
        foreach (var q in o?.Properties ?? [])
            if (which(q.Name.Text) && q.Tag?.GenericValue?.ToString() is { Length: > 0 } v) {
                var s = v[(v.LastIndexOf(':') + 1)..].Trim();
                if (s is not ("None" or "MAX" or "")) return s;
            }
        return "";
    }

    // "MidTop" and "Mid_Top" are Mid Top.
    static string Spaced(string s) {
        var r = "";
        for (var i = 0; i < s.Length; i++) {
            if (s[i] == '_') r += ' ';
            else r += (i > 0 && char.IsUpper(s[i]) && char.IsLower(s[i - 1]) ? " " : "") + s[i];
        }
        return string.Join(' ', r.Split(' ', StringSplitOptions.RemoveEmptyEntries));
    }

    public void ConvertAreas(string output) {
        PropertyUtil.SearchPropertyInTemplate = true;
        var lines = new List<string>();
        var levels = game.Files.Keys.Where(k => k.Contains($"/Maps/{code}/", StringComparison.OrdinalIgnoreCase) && k.EndsWith(".umap", StringComparison.OrdinalIgnoreCase)
            && k.Contains("Callout", StringComparison.OrdinalIgnoreCase)).ToList();
        foreach (var n in levels)
            try {
                foreach (var o in game.LoadPackage(n[..n.LastIndexOf('.')]).GetExports()) {
                    if (o is not UStaticMeshComponent c) continue;
                    var owner = c.Outer?.Load();
                    static bool Region(string p) => p.Contains("Region") && !p.Contains("Super");
                    static bool Super(string p) => p.Contains("SuperRegion");
                    var name = Said(owner, Region) is { Length: > 0 } a ? a : Said(o, Region);
                    var super = Said(owner, Super) is { Length: > 0 } b ? b : Said(o, Super);
                    if (name == "" && super == "") continue;
                    var box = c.GetStaticMesh().Load<UStaticMesh>()?.RenderData?.Bounds;
                    if (box == null) continue;
                    var m = InWorld(c);
                    var middle = Vector3.Transform(new Vector3((float)box.Origin.X, (float)box.Origin.Y, (float)box.Origin.Z), m);
                    var x = new Vector3(m.M11, m.M12, m.M13) * (float)box.BoxExtent.X;
                    var y = new Vector3(m.M21, m.M22, m.M23) * (float)box.BoxExtent.Y;
                    var z = new Vector3(m.M31, m.M32, m.M33) * (float)box.BoxExtent.Z;
                    lines.Add(string.Create(CultureInfo.InvariantCulture,
                        $"area {middle.X:0.0} {middle.Y:0.0} {middle.Z:0.0} {MathF.Atan2(x.Y, x.X) * 57.29578f:0.00} {x.Length():0.0} {y.Length():0.0} {z.Length():0.0} {(super == "" ? "-" : super)} {Spaced(name)}").TrimEnd());
                }
            } catch (Exception e) {
                Log.Step("Notice", $"{n}: {e.Message}");
            }
        Log.Step("Reading the names of the places", $"{lines.Count}, from {levels.Count} levels");
        // also when there is none: it is not looked for again each time the map opens
        File.WriteAllText(output + ".tmp", "areas 1\n" + string.Concat(lines.Distinct().Select(l => l + "\n")) + $"end {lines.Distinct().Count()}\n");
        File.Move(output + ".tmp", output, true);
    }
}
