using System.Text;
using System.Text.Json;

namespace AstroEngine.Tools.CodexMcp;

internal static class Program
{
    private const int MaxMessageBytes = 1024 * 1024;
    private const string LatestProtocolVersion = "2025-11-25";
    private static readonly JsonSerializerOptions JsonOptions = new() { PropertyNamingPolicy = JsonNamingPolicy.CamelCase };

    private static int Main(string[] args)
    {
        Console.InputEncoding = new UTF8Encoding(false, true);
        Console.OutputEncoding = new UTF8Encoding(false);
        try
        {
            var (root, allowedRoots) = ParseArguments(args);
            var access = ProjectAccess.Create(root, allowedRoots);
            RunProtocol(access);
            return 0;
        }
        catch (Exception exception) when (exception is ArgumentException or IOException or UnauthorizedAccessException)
        {
            Console.Error.WriteLine(exception.Message);
            return 2;
        }
    }

    private static (string Root, string[] AllowedRoots) ParseArguments(string[] args)
    {
        string? root = null;
        var allowedRoots = new List<string>();
        for (var index = 0; index < args.Length; ++index)
        {
            if (args[index] == "--project-root" && index + 1 < args.Length) root = args[++index];
            else if (args[index] == "--allow-root" && index + 1 < args.Length) allowedRoots.Add(args[++index]);
            else throw new ArgumentException("Usage: AstroEngine.CodexMcp --project-root <path> --allow-root <relative-path> [--allow-root <relative-path> ...]");
        }
        if (string.IsNullOrWhiteSpace(root) || allowedRoots.Count == 0)
            throw new ArgumentException("A project root and at least one explicit read root are required.");
        return (root, allowedRoots.ToArray());
    }

    private static void RunProtocol(ProjectAccess access)
    {
        var input = new BufferedStream(Console.OpenStandardInput());
        while (true)
        {
            var line = ReadLine(input);
            if (line is null) return;
            if (line.Length == 0) continue;
            try
            {
                using var document = JsonDocument.Parse(line);
                var request = document.RootElement;
                if (request.ValueKind != JsonValueKind.Object
                    || !request.TryGetProperty("jsonrpc", out var version) || version.ValueKind != JsonValueKind.String
                    || version.GetString() != "2.0"
                    || !request.TryGetProperty("method", out var methodElement) || methodElement.ValueKind != JsonValueKind.String)
                {
                    WriteError(null, -32600, "Invalid JSON-RPC request.");
                    continue;
                }
                var method = methodElement.GetString()!;
                var hasId = request.TryGetProperty("id", out var id);
                if (!hasId) continue;
                if (id.ValueKind is not (JsonValueKind.String or JsonValueKind.Number or JsonValueKind.Null))
                {
                    WriteError(id, -32600, "Request id must be a string, number, or null.");
                    continue;
                }

                try
                {
                    var result = Dispatch(access, method, GetParams(request), out var isNotification);
                    if (!isNotification) WriteResult(id, result);
                }
                catch (Exception exception) when (exception is ArgumentException or IOException or UnauthorizedAccessException
                    or InvalidDataException or JsonException or DirectoryNotFoundException or NotSupportedException)
                {
                    WriteToolOrRequestError(id, method, exception.Message);
                }
            }
            catch (JsonException)
            {
                WriteError(null, -32700, "Parse error.");
            }
        }
    }

    private static object? Dispatch(ProjectAccess access, string method, JsonElement parameters, out bool notification)
    {
        notification = false;
        switch (method)
        {
            case "initialize":
                var requestedVersion = parameters.TryGetProperty("protocolVersion", out var requested)
                    && requested.ValueKind == JsonValueKind.String ? requested.GetString() : null;
                return new
                {
                    protocolVersion = requestedVersion is "2025-11-25" or "2025-06-18" or "2025-03-26"
                        ? requestedVersion : LatestProtocolVersion,
                    capabilities = new { tools = new { listChanged = false } },
                    serverInfo = new { name = "AstroEngine Codex Bridge", version = "0.1.0" },
                    instructions = "Reads only explicitly named UTF-8 files within startup-granted roots. Creates new Scene-plan, inert C# change-proposal, or inert native optimization-proposal drafts only in AI/Plans; the Editor must validate and review them. This server does not apply native source, execute code, run builds, access the network, or modify scenes/scripts directly."
                };
            case "notifications/initialized":
                notification = true;
                return null;
            case "ping":
                return new { };
            case "tools/list":
                return new { tools = ToolDefinitions() };
            case "tools/call":
                return CallTool(access, parameters);
            default:
                throw new NotSupportedException("Unsupported MCP method.");
        }
    }

    private static JsonElement GetParams(JsonElement request) => request.TryGetProperty("params", out var parameters)
        && parameters.ValueKind == JsonValueKind.Object ? parameters : JsonDocument.Parse("{}").RootElement.Clone();

