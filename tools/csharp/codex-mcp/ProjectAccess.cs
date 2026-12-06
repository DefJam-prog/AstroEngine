using System.Text;
using System.Text.RegularExpressions;
using System.Security.Cryptography;

namespace AstroEngine.Tools.CodexMcp;

internal sealed class ProjectAccess
{
    private const int MaxFilesPerRead = 32;
    private const int MaxFileBytes = 128 * 1024;
    private const int MaxTotalBytes = 512 * 1024;
    private const int MaxListedFiles = 256;
    private const int MaxEnumeratedEntries = 4096;
    private const int MaxPlanBytes = 1024 * 1024;
    private const int MaxCodeChangeBytes = 256 * 1024;
    private const int MaxCodeSourceBytes = 240 * 1024;
    private const int MaxNativeProposalBytes = 256 * 1024;
    private const int MaxNativeSourceBytes = 220 * 1024;
    private const int MaxNativePatchBytes = 128 * 1024;
    private const int MaxNativeBaseBytes = 2 * 1024 * 1024;
    private const int MaxNativeSummaryBytes = 512;
    private const int MaxDepth = 8;
    private static readonly StringComparer PathComparer = OperatingSystem.IsWindows()
        ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
    private static readonly StringComparison PathComparison = OperatingSystem.IsWindows()
        ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);
    private static readonly HashSet<string> TextExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".md", ".txt", ".scene", ".astro", ".astrolevel", ".astrocampaign",
        ".json", ".xml", ".yaml", ".yml", ".toml", ".csv", ".ini", ".cs",
        ".h", ".hpp", ".c", ".cpp", ".cmake", ".glsl", ".sc", ".shader"
    };
    private static readonly HashSet<string> DeniedComponents = new(StringComparer.OrdinalIgnoreCase)
    {
        ".git", ".astro", ".codex", "build", "out", "bin", "obj", "artifacts",
        "secret", "secrets", "credentials", "credential", "private", "certificates",
        "node_modules", ".vs", ".vscode", ".ssh", ".aws", ".azure", ".nuget", "usersecrets"
    };
    private static readonly HashSet<string> DeniedFiles = new(StringComparer.OrdinalIgnoreCase)
    {
        ".env", "credentials", "credentials.json", "credentials.xml", "secrets.json",
        "appsettings.secrets.json", ".npmrc", ".pypirc", ".netrc", "id_rsa", "id_ed25519",
        "id_ecdsa", "id_dsa", "authorized_keys", "known_hosts", "token"
    };
    private static readonly HashSet<string> DeniedExtensions = new(StringComparer.OrdinalIgnoreCase)
    {
        ".pem", ".key", ".p12", ".pfx", ".keystore", ".jks", ".pdb", ".exe", ".dll", ".lib", ".asc", ".gpg"
    };
    private static readonly string[] CredentialKeys =
    {
        "api_key", "api-key", "apikey", "access_token", "access-token", "client_secret", "client-secret",
        "password", "passwd", "pwd"
    };
    private static readonly string[] PlaceholderWords =
    {
        "example", "changeme", "change_me", "placeholder", "your_", "replace", "dummy", "redacted"
    };

    private readonly string root;
    private readonly string[] allowedRoots;

    private ProjectAccess(string rootPath, string[] roots)
    {
        root = rootPath;
        allowedRoots = roots;
    }

    public static ProjectAccess Create(string rootPath, IEnumerable<string> requestedRoots)
    {
        var root = Path.GetFullPath(rootPath);
        if (!Directory.Exists(root) || HasReparsePointInAncestors(root))
            throw new ArgumentException("Project root must exist and must not be a symbolic link or junction.");

        var roots = requestedRoots.Select(NormalizeRelativePath).Distinct(PathComparer).ToArray();
        if (roots.Length == 0 || roots.Length > 32)
            throw new ArgumentException("Specify between 1 and 32 explicit allowed roots.");

        foreach (var allowed in roots)
        {
            ValidateNotDenied(allowed);
            var full = ResolveWithoutLinks(root, allowed);
            if (!Directory.Exists(full) && !File.Exists(full))
                throw new ArgumentException($"Allowed root does not exist: {allowed}");
        }
        return new ProjectAccess(root, roots);
    }

    public IReadOnlyList<string> ListFiles()
    {
        var found = new SortedSet<string>(PathComparer);
        var entryBudget = MaxEnumeratedEntries;
        foreach (var allowed in allowedRoots)
        {
            var full = ResolveWithoutLinks(root, allowed);
            if (File.Exists(full))
            {
                if (IsTextPath(allowed)) found.Add(allowed);
                continue;
            }
            Enumerate(full, allowed, 0, found, ref entryBudget);
            if (found.Count >= MaxListedFiles) break;
        }
        return found.Take(MaxListedFiles).ToArray();
    }

    public IReadOnlyList<(string Path, string Contents)> ReadFiles(IEnumerable<string> requested,
        int maxFileBytes = MaxFileBytes, int maxTotalBytes = MaxTotalBytes)
    {
        if (maxFileBytes is < 1 or > MaxNativeBaseBytes || maxTotalBytes < maxFileBytes || maxTotalBytes > MaxNativeBaseBytes)
            throw new ArgumentOutOfRangeException(nameof(maxFileBytes), "Read byte limits exceed the host hard cap.");
        var paths = requested.Select(NormalizeRelativePath).ToArray();
        if (paths.Length is < 1 or > MaxFilesPerRead)
            throw new ArgumentException("Read request must contain 1 to 32 paths.");

        var seen = new HashSet<string>(PathComparer);
        var result = new List<(string, string)>(paths.Length);
        var totalBytes = 0;
        foreach (var path in paths)
        {
            ValidateNotDenied(path);
            if (!seen.Add(path)) throw new ArgumentException("Read request contains duplicate paths.");
            if (!IsGranted(path)) throw new UnauthorizedAccessException("Requested file is outside the explicitly granted roots.");
            if (!IsTextPath(path)) throw new UnauthorizedAccessException("Only supported text files may be read.");

            var full = ResolveWithoutLinks(root, path);
            var info = new FileInfo(full);
            if (!info.Exists || (info.Attributes & FileAttributes.Directory) != 0)
                throw new FileNotFoundException("Requested project file was not found.");
            if (info.Length > maxFileBytes || info.Length > maxTotalBytes - totalBytes)
                throw new IOException("Requested files exceed the bounded read budget.");
            var bytes = File.ReadAllBytes(full);
            if (bytes.Length > maxFileBytes || bytes.Length > maxTotalBytes - totalBytes)
                throw new IOException("Requested files changed or exceeded the bounded read budget.");
            totalBytes += bytes.Length;
            var contents = StrictUtf8.GetString(bytes);
            if (contents.Contains('\0')) throw new InvalidDataException("Binary content is not returned by the project reader.");
            if (AppearsSensitive(contents)) throw new UnauthorizedAccessException("File was withheld by the credential-content heuristic.");
            result.Add((path, contents));
        }
        return result;
    }

    public string CreatePlan(string planId, string contents)
    {
        if (!Regex.IsMatch(planId, "\\A[a-zA-Z0-9_-]{1,64}\\z", RegexOptions.CultureInvariant))
            throw new ArgumentException("Plan ID must contain 1-64 ASCII letters, digits, '-' or '_'.");
        var bytes = StrictUtf8.GetBytes(contents);
        if (bytes.Length is < 1 or > MaxPlanBytes)
            throw new ArgumentException("Plan content must be between 1 byte and 1 MiB.");
        var lines = contents.Replace("\r\n", "\n", StringComparison.Ordinal).Split('\n');
        if (lines.Length < 4 || lines[0] != "ASTRO_CODEX_PLAN 1" || !lines[^2].Equals("END", StringComparison.Ordinal)
            || lines[^1].Length != 0)
            throw new ArgumentException("Plan must use the version-1 Codex plan header and end with END plus a newline.");

        return CreateDraft(planId, ".astro-codex-plan", contents, MaxPlanBytes);
    }

    public string CreateCSharpChangeProposal(string proposalId, string scriptPath, string replacementSource)
    {
        if (!Regex.IsMatch(proposalId, "\\A[a-zA-Z0-9_-]{1,64}\\z", RegexOptions.CultureInvariant))
            throw new ArgumentException("Proposal ID must contain 1-64 ASCII letters, digits, '-' or '_'.");
        var target = NormalizeRelativePath("Scripts/" + scriptPath);
        if (!target.StartsWith("Scripts/", PathComparison)
            || !string.Equals(Path.GetExtension(target), ".cs", StringComparison.OrdinalIgnoreCase))
            throw new UnauthorizedAccessException("Code proposals may target only a relative .cs file under Scripts.");
        ValidateNotDenied(target);
        if (!IsGranted(target))
            throw new UnauthorizedAccessException("The target script must be included in the startup-granted read roots.");

        var sourceBytes = StrictUtf8.GetBytes(replacementSource);
        if (sourceBytes.Length > MaxCodeSourceBytes || replacementSource.Contains('\0'))
            throw new ArgumentException("Replacement source exceeds 240 KiB or contains a NUL character.");

        var original = ReadFiles(new[] { target }).Single().Contents;
        var sourceHash = Convert.ToHexString(SHA256.HashData(StrictUtf8.GetBytes(original))).ToLowerInvariant();
        var fileName = target["Scripts/".Length..];
        var proposal = "ASTRO_CSHARP_CHANGE 1\nID \"" + proposalId + "\"\nFILE \""
            + Quote(fileName) + "\"\nEXPECTED_SHA256 " + sourceHash + "\nSOURCE_BYTES "
            + sourceBytes.Length.ToString(System.Globalization.CultureInfo.InvariantCulture) + "\n"
            + replacementSource + "\nEND\n";
        return CreateDraft(proposalId, ".astro-csharp-change", proposal, MaxCodeChangeBytes);
    }

    public string CreateNativeOptimizationProposal(string proposalId, string sourcePath, string summary,
        string replacementSource, string? expectedBaseSha256, string? patchOldText = null, string? patchNewText = null)
    {
        if (!Regex.IsMatch(proposalId, "\\A[a-zA-Z0-9_-]{1,64}\\z", RegexOptions.CultureInvariant))
            throw new ArgumentException("Proposal ID must contain 1-64 ASCII letters, digits, '-' or '_'.");
        var target = NormalizeRelativePath(sourcePath);
        var editorPatch = string.Equals(target, "editor/main.cpp", StringComparison.Ordinal);
        if (target.Any(char.IsControl)
            || (!editorPatch && (!(target.StartsWith("engine/runtime/", StringComparison.Ordinal)
                || target.StartsWith("engine/scene/", StringComparison.Ordinal))
                || !(string.Equals(Path.GetExtension(target), ".cpp", StringComparison.Ordinal)
                    || string.Equals(Path.GetExtension(target), ".hpp", StringComparison.Ordinal))))
            || (editorPatch && (patchOldText is null || patchNewText is null || replacementSource.Length != 0))
            || (!editorPatch && (patchOldText is not null || patchNewText is not null)))
            throw new UnauthorizedAccessException("Version 1 targets .cpp/.hpp under engine/runtime or engine/scene; version 2 permits one exact patch only to editor/main.cpp.");
        ValidateNotDenied(target);
        if (!IsGranted(target))
            throw new UnauthorizedAccessException("The native source must be inside a startup-granted read root.");

        var summaryBytes = StrictUtf8.GetByteCount(summary);
        if (summaryBytes is < 1 or > MaxNativeSummaryBytes || summary.Contains('\0')
            || summary.Contains('\r') || summary.Contains('\n'))
            throw new ArgumentException("Summary must be single-line UTF-8 text between 1 and 512 bytes.");
        var patchOldBytes = patchOldText is null ? Array.Empty<byte>() : StrictUtf8.GetBytes(patchOldText);
        var patchNewBytes = patchNewText is null ? Array.Empty<byte>() : StrictUtf8.GetBytes(patchNewText);
        var replacementBytes = editorPatch ? Array.Empty<byte>() : StrictUtf8.GetBytes(replacementSource);
        if (editorPatch)
        {
            if (patchOldBytes.Length is < 1 or > MaxNativePatchBytes || patchNewBytes.Length is < 1 or > MaxNativePatchBytes
                || patchOldText!.Contains('\0') || patchNewText!.Contains('\0')
                || string.Equals(patchOldText, patchNewText, StringComparison.Ordinal))
                throw new ArgumentException("Patch fragments must be distinct valid UTF-8 text and each be at most 128 KiB.");
        }
        else if (replacementBytes.Length > MaxNativeSourceBytes || replacementSource.Contains('\0'))
            throw new ArgumentException("Replacement source exceeds 220 KiB or contains a NUL character.");

        var original = ReadFiles(new[] { target }, editorPatch ? MaxNativeBaseBytes : MaxFileBytes,
            editorPatch ? MaxNativeBaseBytes : MaxTotalBytes).Single().Contents;
        if (editorPatch)
        {
            var first = original.IndexOf(patchOldText!, StringComparison.Ordinal);
            if (first < 0 || original.IndexOf(patchOldText!, first + patchOldText!.Length, StringComparison.Ordinal) >= 0)
                throw new InvalidDataException("Version-2 patch anchor must occur exactly once in the current base source.");
        }
        else if (string.Equals(original, replacementSource, StringComparison.Ordinal))
            throw new ArgumentException("A native optimization proposal must change its base source.");
        var sourceHash = Convert.ToHexString(SHA256.HashData(StrictUtf8.GetBytes(original))).ToLowerInvariant();
        if (expectedBaseSha256 is not null
            && (!Regex.IsMatch(expectedBaseSha256, "\\A[0-9a-f]{64}\\z", RegexOptions.CultureInvariant)
                || !string.Equals(expectedBaseSha256, sourceHash, StringComparison.Ordinal)))
            throw new InvalidDataException("The native base source hash is invalid or stale; read the source again before preparing a proposal.");

        var proposal = editorPatch
            ? "ASTRO_NATIVE_OPTIMIZATION_CHANGE 2\nID \"" + proposalId + "\"\nSUMMARY \""
                + Quote(summary) + "\"\nFILE \"editor/main.cpp\"\nEXPECTED_SHA256 " + sourceHash
                + "\nEDIT_OLD_BYTES " + patchOldBytes.Length.ToString(System.Globalization.CultureInfo.InvariantCulture)
                + "\n" + patchOldText + "\nEDIT_NEW_BYTES "
                + patchNewBytes.Length.ToString(System.Globalization.CultureInfo.InvariantCulture) + "\n"
                + patchNewText + "\nEND\n"
            : "ASTRO_NATIVE_OPTIMIZATION_CHANGE 1\nID \"" + proposalId + "\"\nSUMMARY \""
                + Quote(summary) + "\"\nFILE \"" + Quote(target) + "\"\nEXPECTED_SHA256 " + sourceHash
                + "\nSOURCE_BYTES " + replacementBytes.Length.ToString(System.Globalization.CultureInfo.InvariantCulture)
                + "\n" + replacementSource + "\nEND\n";
        return CreateDraft(proposalId, ".astro-native-optimization-change", proposal, MaxNativeProposalBytes);
    }

    private string CreateDraft(string draftId, string extension, string contents, int byteLimit)
    {
        if (!Regex.IsMatch(draftId, "\\A[a-zA-Z0-9_-]{1,64}\\z", RegexOptions.CultureInvariant))
            throw new ArgumentException("Draft ID must contain 1-64 ASCII letters, digits, '-' or '_'.");
        var bytes = StrictUtf8.GetBytes(contents);
        if (bytes.Length is < 1 || bytes.Length > byteLimit)
            throw new ArgumentException($"Draft content must be between 1 byte and {byteLimit} bytes.");

        const string relativeDirectory = "AI/Plans";
        var aiDirectory = ResolveWithoutLinks(root, "AI");
        if (!Directory.Exists(aiDirectory)) Directory.CreateDirectory(aiDirectory);
        var directory = ResolveWithoutLinks(root, relativeDirectory);
        if (!Directory.Exists(directory)) Directory.CreateDirectory(directory);
        directory = ResolveWithoutLinks(root, relativeDirectory);
        var relativeFile = $"{relativeDirectory}/{draftId}{extension}";
        var destination = ResolveWithoutLinks(root, relativeFile);
        var temporary = destination + ".tmp-" + Guid.NewGuid().ToString("N");
        try
        {
            using (var stream = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None,
                4096, FileOptions.WriteThrough))
            {
                stream.Write(bytes);
                stream.Flush(flushToDisk: true);
            }
            File.Move(temporary, destination, overwrite: false);
        }
        finally
        {
            if (File.Exists(temporary)) File.Delete(temporary);
        }
        return relativeFile;
    }

    private static string Quote(string value) => value.Replace("\\", "\\\\", StringComparison.Ordinal)
        .Replace("\"", "\\\"", StringComparison.Ordinal);

    private void Enumerate(string directory, string relative, int depth, SortedSet<string> found, ref int remainingEntries)
    {
        if (depth > MaxDepth || found.Count >= MaxListedFiles || remainingEntries <= 0 || HasReparsePoint(directory)) return;
        var entries = Directory.EnumerateFileSystemEntries(directory)
            .Take(remainingEntries).Order(PathComparer).ToArray();
        foreach (var path in entries)
        {
            if (--remainingEntries < 0) return;
            var name = Path.GetFileName(path);
            if (IsDeniedComponent(name) || HasReparsePoint(path)) continue;
            var childRelative = relative + "/" + name;
            if (Directory.Exists(path)) Enumerate(path, childRelative, depth + 1, found, ref remainingEntries);
            else if (File.Exists(path) && IsTextPath(childRelative)) found.Add(childRelative);
            if (found.Count >= MaxListedFiles) return;
        }
    }

    private bool IsGranted(string path) => allowedRoots.Any(allowed =>
        path.Equals(allowed, PathComparison)
        || path.StartsWith(allowed.TrimEnd('/') + "/", PathComparison));

    private static string ResolveWithoutLinks(string rootPath, string relative)
    {
        var full = Path.GetFullPath(Path.Combine(rootPath, relative.Replace('/', Path.DirectorySeparatorChar)));
        var rootPrefix = Path.EndsInDirectorySeparator(rootPath) ? rootPath : rootPath + Path.DirectorySeparatorChar;
        if (!full.Equals(rootPath, PathComparison)
            && !full.StartsWith(rootPrefix, PathComparison))
            throw new UnauthorizedAccessException("Resolved path escapes the configured project root.");
        var current = rootPath;
        var relativeTail = Path.GetRelativePath(rootPath, full);
        foreach (var component in relativeTail.Split(
            new[] { Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar }, StringSplitOptions.RemoveEmptyEntries))
        {
            if (component is "." or ".." || component.Length == 0) throw new UnauthorizedAccessException("Invalid project path.");
            current = Path.Combine(current, component);
            if ((File.Exists(current) || Directory.Exists(current)) && HasReparsePoint(current))
                throw new UnauthorizedAccessException("Symbolic links and junctions are not readable through the Codex bridge.");
        }
        return full;
    }

    private static bool HasReparsePoint(string path)
    {
        try { return (File.GetAttributes(path) & FileAttributes.ReparsePoint) != 0; }
        catch (FileNotFoundException) { return false; }
        catch (DirectoryNotFoundException) { return false; }
    }

    private static bool HasReparsePointInAncestors(string path)
    {
        var current = Path.GetPathRoot(path) ?? throw new ArgumentException("Project root must be absolute.");
        if (HasReparsePoint(current)) return true;
        foreach (var component in Path.GetRelativePath(current, path).Split(
            new[] { Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar }, StringSplitOptions.RemoveEmptyEntries))
        {
            current = Path.Combine(current, component);
            if (HasReparsePoint(current)) return true;
        }
        return false;
    }

    private static string NormalizeRelativePath(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || Path.IsPathRooted(path) || path.Contains(':'))
            throw new UnauthorizedAccessException("Absolute, empty and drive-qualified paths are not allowed.");
        var normalized = path.Replace('\\', '/');
        var components = normalized.Split('/');
        if (components.Any(component => component.Length == 0 || component is "." or ".."
            || component.EndsWith(' ') || component.EndsWith('.')))
            throw new UnauthorizedAccessException("Path contains an invalid component.");
        return string.Join('/', components);
    }

    private static bool IsTextPath(string path) => TextExtensions.Contains(Path.GetExtension(path));

    private static void ValidateNotDenied(string path)
    {
        foreach (var component in path.Split('/'))
        {
            if (IsDeniedComponent(component)) throw new UnauthorizedAccessException("Path is excluded by the project-read policy.");
            if (component.StartsWith(".env.", StringComparison.OrdinalIgnoreCase)
                || DeniedFiles.Contains(component) || DeniedExtensions.Contains(Path.GetExtension(component)))
                throw new UnauthorizedAccessException("Path is excluded by the project-read policy.");
        }
    }

    private static bool IsDeniedComponent(string component) => DeniedComponents.Contains(component)
        || component.StartsWith(".env.", StringComparison.OrdinalIgnoreCase)
        || DeniedFiles.Contains(component) || DeniedExtensions.Contains(Path.GetExtension(component));

    private static bool AppearsSensitive(string contents)
    {
        var lower = contents.ToLowerInvariant();
        if (lower.Contains("-----begin ", StringComparison.Ordinal) && lower.Contains("private key-----", StringComparison.Ordinal))
            return true;
        foreach (var key in CredentialKeys)
        {
            var pattern = $$"""(?<![a-z0-9_]){{Regex.Escape(key)}}(?![a-z0-9_])\s*[:=]\s*['"]?(?<value>[^,;\r\n#'"]+)""";
            foreach (Match match in Regex.Matches(lower, pattern, RegexOptions.CultureInvariant))
            {
                var value = match.Groups["value"].Value.Trim();
                if (value.Length >= 8 && !PlaceholderWords.Any(value.Contains)) return true;
            }
        }
        return Regex.IsMatch(lower, @"\bghp_[a-z0-9_]{20,}|\bgithub_pat_[a-z0-9_]{20,}|\bakia[a-z0-9]{16}\b",
            RegexOptions.CultureInvariant);
    }
}
