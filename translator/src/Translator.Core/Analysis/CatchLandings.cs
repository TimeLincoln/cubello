using System.Globalization;
using System.Text;
using Translator.Core.CodeGen;

namespace Translator.Core.Analysis;

/// <summary>
/// C++ catch blocks of the translated image. Nothing branches to a catch block: the guest's
/// exception runtime jumps there after unwinding. Each landing is therefore translated as its own
/// entry (the rest of its function from that address on), and the function that owns it runs its
/// body through <c>RunWithGuestCatches</c>, which continues at a landing when a throw reaches it.
/// </summary>
public sealed class CatchLandings
{
    public static CatchLandings Current { get; set; } = new([]);

    private readonly Dictionary<uint, uint> _functionByLanding = new();
    private readonly Dictionary<uint, List<uint>> _landingsByFunction = new();

    private CatchLandings(IEnumerable<(uint Function, uint Landing)> entries)
    {
        foreach (var (function, landing) in entries)
        {
            _functionByLanding.Add(landing, function);
            if (!_landingsByFunction.TryGetValue(function, out var landings))
            {
                _landingsByFunction.Add(function, landings = new());
            }
            landings.Add(landing);
        }
    }

    /// <summary>Reads "function end landing" lines (hex).</summary>
    public static CatchLandings Load(string path) =>
        new(File.ReadLines(path)
            .Where(static line => !string.IsNullOrWhiteSpace(line))
            .Select(static line => line.Split(' ', StringSplitOptions.RemoveEmptyEntries))
            .Select(static parts => (Parse(parts[0]), Parse(parts[2]))));

    private static uint Parse(string value) =>
        uint.Parse(value, NumberStyles.HexNumber, CultureInfo.InvariantCulture);

    /// <summary>All landings, so they are translated along with the functions.</summary>
    public IEnumerable<uint> Landings => _functionByLanding.Keys;

    /// <summary>The lowest address code entered at <paramref name="entryPoint"/> may reach.</summary>
    public uint LowerBound(uint entryPoint) => _functionByLanding.GetValueOrDefault(entryPoint, entryPoint);

    /// <summary>Moves the body of a function that owns landings behind the catching entry.</summary>
    public string Wrap(uint entryPoint, string name, string code)
    {
        if (!_landingsByFunction.TryGetValue(entryPoint, out var landings))
        {
            return code;
        }

        var declaration = CxxLinearCodeGenerator.FunctionDefinitionSignature(name);
        var position = code.LastIndexOf(declaration, StringComparison.Ordinal);
        var marker = code.LastIndexOf("// RECOMP_GUEST_ABI", StringComparison.Ordinal);
        if (position < 0 || marker < position)
        {
            throw new InvalidOperationException($"No definition of {name} to wrap for its catch blocks.");
        }

        var wrapper = new StringBuilder();
        foreach (var landing in landings)
        {
            wrapper.AppendLine($"extern \"C\" void func_{landing:X8}(CpuContext* ctx);");
        }
        wrapper.AppendLine(declaration);
        wrapper.AppendLine("{");
        wrapper.AppendLine("    static constexpr GuestCatchLanding landings[] = {");
        foreach (var landing in landings)
        {
            wrapper.AppendLine($"        {{0x{landing:X8}u, &func_{landing:X8}}},");
        }
        wrapper.AppendLine("    };");
        wrapper.AppendLine($"    RunWithGuestCatches(ctx, &{name}_body, landings, {landings.Count}u);");
        wrapper.AppendLine("}");
        wrapper.AppendLine();

        var body = declaration.Replace($" {name}(", $" {name}_body(", StringComparison.Ordinal)
            .Replace("extern \"C\"", "static", StringComparison.Ordinal);
        return "#include \"guest_exception.h\"\n" + code[..position] + body +
               code[(position + declaration.Length)..marker] + wrapper + code[marker..];
    }
}