    private static object[] ToolDefinitions() =>
    [
        new
        {
            name = "list_project_files",
            description = "Lists supported text file paths only inside directories explicitly granted when the server starts. Does not read file contents.",
            inputSchema = Schema("""{"type":"object","properties":{},"additionalProperties":false}"""),
            annotations = new { readOnlyHint = true, destructiveHint = false, openWorldHint = false }
        },
        new
        {
            name = "read_project_files",
            description = "Reads 1-32 explicitly named UTF-8 text files under startup-granted project roots. Paths, links, generated folders, common secret files and common embedded credentials are screened; limits are 128 KiB per file and 512 KiB total.",
            inputSchema = Schema("""{"type":"object","properties":{"paths":{"type":"array","items":{"type":"string","maxLength":512},"minItems":1,"maxItems":32}},"required":["paths"],"additionalProperties":false}"""),
            annotations = new { readOnlyHint = true, destructiveHint = false, openWorldHint = false }
        },
        new
        {
            name = "create_change_plan",
            description = "Creates a new bounded .astro-codex-plan draft in an existing AI/Plans directory. It never overwrites a file or applies the plan. The Editor performs authoritative parsing, dry-run, diff review and separate user confirmation.",
            inputSchema = Schema("""{"type":"object","properties":{"planId":{"type":"string","pattern":"^[A-Za-z0-9_-]{1,64}$"},"contents":{"type":"string","maxLength":1048576}},"required":["planId","contents"],"additionalProperties":false}"""),
            annotations = new { readOnlyHint = false, destructiveHint = false, openWorldHint = false, idempotentHint = false }
        },
        new
        {
            name = "create_csharp_change_proposal",
            description = "Creates a new inert .astro-csharp-change proposal under AI/Plans for one existing .cs file under Scripts. The script must be in startup-granted read roots; the bridge reads it to bind SHA-256. The Editor must preview and receive separate confirmation. The proposal is never built or executed by this tool.",
            inputSchema = Schema("""{"type":"object","properties":{"proposalId":{"type":"string","pattern":"^[A-Za-z0-9_-]{1,64}$"},"scriptPath":{"type":"string","minLength":1,"maxLength":512},"replacementSource":{"type":"string","maxLength":245760}},"required":["proposalId","scriptPath","replacementSource"],"additionalProperties":false}"""),
            annotations = new { readOnlyHint = false, destructiveHint = false, openWorldHint = false, idempotentHint = false }
        },
        new
        {
            name = "create_native_optimization_proposal",
            description = "Creates a new bounded, inert native optimization proposal under AI/Plans. Version 1 accepts one full .cpp/.hpp replacement below engine/runtime or engine/scene. Version 2 accepts one exact old/new UTF-8 fragment pair only for editor/main.cpp; the old fragment must occur exactly once and the draft binds the whole base file SHA-256. It never overwrites an existing ID. The Editor only shows a read-only diff; this tool never edits, builds, or executes source.",
            inputSchema = Schema("""{"type":"object","properties":{"proposalId":{"type":"string","pattern":"^[A-Za-z0-9_-]{1,64}$"},"sourcePath":{"type":"string","minLength":1,"maxLength":512},"summary":{"type":"string","minLength":1,"maxLength":512},"replacementSource":{"type":"string","maxLength":225280},"patchOldText":{"type":"string","maxLength":131072},"patchNewText":{"type":"string","maxLength":131072},"expectedBaseSha256":{"type":"string","pattern":"^[0-9a-f]{64}$"}},"required":["proposalId","sourcePath","summary","replacementSource"],"additionalProperties":false}"""),
            annotations = new { readOnlyHint = false, destructiveHint = false, openWorldHint = false, idempotentHint = false }
        }
    ];

    private static JsonElement Schema(string text)
    {
        using var document = JsonDocument.Parse(text);
        return document.RootElement.Clone();
    }

    private static object CallTool(ProjectAccess access, JsonElement parameters)
    {
        if (!parameters.TryGetProperty("name", out var nameElement) || nameElement.ValueKind != JsonValueKind.String)
            return ToolError("Tool name is required.");
        var name = nameElement.GetString();
        var arguments = parameters.TryGetProperty("arguments", out var provided)
            && provided.ValueKind == JsonValueKind.Object ? provided : JsonDocument.Parse("{}").RootElement.Clone();
        try
        {
            string text = name switch
            {
                "list_project_files" => JsonSerializer.Serialize(access.ListFiles(), JsonOptions),
                "read_project_files" => JsonSerializer.Serialize(ReadFiles(access, arguments), JsonOptions),
                "create_change_plan" => CreatePlan(access, arguments),
                "create_csharp_change_proposal" => CreateCSharpChangeProposal(access, arguments),
                "create_native_optimization_proposal" => CreateNativeOptimizationProposal(access, arguments),
                _ => throw new NotSupportedException("Unknown AstroEngine tool.")
            };
            return new { content = new[] { new { type = "text", text } }, isError = false };
        }
        catch (Exception exception) when (exception is ArgumentException or IOException or UnauthorizedAccessException
            or InvalidDataException or NotSupportedException or JsonException or DirectoryNotFoundException)
        {
            return ToolError(exception.Message);
        }
    }

    private static object[] ReadFiles(ProjectAccess access, JsonElement arguments)
    {
        if (!arguments.TryGetProperty("paths", out var paths) || paths.ValueKind != JsonValueKind.Array)
            throw new ArgumentException("paths must be an array of explicit relative paths.");
        var requested = paths.EnumerateArray().Select(item => item.ValueKind == JsonValueKind.String
            ? item.GetString()! : throw new ArgumentException("Every path must be a string.")).ToArray();
        return access.ReadFiles(requested).Select(file => (object)new { path = file.Path, contents = file.Contents }).ToArray();
    }

    private static string CreatePlan(ProjectAccess access, JsonElement arguments)
    {
        if (!arguments.TryGetProperty("planId", out var id) || id.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("contents", out var contents) || contents.ValueKind != JsonValueKind.String)
            throw new ArgumentException("planId and contents are required strings.");
        var path = access.CreatePlan(id.GetString()!, contents.GetString()!);
        return $"Created new draft at {path}. No scene was changed. Open this plan in the Editor, inspect its dry-run diff, and explicitly apply it there if correct.";
    }

    private static string CreateCSharpChangeProposal(ProjectAccess access, JsonElement arguments)
    {
        if (!arguments.TryGetProperty("proposalId", out var id) || id.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("scriptPath", out var scriptPath) || scriptPath.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("replacementSource", out var source) || source.ValueKind != JsonValueKind.String)
            throw new ArgumentException("proposalId, scriptPath and replacementSource are required strings.");
        var path = access.CreateCSharpChangeProposal(id.GetString()!, scriptPath.GetString()!, source.GetString()!);
        return $"Created inert code-change proposal at {path}. It is bound to the current source hash. No script was changed, built or executed. Open it in the Editor to inspect the diff; Apply requires a separate confirmation.";
    }

    private static string CreateNativeOptimizationProposal(ProjectAccess access, JsonElement arguments)
    {
        if (!arguments.TryGetProperty("proposalId", out var id) || id.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("sourcePath", out var sourcePath) || sourcePath.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("summary", out var summary) || summary.ValueKind != JsonValueKind.String
            || !arguments.TryGetProperty("replacementSource", out var replacement) || replacement.ValueKind != JsonValueKind.String)
            throw new ArgumentException("proposalId, sourcePath, summary and replacementSource are required strings.");
        string? expectedHash = null;
        if (arguments.TryGetProperty("expectedBaseSha256", out var expected))
        {
            if (expected.ValueKind != JsonValueKind.String)
                throw new ArgumentException("expectedBaseSha256 must be a lowercase SHA-256 string when supplied.");
            expectedHash = expected.GetString();
        }
        string? patchOldText = null;
        string? patchNewText = null;
        if (arguments.TryGetProperty("patchOldText", out var oldFragment))
        {
            if (oldFragment.ValueKind != JsonValueKind.String)
                throw new ArgumentException("patchOldText must be a string when supplied.");
            patchOldText = oldFragment.GetString();
        }
        if (arguments.TryGetProperty("patchNewText", out var newFragment))
        {
            if (newFragment.ValueKind != JsonValueKind.String)
                throw new ArgumentException("patchNewText must be a string when supplied.");
            patchNewText = newFragment.GetString();
        }
        var path = access.CreateNativeOptimizationProposal(id.GetString()!, sourcePath.GetString()!,
            summary.GetString()!, replacement.GetString()!, expectedHash, patchOldText, patchNewText);
        return $"Created inert native optimization proposal at {path}, bound to the current base SHA-256. No project source was changed, built, or executed. Open it in the Editor for read-only review.";
    }

    private static object ToolError(string message) => new
    {
        content = new[] { new { type = "text", text = message } },
        isError = true
    };

    private static void WriteToolOrRequestError(JsonElement id, string method, string message)
    {
        if (method == "tools/call") WriteResult(id, ToolError(message));
        else WriteError(id, method == "initialize" ? -32602 : -32601, message);
    }

    private static void WriteResult(JsonElement id, object? result) => Console.Out.WriteLine(JsonSerializer.Serialize(
        new { jsonrpc = "2.0", id, result }, JsonOptions));

    private static void WriteError(JsonElement? id, int code, string message) => Console.Out.WriteLine(JsonSerializer.Serialize(
        new { jsonrpc = "2.0", id, error = new { code, message } }, JsonOptions));

    private static string? ReadLine(Stream input)
    {
        using var buffer = new MemoryStream();
        var sawByte = false;
        while (true)
        {
            var value = input.ReadByte();
            if (value < 0) return sawByte ? DecodeLine(buffer) : null;
            sawByte = true;
            if (value == '\n') return DecodeLine(buffer);
            if (buffer.Length >= MaxMessageBytes) throw new InvalidDataException("MCP request exceeds the 1 MiB message limit.");
            buffer.WriteByte((byte)value);
        }
    }

    private static string DecodeLine(MemoryStream buffer)
    {
        var bytes = buffer.ToArray();
        var length = bytes.Length > 0 && bytes[^1] == '\r' ? bytes.Length - 1 : bytes.Length;
        return new UTF8Encoding(false, true).GetString(bytes, 0, length);
    }
}
