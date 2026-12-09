using System.Net.Sockets;
using System.Collections.Immutable;
using System.Reflection;
using System.Reflection.Metadata;
using System.Reflection.Metadata.Ecma335;
using System.Reflection.PortableExecutable;
using System.Runtime.InteropServices;
using System.Runtime.Versioning;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace AstroEngine.Tools.MetadataValidator;

internal static class Program
{
    private const int ProtocolVersion = 1;
    private const long MaxAssemblyBytes = 64L * 1024 * 1024;
    internal const int MaxTypesPerWorker = 64;

    private static int Main(string[] args)
    {
        try
        {
            if (args.Length > 0 && args[0] == "--worker")
                return RunWorker(args);
            if (args.Length > 0 && args[0] == "inspect-many")
                return RunInspectMany(args);
            if (args.Length > 0 && args[0] == "inspect")
                return RunInspect(args);
            if (args.Length > 0 && args[0] == "--probe")
                return RunProbe(args);
            if (args.Length > 0 && args[0] == "--timeout-probe")
                return RunTimeoutProbe(args);
            if (args.Length > 0 && args[0] == "--graphics-timeout-probe")
                return RunGraphicsTimeoutProbe(args);
            if (args.Length > 0 && args[0] == "--native-process-probe")
                return RunNativeProcessProbe(args);
            if (args.Length > 0 && args[0] == "--test-job-limit-policy")
                return RunJobLimitPolicySelfTest(args);
            if (args.Length > 0 && args[0] == "--native-editor-benchmark")
                return RunNativeEditorBenchmark(args);
            if (args.Length > 0 && args[0] == "game-test")
                return RunSandboxGameTest(args);
            PrintUsage();
            return 2;
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"metadata-validator: {ex.GetType().Name}: {ex.Message}");
            return 1;
        }
    }

    private static int RunInspect(string[] args)
    {
        if (!OperatingSystem.IsWindows())
            return 1;
        if (args.Length != 7 || args[1] != "--dotnet-root" || args[3] != "--assembly" || args[5] != "--type")
        {
            PrintUsage();
            return 2;
        }

        var result = AppContainerWorker.Inspect(args[2], args[4], args[6], TimeSpan.FromSeconds(15));
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunInspectMany(string[] args)
    {
        if (!OperatingSystem.IsWindows())
            return 1;
        if (args.Length < 7 || args[1] != "--dotnet-root" || args[3] != "--assembly")
        {
            PrintUsage();
            return 2;
        }
        var types = new List<string>();
        var totalTypeNameBytes = 0;
        for (var index = 5; index < args.Length; index += 2)
        {
            if (index + 1 >= args.Length || args[index] != "--type" || string.IsNullOrWhiteSpace(args[index + 1])
                || args[index + 1].Length > 512 || args[index + 1].Any(char.IsControl))
            {
                PrintUsage();
                return 2;
            }
            totalTypeNameBytes += Encoding.UTF8.GetByteCount(args[index + 1]);
            if (types.Count >= MaxTypesPerWorker || totalTypeNameBytes > 8192)
            {
                PrintUsage();
                return 2;
            }
            types.Add(args[index + 1]);
        }
        if (types.Count == 0 || types.Distinct(StringComparer.Ordinal).Count() != types.Count)
        {
            PrintUsage();
            return 2;
        }

        var result = AppContainerWorker.InspectMany(args[2], args[4], types, TimeSpan.FromSeconds(15));
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunProbe(string[] args)
    {
        if (!OperatingSystem.IsWindows())
            return 1;
        if (args.Length is not (7 or 9) || args[1] != "--dotnet-root" || args[3] != "--outside-file" || args[5] != "--port"
            || !int.TryParse(args[6], out var port) || port is < 1 or > 65535)
        {
            PrintUsage();
            return 2;
        }

        string? graphicsLibrary = null;
        if (args.Length == 9)
        {
            if (args[7] != "--graphics-library" || string.IsNullOrWhiteSpace(args[8]))
            {
                PrintUsage();
                return 2;
            }
            graphicsLibrary = args[8];
        }

        var result = AppContainerWorker.Probe(args[2], args[4], port, graphicsLibrary, TimeSpan.FromSeconds(20));
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunTimeoutProbe(string[] args)
    {
        if (!OperatingSystem.IsWindows())
            return 1;
        if (args.Length != 3 || args[1] != "--dotnet-root")
        {
            PrintUsage();
            return 2;
        }
        var result = AppContainerWorker.TimeoutProbe(args[2]);
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "terminated" ? 0 : 1;
    }

    private static int RunGraphicsTimeoutProbe(string[] args)
    {
        if (!OperatingSystem.IsWindows() || args.Length != 5 || args[1] != "--dotnet-root"
            || args[3] != "--graphics-library" || string.IsNullOrWhiteSpace(args[4]))
        {
            PrintUsage();
            return 2;
        }
        var result = AppContainerWorker.GraphicsTimeoutProbe(args[2], args[4]);
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "terminated" && result.TemporaryArtifactsRemoved == true ? 0 : 1;
    }

    private static int RunNativeProcessProbe(string[] args)
    {
        if (!OperatingSystem.IsWindows() || args.Length != 9 || args[1] != "--dotnet-root"
            || args[3] != "--native-executable" || string.IsNullOrWhiteSpace(args[4])
            || args[5] != "--outside-file" || string.IsNullOrWhiteSpace(args[6])
            || args[7] != "--port" || !int.TryParse(args[8], out var port) || port is < 1 or > 65535)
        {
            PrintUsage();
            return 2;
        }
        var result = AppContainerWorker.NativeProcessProbe(args[2], args[4], args[6], port);
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunJobLimitPolicySelfTest(string[] args)
    {
        if (args.Length != 1)
        {
            PrintUsage();
            return 2;
        }
        if (!OperatingSystem.IsWindows())
            return 1;

        var accepted = AppContainerWorker.JobLimitPolicySelfTest(out var rejectedInvalidPolicies,
            out var invalidPoliciesBlocked, out var validCallbacksInOrder, out var cleanupScenariosPassed);
        Console.WriteLine(JsonSerializer.Serialize(new
        {
            status = accepted ? "ok" : "error",
            validPolicyAccepted = accepted,
            rejectedInvalidPolicies,
            expectedInvalidPolicies = 10,
            invalidPoliciesBlocked,
            expectedInvalidPoliciesBlocked = 10,
            validCallbacksInOrder,
            cleanupScenariosPassed,
            expectedCleanupScenarios = 18
        }, JsonOptions));
        return accepted ? 0 : 1;
    }

    private static int RunNativeEditorBenchmark(string[] args)
    {
        var exportCaptures = args.Length == 9 && args[7] == "--capture-export-dir"
            ? args[8] : null;
        if (!OperatingSystem.IsWindows() || args.Length is not (7 or 9) || args[1] != "--dotnet-root"
            || args[3] != "--native-executable" || string.IsNullOrWhiteSpace(args[4])
            || args[5] != "--fixture" || string.IsNullOrWhiteSpace(args[6])
            || (args.Length == 9 && (args[7] != "--capture-export-dir" || string.IsNullOrWhiteSpace(exportCaptures))))
        {
            PrintUsage();
            return 2;
        }
        var result = AppContainerWorker.NativeEditorBenchmark(args[2], args[4], args[6], exportCaptures);
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunSandboxGameTest(string[] args)
    {
        if (!OperatingSystem.IsWindows() || args.Length < 10
            || !ulong.TryParse(args[7], out var entityId) || entityId == 0
            || !uint.TryParse(args[8], out var steps) || steps is 0 or > 10000
            || !int.TryParse(args[9], out var dependencyCount) || dependencyCount is < 0 or > 16
            || args.Length != 10 + dependencyCount * 2)
        {
            PrintUsage();
            return 2;
        }
        var dependencies = new List<ManagedDependencyInput>(dependencyCount);
        for (var index = 0; index < dependencyCount; index++)
            dependencies.Add(new ManagedDependencyInput(args[10 + index * 2], args[11 + index * 2]));
        var result = AppContainerWorker.RunGameTest(args[1], args[2], args[3], args[4], args[5],
            args[6], entityId, steps, dependencies, TimeSpan.FromSeconds(30));
        Console.WriteLine(JsonSerializer.Serialize(result, JsonOptions));
        return result.Status == "ok" ? 0 : 1;
    }

    private static int RunWorker(string[] args)
    {
        if (args.Length != 3)
            return 2;
        var inputRoot = Path.GetFullPath(args[1]);
        var outputRoot = Path.GetFullPath(args[2]);
        var requestPath = Path.Combine(inputRoot, "request.json");
        var responsePath = Path.Combine(outputRoot, "response.json");
        try
        {
            var requestBytes = File.ReadAllBytes(requestPath);
            if (requestBytes.Length is 0 or > 16 * 1024)
                throw new InvalidDataException("Request is empty or exceeds 16 KiB.");
            var request = JsonSerializer.Deserialize<WorkerRequest>(requestBytes, JsonOptions)
                ?? throw new InvalidDataException("Request JSON is empty.");
            if (request.SchemaVersion != ProtocolVersion)
                throw new InvalidDataException("Unsupported protocol version.");

            WorkerResponse response;
            switch (request.Operation)
            {
                case "inspect":
                    if (!IsLeafName(request.AssemblyFile) || string.IsNullOrWhiteSpace(request.TypeName)
                        || request.TypeName.Length > 512 || request.TypeName.Any(char.IsControl))
                        throw new InvalidDataException("Assembly filename or managed type name is invalid.");
                    response = Inspect(Path.Combine(inputRoot, request.AssemblyFile), request.TypeName);
                    break;
                case "inspect-many":
                    if (!IsLeafName(request.AssemblyFile) || request.TypeNames is not { Length: > 0 and <= MaxTypesPerWorker }
                        || request.TypeNames.Any(name => string.IsNullOrWhiteSpace(name) || name.Length > 512 || name.Any(char.IsControl))
                        || request.TypeNames.Distinct(StringComparer.Ordinal).Count() != request.TypeNames.Length
                        || request.TypeNames.Sum(name => Encoding.UTF8.GetByteCount(name)) > 8192)
                        throw new InvalidDataException("Assembly filename or managed type list is invalid.");
                    response = InspectMany(Path.Combine(inputRoot, request.AssemblyFile), request.TypeNames);
                    break;
                case "probe":
                    if (string.IsNullOrWhiteSpace(request.ProbePath) || request.ProbePath.Length > 32768
                        || request.Port is < 1 or > 65535
                        || request.GraphicsProbeMode is < 0 or > 2
                        || (request.GraphicsProbeLibrary.Length != 0 && !IsLeafName(request.GraphicsProbeLibrary)))
                        throw new InvalidDataException("Probe parameters are invalid.");
                    response = Probe(request.ProbePath, request.Port,
                        request.GraphicsProbeLibrary.Length == 0 ? null : Path.Combine(inputRoot, request.GraphicsProbeLibrary),
                        (uint)request.GraphicsProbeMode);
                    break;
                case "sleep":
                    Thread.Sleep(Math.Clamp(request.DelayMilliseconds, 1, 60_000));
                    response = WorkerResponse.Ok("sleep complete");
                    break;
                case "game-test":
                    if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException("AppContainer gameplay workers require Windows.");
                    response = RunGameTestInWorker(inputRoot, outputRoot, request);
                    break;
                case "native-process-probe":
                    if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException("AppContainer native process probe requires Windows.");
                    response = RunNativeProcessProbeInWorker(inputRoot, request);
                    break;
                case "native-editor-benchmark":
                    if (!OperatingSystem.IsWindows()) throw new PlatformNotSupportedException("AppContainer Editor benchmark requires Windows.");
                    response = RunNativeEditorBenchmarkInWorker(inputRoot, outputRoot, request);
                    break;
                default:
                    throw new InvalidDataException("Unsupported operation.");
            }

            var output = JsonSerializer.SerializeToUtf8Bytes(response, JsonOptions);
            if (output.Length > 32 * 1024)
                throw new InvalidDataException("Response exceeds 32 KiB.");
            File.WriteAllBytes(responsePath, output);
            return response.Status == "ok" ? 0 : 1;
        }
        catch (Exception ex)
        {
            try
            {
                var output = JsonSerializer.SerializeToUtf8Bytes(WorkerResponse.Error(ex.GetType().Name + ": " + ex.Message), JsonOptions);
                if (output.Length <= 32 * 1024)
                    File.WriteAllBytes(responsePath, output);
            }
            catch { }
            return 1;
        }
    }

    private static WorkerResponse Inspect(string assemblyPath, string managedTypeName)
    {
        var info = new FileInfo(assemblyPath);
        if (!info.Exists || info.Length is <= 0 or > MaxAssemblyBytes)
            return WorkerResponse.Error("Assembly is missing, empty, or exceeds 64 MiB.");

        using var stream = new FileStream(assemblyPath, FileMode.Open, FileAccess.Read, FileShare.Read);
        using var pe = new PEReader(stream, PEStreamOptions.LeaveOpen);
        if (!pe.HasMetadata)
            return WorkerResponse.Error("Input is not a managed assembly.");

        var reader = pe.GetMetadataReader(MetadataReaderOptions.None);
        if (reader.TypeDefinitions.Count > 250_000)
            return WorkerResponse.Error("Assembly contains too many type definitions.");

        TypeDefinitionHandle matched = default;
        foreach (var handle in reader.TypeDefinitions)
        {
            if (StringComparer.Ordinal.Equals(GetTypeName(reader, handle), managedTypeName))
            {
                if (!matched.IsNil)
                    return WorkerResponse.Error("Managed type name is ambiguous.");
                matched = handle;
            }
        }
        if (matched.IsNil)
            return WorkerResponse.MissingType(managedTypeName);

        var type = reader.GetTypeDefinition(matched);
        var found = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (var methodHandle in type.GetMethods())
        {
            var method = reader.GetMethodDefinition(methodHandle);
            var name = reader.GetString(method.Name);
            if (!RequiredMethods.Contains(name, StringComparer.Ordinal))
                continue;
            found[name] = found.TryGetValue(name, out var count) ? count + 1 : 1;
        }

        var diagnostics = new List<string>();
        foreach (var name in RequiredMethods)
        {
            if (!found.TryGetValue(name, out var count))
                diagnostics.Add($"Missing method {name}.");
            else if (count != 1)
                diagnostics.Add($"Method {name} is ambiguous.");
            else
            {
                var handle = type.GetMethods().Single(h => StringComparer.Ordinal.Equals(reader.GetString(reader.GetMethodDefinition(h).Name), name));
                var method = reader.GetMethodDefinition(handle);
                var signature = method.DecodeSignature(SignatureTypeProvider.Instance, genericContext: null);
                var attributes = method.Attributes;
                if ((attributes & MethodAttributes.Public) == 0 || (attributes & MethodAttributes.Static) == 0)
                    diagnostics.Add($"Method {name} must be public static.");
                if (signature.Header.IsInstance || signature.GenericParameterCount != 0
                    || signature.ReturnType != "System.Int32"
                    || !signature.ParameterTypes.SequenceEqual(new[] { "System.IntPtr", "System.Int32" }, StringComparer.Ordinal))
                    diagnostics.Add($"Method {name} must have signature static int (IntPtr, int).");
                if (!HasUnmanagedCallersOnlyAttribute(reader, method))
                    diagnostics.Add($"Method {name} must have UnmanagedCallersOnlyAttribute.");
            }
        }

        return diagnostics.Count == 0
            ? WorkerResponse.Valid(managedTypeName, RequiredMethods)
            : WorkerResponse.Invalid(managedTypeName, diagnostics);
    }

    private static WorkerResponse InspectMany(string assemblyPath, IReadOnlyList<string> managedTypeNames)
    {
        var bindings = new List<BindingInspection>(managedTypeNames.Count);
        foreach (var typeName in managedTypeNames)
        {
            var inspection = Inspect(assemblyPath, typeName);
            bindings.Add(new BindingInspection(inspection.ManagedType, inspection.Status,
                inspection.Methods, inspection.Diagnostics));
        }
        return bindings.All(binding => binding.Status == "ok")
            ? WorkerResponse.Batch("ok", bindings)
            : WorkerResponse.Batch("invalid", bindings);
    }

    private static WorkerResponse Probe(string outsidePath, int port, string? graphicsProbeLibrary, uint graphicsProbeMode)
    {
        if (!OperatingSystem.IsWindows())
            return WorkerResponse.Error("AppContainer device probe requires Windows.");

        var fileDenied = false;
        try { using var _ = File.OpenRead(outsidePath); }
        catch (UnauthorizedAccessException) { fileDenied = true; }
        catch (IOException) { fileDenied = true; }

        var networkDenied = false;
        try
        {
            using var client = new TcpClient();
            var connect = client.ConnectAsync("127.0.0.1", port);
            networkDenied = !connect.Wait(TimeSpan.FromSeconds(2)) || !connect.IsCompletedSuccessfully;
            if (connect.IsCompletedSuccessfully)
                client.Close();
        }
        catch (Exception ex) when (ex is SocketException or UnauthorizedAccessException or IOException or AggregateException)
        {
            networkDenied = true;
        }
        var temporaryDirectory = Environment.GetEnvironmentVariable("ASTRO_WORKER_PROFILE_ROOT");
        var mismatchedEnvironment = new List<string>();
        foreach (var name in new[] { "USERPROFILE", "APPDATA", "ProgramData" })
            if (!StringComparer.OrdinalIgnoreCase.Equals(Environment.GetEnvironmentVariable(name), temporaryDirectory))
                mismatchedEnvironment.Add(name);
        try
        {
            var home = Environment.GetEnvironmentVariable("HOMEDRIVE") + Environment.GetEnvironmentVariable("HOMEPATH");
            if (!StringComparer.OrdinalIgnoreCase.Equals(Path.GetFullPath(home), temporaryDirectory))
                mismatchedEnvironment.Add("HOME");
        }
        catch { mismatchedEnvironment.Add("HOME"); }
        if (!StringComparer.Ordinal.Equals(Environment.GetEnvironmentVariable("USERNAME"), "AstroEngineWorker"))
            mismatchedEnvironment.Add("USERNAME");
        var temporaryProfileEnvironment = mismatchedEnvironment.Count == 0;
        var (d3d11Created, d3d11HResult, d3d11FeatureLevel) = ProbeD3D11Device();
        var nativeGraphics = graphicsProbeLibrary is null
            ? new NativeGraphicsProbeResult(null, null, null, null, null, null)
            : RunNativeGraphicsProbe(graphicsProbeLibrary, graphicsProbeMode);
        var graphicsPassed = graphicsProbeLibrary is null
            || (nativeGraphics.Status == "ok" && nativeGraphics.FailureDiagnosticVerified == true);
        return fileDenied && networkDenied && temporaryProfileEnvironment && graphicsPassed
            ? WorkerResponse.Ok("AppContainer denied outside file and loopback access; profile variables point to temporary worker storage.") with
                { OutsideFileDenied = fileDenied, NetworkDenied = networkDenied, TemporaryProfileEnvironment = temporaryProfileEnvironment,
                    GraphicsProbe = new(true, d3d11Created, d3d11HResult, d3d11FeatureLevel,
                        nativeGraphics.Status, nativeGraphics.Stage, nativeGraphics.Renderer, nativeGraphics.ReadbackVerified,
                        nativeGraphics.BgfxReadbackVerified, nativeGraphics.FailureDiagnosticVerified) }
            : WorkerResponse.Error("AppContainer probe did not deny all access or profile variables were not redirected.") with
                { OutsideFileDenied = fileDenied, NetworkDenied = networkDenied, TemporaryProfileEnvironment = temporaryProfileEnvironment,
                    GraphicsProbe = new(true, d3d11Created, d3d11HResult, d3d11FeatureLevel,
                        nativeGraphics.Status, nativeGraphics.Stage, nativeGraphics.Renderer, nativeGraphics.ReadbackVerified,
                        nativeGraphics.BgfxReadbackVerified, nativeGraphics.FailureDiagnosticVerified),
                    Diagnostics = ["Profile environment mismatch: " + string.Join(", ", mismatchedEnvironment),
                        "Native graphics probe: " + (nativeGraphics.Stage ?? "not requested") + " / " + (nativeGraphics.Status ?? "not requested")] };
    }

    [SupportedOSPlatform("windows")]
    private static NativeGraphicsProbeResult RunNativeGraphicsProbe(string libraryPath, uint mode)
    {
        IntPtr buffer = IntPtr.Zero;
        IntPtr library = IntPtr.Zero;
        try
        {
            if (!File.Exists(libraryPath) || new FileInfo(libraryPath).Length is <= 0 or > 64L * 1024 * 1024)
                return new("error", "probe-library-missing-or-out-of-bounds", null, false, false, false);
            library = NativeLibrary.Load(libraryPath);
            var entry = NativeLibrary.GetExport(library, "AstroEngineRunAppContainerGraphicsProbe");
            var run = Marshal.GetDelegateForFunctionPointer<NativeGraphicsProbeDelegate>(entry);
            buffer = Marshal.AllocHGlobal(16 * 1024);
            Marshal.WriteByte(buffer, 0);
            var code = run(mode, buffer, 16 * 1024);
            var json = Marshal.PtrToStringUTF8(buffer);
            if (code != 0 || string.IsNullOrWhiteSpace(json) || json.Length > 4096)
                return new("error", "probe-result-invalid", null, false, false, false);
            using var document = JsonDocument.Parse(json);
            var root = document.RootElement;
            var normal = new NativeGraphicsProbeResult(root.GetProperty("status").GetString(), root.GetProperty("stage").GetString(),
                root.GetProperty("renderer").GetString(), root.GetProperty("readbackVerified").GetBoolean(),
                root.GetProperty("bgfxReadbackVerified").GetBoolean(), false);

            if (mode == 2)
                return normal;

            Marshal.WriteByte(buffer, 0);
            var negativeCode = run(1, buffer, 16 * 1024);
            var negativeJson = Marshal.PtrToStringUTF8(buffer);
            if (negativeCode != 0 || string.IsNullOrWhiteSpace(negativeJson) || negativeJson.Length > 4096)
                return normal with { FailureDiagnosticVerified = false };
            using var negativeDocument = JsonDocument.Parse(negativeJson);
            var negativeRoot = negativeDocument.RootElement;
            var failureDiagnosticVerified = negativeRoot.GetProperty("status").GetString() == "error"
                && negativeRoot.GetProperty("stage").GetString() == "bgfx-readback-pixel-mismatch"
                && negativeRoot.GetProperty("readbackVerified").GetBoolean()
                && !negativeRoot.GetProperty("bgfxReadbackVerified").GetBoolean();
            return normal with { FailureDiagnosticVerified = failureDiagnosticVerified };
        }
        catch (Exception ex) when (ex is DllNotFoundException or EntryPointNotFoundException or BadImageFormatException
            or JsonException or IOException or UnauthorizedAccessException)
        {
            return new("error", ex.GetType().Name, null, false, false, false);
        }
        finally
        {
            if (buffer != IntPtr.Zero) Marshal.FreeHGlobal(buffer);
            if (library != IntPtr.Zero) NativeLibrary.Free(library);
        }
    }

    [SupportedOSPlatform("windows")]
    private static (bool Created, string HResult, string? FeatureLevel) ProbeD3D11Device()
    {
        IntPtr device = IntPtr.Zero;
        IntPtr context = IntPtr.Zero;
        try
        {
            // Hardware adapter only. A WARP fallback would conceal AppContainer GPU/device restrictions.
            var hr = NativeMethods.D3D11CreateDevice(IntPtr.Zero, 1, IntPtr.Zero, 0,
                IntPtr.Zero, 0, 7, out device, out var featureLevel, out context);
            return (hr >= 0, "0x" + hr.ToString("X8", System.Globalization.CultureInfo.InvariantCulture),
                hr >= 0 ? "0x" + featureLevel.ToString("X4", System.Globalization.CultureInfo.InvariantCulture) : null);
        }
        catch (Exception ex) when (ex is DllNotFoundException or EntryPointNotFoundException or BadImageFormatException)
        {
            return (false, "unavailable:" + ex.GetType().Name, null);
        }
        finally
        {
            if (context != IntPtr.Zero) Marshal.Release(context);
            if (device != IntPtr.Zero) Marshal.Release(device);
        }
    }

    private static bool IsLeafName(string value) => !string.IsNullOrWhiteSpace(value)
        && value.Length <= 128
        && !value.Contains('/') && !value.Contains('\\')
        && value != "." && value != "..";

    [SupportedOSPlatform("windows")]
    private static WorkerResponse RunGameTestInWorker(string inputRoot, string outputRoot, WorkerRequest request)
    {
        if (!IsLeafName(request.WorkerFile) || !IsLeafName(request.AssemblyFile)
            || !IsLeafName(request.RuntimeConfigFile) || !IsLeafName(request.SceneFile)
            || string.IsNullOrWhiteSpace(request.TypeName) || request.TypeName.Length > 512
            || request.TypeName.Any(char.IsControl) || request.EntityId == 0
            || request.StepCount is 0 or > 10000 || request.DeltaSeconds != 0.1)
            throw new InvalidDataException("Sandboxed gameplay test request is invalid or exceeds its limits.");

        var workerPath = Path.Combine(inputRoot, request.WorkerFile);
        var assemblyPath = Path.Combine(inputRoot, request.AssemblyFile);
        var runtimeConfigPath = Path.Combine(inputRoot, request.RuntimeConfigFile);
        var scenePath = Path.Combine(inputRoot, request.SceneFile);
        foreach (var path in new[] { workerPath, assemblyPath, runtimeConfigPath, scenePath })
            if (!File.Exists(path)) throw new FileNotFoundException("A staged gameplay test input is missing.", path);
        if (new FileInfo(workerPath).Length is <= 0 or > 64L * 1024 * 1024
            || new FileInfo(assemblyPath).Length is <= 0 or > 64L * 1024 * 1024
            || new FileInfo(runtimeConfigPath).Length is <= 0 or > 1024 * 1024
            || new FileInfo(scenePath).Length is <= 0 or > 16L * 1024 * 1024)
            throw new InvalidDataException("A staged gameplay test input exceeds its byte limit.");
        var managedDependencies = request.ManagedDependencyFiles ?? [];
        if (managedDependencies.Length > 16 || managedDependencies.Select(item => item.FileName)
            .Distinct(StringComparer.OrdinalIgnoreCase).Count() != managedDependencies.Length)
            throw new InvalidDataException("Staged managed dependency list is duplicated or exceeds 16 files.");
        var dependencyNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
            { request.WorkerFile, request.AssemblyFile, request.RuntimeConfigFile, request.SceneFile };
        long dependencyBytes = 0;
        foreach (var dependency in managedDependencies)
        {
            var name = dependency.FileName;
            if (!IsLeafName(name) || !name.EndsWith(".dll", StringComparison.OrdinalIgnoreCase)
                || name.Any(character => !(char.IsAsciiLetterOrDigit(character) || character is '_' or '.' or '-'))
                || dependencyNames.Contains(name) || dependency.Sha256.Length != 64
                || dependency.Sha256.Any(character => !Uri.IsHexDigit(character)))
                throw new InvalidDataException("A staged managed dependency filename is invalid or collides with another input.");
            dependencyNames.Add(name);
            var dependencyPath = Path.Combine(inputRoot, name);
            if (!File.Exists(dependencyPath)) throw new FileNotFoundException("A staged managed dependency is missing.", dependencyPath);
            var length = new FileInfo(dependencyPath).Length;
            if (length is <= 0 or > MaxAssemblyBytes || (dependencyBytes += length) > 128L * 1024 * 1024)
                throw new InvalidDataException("Staged managed dependencies exceed their individual or aggregate byte limit.");
            using var dependencyStream = File.OpenRead(dependencyPath);
            var actualHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(dependencyStream)).ToLowerInvariant();
            if (!StringComparer.Ordinal.Equals(actualHash, dependency.Sha256.ToLowerInvariant()))
                throw new InvalidDataException("Staged managed dependency hash does not match the reviewed build.");
        }

        var resultPath = Path.Combine(outputRoot, "game-test-result.json");
        var start = new System.Diagnostics.ProcessStartInfo
        {
            FileName = workerPath,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardError = true,
            RedirectStandardOutput = true,
            StandardOutputEncoding = Encoding.UTF8,
            WorkingDirectory = inputRoot
        };
        foreach (var arg in new[] { "--run", Environment.GetEnvironmentVariable("DOTNET_ROOT") ?? string.Empty,
                     runtimeConfigPath, assemblyPath, request.TypeName, scenePath, "0.1",
                     request.EntityId.ToString(System.Globalization.CultureInfo.InvariantCulture),
                     request.StepCount.ToString(System.Globalization.CultureInfo.InvariantCulture), resultPath })
            start.ArgumentList.Add(arg);
        using var process = System.Diagnostics.Process.Start(start)
            ?? throw new InvalidOperationException("Could not start the restricted native gameplay worker.");
        var diagnostic = new StringBuilder(4096);
        var drainError = Task.Run(() =>
        {
            var buffer = new char[512];
            int read;
            while ((read = process.StandardError.Read(buffer, 0, buffer.Length)) > 0)
            {
                var room = 4096 - diagnostic.Length;
                if (room > 0) diagnostic.Append(buffer, 0, Math.Min(read, room));
            }
        });
        var drainOutput = ReadBoundedOutputAsync(process.StandardOutput, 3072);
        // The supervisor owns the Job Object timeout and terminates descendants.
        process.WaitForExit();
        drainError.GetAwaiter().GetResult();
        var capturedOutput = drainOutput.GetAwaiter().GetResult();
        var outputBytes = Encoding.UTF8.GetBytes(capturedOutput);
        if (outputBytes.Length > 3072 || capturedOutput.EndsWith("[truncated]", StringComparison.Ordinal))
        {
            var marker = Encoding.UTF8.GetBytes("\n[truncated]");
            var boundedLength = 3072 - marker.Length;
            while (boundedLength > 0 && (outputBytes[boundedLength] & 0xC0) == 0x80) boundedLength--;
            Array.Resize(ref outputBytes, boundedLength);
            var marked = new byte[outputBytes.Length + marker.Length];
            outputBytes.CopyTo(marked, 0);
            marker.CopyTo(marked, outputBytes.Length);
            outputBytes = marked;
        }
        var logHex = Convert.ToHexString(outputBytes);
        if (process.ExitCode != 0)
            throw new InvalidOperationException("Restricted gameplay worker failed with exit code " + process.ExitCode
                + (diagnostic.Length == 0 ? "." : ": " + diagnostic.ToString()));

        var resultBytes = AppContainerWorker.ReadBoundedResponse(resultPath, 4096)
            ?? throw new InvalidDataException("Gameplay worker did not produce a bounded result.");
        var result = JsonSerializer.Deserialize<SandboxGameTestResult>(resultBytes, JsonOptions)
            ?? throw new InvalidDataException("Gameplay worker result is empty.");
        if (result.SchemaVersion != 1 || result.Status != "ok" || !result.AppContainer || !result.Job
            || result.Steps != request.StepCount || result.Position is not { Length: 3 }
            || result.Position.Any(value => !double.IsFinite(value)))
            throw new InvalidDataException("Gameplay worker result failed schema or isolation validation.");
        return new WorkerResponse(1, "ok",
            Diagnostics: ["C# lifecycle ran in an AppContainer child assigned to the bounded Job Object."],
            GameTest: result with { LogUtf8Hex = logHex });
    }

    private static async Task<string> ReadBoundedOutputAsync(StreamReader reader, int maxCharacters)
    {
        var captured = new StringBuilder(maxCharacters);
        var buffer = new char[512];
        var truncated = false;
        int read;
        while ((read = await reader.ReadAsync(buffer.AsMemory(0, buffer.Length))) > 0)
        {
            var take = Math.Min(read, maxCharacters - captured.Length);
            if (take > 0) captured.Append(buffer, 0, take);
            if (take < read) truncated = true;
        }
        if (truncated && captured.Length >= 12) captured.Length -= 12;
        if (truncated) captured.Append("[truncated]");
        return captured.ToString();
    }

    [SupportedOSPlatform("windows")]
    private static WorkerResponse RunNativeProcessProbeInWorker(string inputRoot, WorkerRequest request)
    {
        const string expectedName = "AstroEngine.AppContainerNativeProcessProbe.exe";
        if (!StringComparer.Ordinal.Equals(request.NativeProcessFile, expectedName)
            || request.Port is < 1 or > 65535 || string.IsNullOrWhiteSpace(request.ProbePath)
            || request.ProbePath.Length > 32768)
            throw new InvalidDataException("Native process probe request is invalid.");
        var executable = Path.Combine(inputRoot, expectedName);
        var info = new FileInfo(executable);
        if (!info.Exists || (info.Attributes & FileAttributes.ReparsePoint) != 0
            || info.Length is <= 0 or > 64L * 1024 * 1024)
            throw new InvalidDataException("The fixed native process probe is missing or out of bounds.");

        var ordinary = RunNativeChild(executable,
            ["--probe", request.ProbePath, request.Port.ToString(System.Globalization.CultureInfo.InvariantCulture)],
            TimeSpan.FromSeconds(5));
        if (ordinary.ExitCode != 0 || ordinary.Output.Length > 4096
            || !ordinary.Output.StartsWith("{\"status\":\"probe\",", StringComparison.Ordinal))
            throw new InvalidDataException($"Native child probe failed or returned an invalid bounded result (exit {ordinary.ExitCode}): {ordinary.Output}");
        using var document = JsonDocument.Parse(ordinary.Output);
        var root = document.RootElement;
        ulong committedBytes = 0;
        ulong childCount = 0;
        uint processLimitErrorCode = 0;
        ulong aggregateParentBytes = 0;
        ulong aggregateChildBytes = 0;
        uint aggregateDenialErrorCode = 0;
        var verified = root.TryGetProperty("appContainer", out var appContainer) && appContainer.ValueKind == JsonValueKind.True
            && root.TryGetProperty("job", out var inJob) && inJob.ValueKind == JsonValueKind.True
            && root.TryGetProperty("outsideFileDenied", out var fileDenied) && fileDenied.ValueKind == JsonValueKind.True
            && root.TryGetProperty("networkDenied", out var networkDenied) && networkDenied.ValueKind == JsonValueKind.True
            && root.TryGetProperty("memoryLimitEnforced", out var memoryLimit) && memoryLimit.ValueKind == JsonValueKind.True
            && root.TryGetProperty("committedBeforeDenialBytes", out var committed)
            && committed.TryGetUInt64(out committedBytes)
            && committedBytes is >= (384UL * 1024 * 1024) and < (512UL * 1024 * 1024)
            && root.TryGetProperty("activeProcessLimitEnforced", out var processLimit)
            && processLimit.ValueKind == JsonValueKind.True
            && root.TryGetProperty("childrenStartedBeforeDenial", out var childrenStarted)
            && childrenStarted.TryGetUInt64(out childCount) && childCount is > 0 and < 12
            && root.TryGetProperty("processLimitDenialError", out var processLimitError)
            && processLimitError.TryGetUInt32(out processLimitErrorCode)
            && processLimitErrorCode == 1816
            && root.TryGetProperty("aggregateLimitEnforced", out var aggregateLimit)
            && aggregateLimit.ValueKind == JsonValueKind.True
            && root.TryGetProperty("aggregateParentCommittedBytes", out var aggregateParent)
            && aggregateParent.TryGetUInt64(out aggregateParentBytes)
            && aggregateParentBytes is >= (400UL * 1024 * 1024) and < (512UL * 1024 * 1024)
            && root.TryGetProperty("aggregateChildCommittedBytes", out var aggregateChild)
            && aggregateChild.TryGetUInt64(out aggregateChildBytes)
            && aggregateChildBytes is >= (128UL * 1024 * 1024) and < (512UL * 1024 * 1024)
            && root.TryGetProperty("aggregateDenialError", out var aggregateError)
            && aggregateError.TryGetUInt32(out aggregateDenialErrorCode)
            && (aggregateDenialErrorCode == 1816 || aggregateDenialErrorCode == 1455);
        if (!verified)
            throw new InvalidDataException("Native child did not prove AppContainer, Job, file, network, per-process, aggregate-memory, and active-process restrictions.");

        var hang = RunNativeChildHang(executable, TimeSpan.FromSeconds(2), TimeSpan.FromSeconds(1));
        if (!hang.MarkerObserved || !hang.TimedOut || !hang.Terminated)
            throw new InvalidDataException("Native child timeout did not observe, terminate, and reap the controlled hanging process.");
        return new WorkerResponse(1, "ok",
            Diagnostics: ["Fixed native test child inherited AppContainer and Job restrictions; file/network/per-process/aggregate-memory/active-process denials and child timeout were verified."],
            NativeProcessProbe: new NativeProcessProbeResult(true, true, true, true,
                true, committedBytes, true, childCount, true, aggregateParentBytes, aggregateChildBytes,
                aggregateDenialErrorCode, false, 0, 0, false, 0, 0,
                hang.MarkerObserved, hang.TimedOut, hang.Terminated));
    }

    [SupportedOSPlatform("windows")]
    private static WorkerResponse RunNativeEditorBenchmarkInWorker(string inputRoot, string outputRoot, WorkerRequest request)
    {
        const string expectedName = "AstroEngine.EditorBenchmark.exe";
        if (!StringComparer.Ordinal.Equals(request.NativeProcessFile, expectedName))
            throw new InvalidDataException("Native Editor benchmark request is invalid.");
        var editorDirectory = Path.Combine(inputRoot, "editor");
        var executable = Path.Combine(editorDirectory, expectedName);
        var shaderDirectory = Path.Combine(editorDirectory, "shaders");
        var fixtureRoot = Path.Combine(inputRoot, "fixture");
        var fixture = Path.Combine(fixtureRoot, "Assets", "Models", "triangle.gltf");
        var benchmarkProjectRoot = Path.Combine(outputRoot, "benchmark-project");
        var captureDirectory = Path.Combine(outputRoot, "captures");
        var exeInfo = new FileInfo(executable);
        var fixtureInfo = new FileInfo(fixture);
        if (!exeInfo.Exists || (exeInfo.Attributes & FileAttributes.ReparsePoint) != 0
            || exeInfo.Length is <= 0 or > 128L * 1024 * 1024
            || !Directory.Exists(shaderDirectory) || !fixtureInfo.Exists
            || (fixtureInfo.Attributes & FileAttributes.ReparsePoint) != 0
            || fixtureInfo.Length is <= 0 or > 1024 * 1024)
            throw new InvalidDataException("Staged Editor benchmark inputs are missing or out of bounds.");

        var appContainerTemp = Path.GetFullPath(Path.GetTempPath());
        var outputRootFull = Path.GetFullPath(outputRoot).TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
        if (!appContainerTemp.StartsWith(outputRootFull, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("AppContainer temporary directory is outside its granted output root.");
        Directory.CreateDirectory(appContainerTemp);
        Directory.CreateDirectory(benchmarkProjectRoot);
        Directory.CreateDirectory(captureDirectory);

        var startInfo = new System.Diagnostics.ProcessStartInfo(executable)
        {
            UseShellExecute = false,
            CreateNoWindow = true,
            WorkingDirectory = editorDirectory,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            StandardOutputEncoding = new UTF8Encoding(false),
            StandardErrorEncoding = new UTF8Encoding(false)
        };
        startInfo.ArgumentList.Add("--benchmark-3d");
        startInfo.Environment["ASTRO_EDITOR_BENCHMARK_FIXTURE_DIR"] = fixtureRoot;
        startInfo.Environment["ASTRO_EDITOR_BENCHMARK_SHADER_DIR"] = shaderDirectory;
        startInfo.Environment["ASTRO_EDITOR_BENCHMARK_PROJECT_ROOT"] = benchmarkProjectRoot;
        startInfo.Environment["ASTRO_EDITOR_BENCHMARK_CAPTURE_DIR"] = captureDirectory;
        startInfo.Environment["ASTRO_EDITOR_REQUIRE_APPCONTAINER"] = "1";
        using var process = new System.Diagnostics.Process { StartInfo = startInfo };
        if (!process.Start()) throw new InvalidOperationException("Could not start the fixed Editor benchmark child.");
        var stdout = ReadEditorBenchmarkOutputAsync(process.StandardOutput, 128 * 1024);
        var stderr = ReadEditorBenchmarkOutputAsync(process.StandardError, 16 * 1024);
        var timer = System.Diagnostics.Stopwatch.StartNew();
        while (!process.WaitForExit(100))
        {
            if (timer.Elapsed >= TimeSpan.FromSeconds(50) || stdout.IsFaulted || stderr.IsFaulted)
            {
                try { process.Kill(entireProcessTree: true); } catch (InvalidOperationException) { }
                process.WaitForExit(5000);
                throw timer.Elapsed >= TimeSpan.FromSeconds(50)
                    ? new TimeoutException("The fixed Editor benchmark exceeded its 50-second child limit.")
                    : new InvalidDataException("The fixed Editor benchmark exceeded a bounded output limit.");
            }
        }
        process.WaitForExit();
        Task.WaitAll([stdout, stderr], TimeSpan.FromSeconds(2));
        var output = stdout.GetAwaiter().GetResult();
        var errorOutput = stderr.GetAwaiter().GetResult();
        if (process.ExitCode != 0)
        {
            var detail = errorOutput.Length > 2048 ? errorOutput[^2048..] : errorOutput;
            throw new InvalidDataException("The fixed Editor benchmark exited with code " + process.ExitCode
                + (detail.Length == 0 ? "." : ": " + detail));
        }

        var sceneMetrics = output.Split('\n', StringSplitOptions.RemoveEmptyEntries)
            .Select(line => line.TrimEnd('\r'))
            .Where(line => line.StartsWith("[editor-3d-frame-benchmark] scene=", StringComparison.Ordinal))
            .ToArray();
        var expectedScenes = new HashSet<string>(["mesh-grid-1", "mesh-grid-100", "mesh-grid-500", "mesh-grid-1000"], StringComparer.Ordinal);
        foreach (var line in sceneMetrics)
        {
            var sceneMatch = System.Text.RegularExpressions.Regex.Match(line,
                "^\\[editor-3d-frame-benchmark\\] scene=(mesh-grid-(?:1000|500|100|1))\\s");
            if (!sceneMatch.Success || !expectedScenes.Remove(sceneMatch.Groups[1].Value))
                throw new InvalidDataException("The Editor benchmark returned a duplicate or malformed scene metric: " + line);
            var phaseMetricsPresent = new[]
            {
                "mesh_collect", "mesh_camera_setup", "mesh_sort_keys", "mesh_sort"
            }.Select(label => System.Text.RegularExpressions.Regex.IsMatch(line,
                "\\s" + label + "_p50_ms=[0-9.]+\\s+" + label + "_p95_ms=[0-9.]+"))
                .ToArray();
            if (phaseMetricsPresent.Any(present => present) && phaseMetricsPresent.Any(present => !present))
                throw new InvalidDataException("The Editor benchmark returned an incomplete preparation timing breakdown.");
            var detailMetricLabels = new[]
            {
                "mesh_cache_lookup", "mesh_asset_resolve", "mesh_geometry_convert", "mesh_bounds",
                "mesh_material_prepare", "mesh_gpu_upload"
            };
            var detailMetricsPresent = detailMetricLabels.Select(label =>
                    System.Text.RegularExpressions.Regex.IsMatch(line,
                        "\\s" + label + "_p50_ms=[0-9.]+\\s+" + label + "_p95_ms=[0-9.]+"))
                .Concat(new[]
                {
                    "mesh_cache_hits", "mesh_cache_misses", "mesh_cache_refreshes",
                    "primitive_cache_hits", "primitive_cache_misses", "primitive_cache_refreshes"
                }.Select(label => System.Text.RegularExpressions.Regex.IsMatch(line,
                    "\\s" + label + "_p50=[0-9.]+\\s+" + label + "_p95=[0-9.]+")))
                .Concat(new[]
                {
                    "cache_lookup_ms", "asset_resolve_ms", "geometry_convert_ms", "bounds_ms",
                    "material_prepare_ms", "gpu_upload_ms", "mesh_cache_hits", "mesh_cache_misses",
                    "mesh_cache_refreshes", "primitive_cache_hits", "primitive_cache_misses",
                    "primitive_cache_refreshes"
                }.Select(label => System.Text.RegularExpressions.Regex.IsMatch(line,
                    "\\sfirst_frame_" + label + "=[0-9.]+")))
                .ToArray();
            if (detailMetricsPresent.Any(present => present) && detailMetricsPresent.Any(present => !present))
                throw new InvalidDataException("The Editor benchmark returned an incomplete cold/warm cache/geometry timing breakdown.");
            var modelContextMetricsPresent = new[]
            {
                System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_model_context_hits_p50=[0-9.]+\\s+mesh_model_context_hits_p95=[0-9.]+"),
                System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_model_context_misses_p50=[0-9.]+\\s+mesh_model_context_misses_p95=[0-9.]+"),
                System.Text.RegularExpressions.Regex.IsMatch(line, "\\sfirst_frame_model_context_hits=[0-9.]+"),
                System.Text.RegularExpressions.Regex.IsMatch(line, "\\sfirst_frame_model_context_misses=[0-9.]+")
            };
            if (modelContextMetricsPresent.Any(present => present) && modelContextMetricsPresent.Any(present => !present))
                throw new InvalidDataException("The Editor benchmark returned incomplete per-frame model-import cache metrics.");
            var validMetric = System.Text.RegularExpressions.Regex.IsMatch(line,
                    "\\smeshes=[0-9]+\\s+entities=[0-9]+\\s+scene_target=[0-9]+x[0-9]+\\s+measured_frames=48\\s")
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_prepare_p50_ms=[0-9.]+")
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_prepare_p95_ms=[0-9.]+")
                && (phaseMetricsPresent.All(present => present) || phaseMetricsPresent.All(present => !present))
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_submit_p50_ms=[0-9.]+")
                && (detailMetricsPresent.All(present => present) || detailMetricsPresent.All(present => !present))
                && (modelContextMetricsPresent.All(present => present) || modelContextMetricsPresent.All(present => !present))
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\sapp_frame_wall_p50_ms=[0-9.]+")
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\sprocess_working_set_mb=(?:[0-9.]+|unavailable)")
                && System.Text.RegularExpressions.Regex.IsMatch(line, "\\smesh_draws_last_frame=[0-9]+\\s")
                && System.Text.RegularExpressions.Regex.IsMatch(line,
                    "\\soptimization_focus=(?:mesh-preparation|draw-submission|balanced|measure-more)\\s");
            if (!validMetric)
                throw new InvalidDataException("The Editor benchmark omitted a required metric field: " + line);
        }
        if (sceneMetrics.Length != 4 || expectedScenes.Count != 0
            || !output.Contains("[editor-appcontainer] app_container=1 job=1", StringComparison.Ordinal))
            throw new InvalidDataException("The Editor benchmark omitted a scene, the 48-frame sample set, or its AppContainer/Job self-check.");
        var sceneCaptures = new List<NativeEditorBenchmarkCapture>(4);
        foreach (var sceneName in new[] { "mesh-grid-1", "mesh-grid-100", "mesh-grid-500", "mesh-grid-1000" })
        {
            var capturePath = Path.Combine(captureDirectory, sceneName + ".tga");
            var captureInfo = new FileInfo(capturePath);
            if (!captureInfo.Exists || (captureInfo.Attributes & FileAttributes.ReparsePoint) != 0
                || captureInfo.Length is < 18 or > 64L * 1024 * 1024)
                throw new InvalidDataException("The Editor benchmark omitted a bounded Scene View capture.");
            var captureBytes = File.ReadAllBytes(capturePath);
            var width = BitConverter.ToUInt16(captureBytes, 12);
            var height = BitConverter.ToUInt16(captureBytes, 14);
            var bytesPerPixel = captureBytes[16] / 8;
            var expectedLength = 18L + (long)width * height * bytesPerPixel;
            if (captureBytes[0] != 0 || captureBytes[1] != 0 || captureBytes[2] != 2
                || width == 0 || height == 0 || width > 8192 || height > 8192
                || captureBytes[16] is not (24 or 32) || (captureBytes[17] & 0xc0) != 0
                || expectedLength != captureBytes.LongLength)
                throw new InvalidDataException("The Editor benchmark Scene View capture is not a bounded true-color TGA.");
            var pixelHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(captureBytes.AsSpan(18))).ToLowerInvariant();
            sceneCaptures.Add(new NativeEditorBenchmarkCapture(sceneName, width, height, pixelHash));
        }
        if (Directory.EnumerateFiles(captureDirectory, "*", SearchOption.AllDirectories).Count() != 4
            || Directory.EnumerateDirectories(captureDirectory, "*", SearchOption.AllDirectories).Any())
            throw new InvalidDataException("The Editor benchmark capture directory contains unexpected outputs.");
        var renderer = System.Text.RegularExpressions.Regex.Match(output + "\n" + errorOutput,
            "(?m)^\\[editor-appcontainer\\].*renderer=([^\\r\\n]+)\\r?$");
        return new WorkerResponse(1, "ok",
            Diagnostics: ["Fixed --benchmark-3d Editor child completed inside the no-capability AppContainer and Job Object."],
            NativeEditorBenchmark: new NativeEditorBenchmarkResult(true, true, sceneMetrics,
                renderer.Success ? renderer.Groups[1].Value : "unreported", sceneCaptures));
    }

    private static async Task<string> ReadEditorBenchmarkOutputAsync(StreamReader reader, int maxCharacters)
    {
        var output = new System.Text.StringBuilder(Math.Min(maxCharacters, 4096));
        var buffer = new char[4096];
        while (true)
        {
            var count = await reader.ReadAsync(buffer.AsMemory());
            if (count == 0) return output.ToString();
            if (output.Length > maxCharacters - count)
                throw new InvalidDataException("Native Editor benchmark output exceeded its limit.");
            output.Append(buffer, 0, count);
        }
    }

    [SupportedOSPlatform("windows")]
    private static (int ExitCode, string Output) RunNativeChild(string executable, string[] arguments, TimeSpan timeout)
    {
        using var process = new System.Diagnostics.Process();
        process.StartInfo = new System.Diagnostics.ProcessStartInfo(executable)
        {
            UseShellExecute = false, CreateNoWindow = true,
            WorkingDirectory = Path.GetDirectoryName(executable)!,
            RedirectStandardOutput = true, RedirectStandardError = true,
            StandardOutputEncoding = new UTF8Encoding(false), StandardErrorEncoding = new UTF8Encoding(false)
        };
        foreach (var argument in arguments) process.StartInfo.ArgumentList.Add(argument);
        if (!process.Start()) throw new InvalidOperationException("Could not start the fixed native test child.");
        var stdout = process.StandardOutput.ReadToEndAsync();
        var stderr = process.StandardError.ReadToEndAsync();
        if (!process.WaitForExit((int)timeout.TotalMilliseconds))
        {
            try { process.Kill(entireProcessTree: true); } catch (InvalidOperationException) { }
            process.WaitForExit(5000);
            throw new TimeoutException("The native test child exceeded its bounded probe timeout.");
        }
        Task.WaitAll([stdout, stderr], TimeSpan.FromSeconds(2));
        var output = stdout.GetAwaiter().GetResult();
        if (output.Length > 4096 || stderr.Result.Length > 4096)
            throw new InvalidDataException("Native test child output exceeded 4 Ki characters.");
        return (process.ExitCode, output.Trim());
    }

    [SupportedOSPlatform("windows")]
    private static (bool MarkerObserved, bool TimedOut, bool Terminated) RunNativeChildHang(
        string executable, TimeSpan markerTimeout, TimeSpan runTimeout)
    {
        using var process = new System.Diagnostics.Process();
        process.StartInfo = new System.Diagnostics.ProcessStartInfo(executable, "--hang")
        {
            UseShellExecute = false, CreateNoWindow = true,
            WorkingDirectory = Path.GetDirectoryName(executable)!,
            RedirectStandardOutput = true, RedirectStandardError = true,
            StandardOutputEncoding = new UTF8Encoding(false), StandardErrorEncoding = new UTF8Encoding(false)
        };
        if (!process.Start()) throw new InvalidOperationException("Could not start the fixed native hanging child.");
        var marker = process.StandardOutput.ReadLineAsync();
        if (!marker.Wait(markerTimeout) || !StringComparer.Ordinal.Equals(marker.Result, "NATIVE_CHILD_HANG_READY"))
        {
            try { process.Kill(entireProcessTree: true); } catch (InvalidOperationException) { }
            process.WaitForExit(5000);
            return (false, false, process.HasExited);
        }
        var timedOut = !process.WaitForExit((int)runTimeout.TotalMilliseconds);
        if (timedOut)
        {
            try { process.Kill(entireProcessTree: true); } catch (InvalidOperationException) { }
            process.WaitForExit(5000);
        }
        return (true, timedOut, process.HasExited);
    }

    private static string GetTypeName(MetadataReader reader, TypeDefinitionHandle handle)
    {
        var definition = reader.GetTypeDefinition(handle);
        var name = reader.GetString(definition.Name);
        var ns = reader.GetString(definition.Namespace);
        var declaring = definition.GetDeclaringType();
        if (!declaring.IsNil)
            return GetTypeName(reader, declaring) + "+" + name;
        return ns.Length == 0 ? name : ns + "." + name;
    }

    private static bool HasUnmanagedCallersOnlyAttribute(MetadataReader reader, MethodDefinition method)
    {
        foreach (var attributeHandle in method.GetCustomAttributes())
        {
            var attribute = reader.GetCustomAttribute(attributeHandle);
            string typeName;
            if (attribute.Constructor.Kind == HandleKind.MethodDefinition)
            {
                var constructor = reader.GetMethodDefinition((MethodDefinitionHandle)attribute.Constructor);
                typeName = GetTypeName(reader, constructor.GetDeclaringType());
            }
            else if (attribute.Constructor.Kind == HandleKind.MemberReference)
            {
                var constructor = reader.GetMemberReference((MemberReferenceHandle)attribute.Constructor);
                typeName = constructor.Parent.Kind switch
                {
                    HandleKind.TypeReference => GetTypeName(reader, (TypeReferenceHandle)constructor.Parent),
                    HandleKind.TypeDefinition => GetTypeName(reader, (TypeDefinitionHandle)constructor.Parent),
                    _ => string.Empty
                };
            }
            else
            {
                typeName = string.Empty;
            }
            if (StringComparer.Ordinal.Equals(typeName, "System.Runtime.InteropServices.UnmanagedCallersOnlyAttribute"))
                return true;
        }
        return false;
    }

    private static string GetTypeName(MetadataReader reader, TypeReferenceHandle handle)
    {
        var reference = reader.GetTypeReference(handle);
        var name = reader.GetString(reference.Name);
        var ns = reader.GetString(reference.Namespace);
        return ns.Length == 0 ? name : ns + "." + name;
    }

    private static void PrintUsage() => Console.Error.WriteLine(
        "Usage: AstroEngine.CSharpMetadataValidator.exe inspect --dotnet-root <path> --assembly <path> --type <managed-type>\n"
        + "       AstroEngine.CSharpMetadataValidator.exe inspect-many --dotnet-root <path> --assembly <path> --type <managed-type> [--type <managed-type> ...] (maximum 64 types, 8 KiB UTF-8 names)\n"
        + "       AstroEngine.CSharpMetadataValidator.exe --probe --dotnet-root <path> --outside-file <path> --port <port>\n"
        + "       AstroEngine.CSharpMetadataValidator.exe --graphics-timeout-probe --dotnet-root <path> --graphics-library <trusted-test-dll>\n"
        + "       AstroEngine.CSharpMetadataValidator.exe --native-editor-benchmark --dotnet-root <path> --native-executable <astro_editor.exe> --fixture <triangle.gltf>\n"
        + "       AstroEngine.CSharpMetadataValidator.exe game-test <dotnet-root> <native-worker> <assembly> <runtimeconfig> <scene> <managed-type> <entity-id> <steps> <dependency-count> [<dependency.dll> <sha256>]...");

    internal static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNameCaseInsensitive = false,
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        UnmappedMemberHandling = JsonUnmappedMemberHandling.Disallow,
        MaxDepth = 8,
        WriteIndented = false,
        Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping
    };

    private static readonly string[] RequiredMethods = ["OnCreate", "FixedUpdate", "OnDestroy"];

    internal sealed record WorkerResponse(int SchemaVersion, string Status, string ManagedType = "",
        IReadOnlyList<string>? Methods = null, IReadOnlyList<string>? Diagnostics = null,
        bool OutsideFileDenied = false, bool NetworkDenied = false, IReadOnlyList<BindingInspection>? Bindings = null,
        bool TemporaryProfileEnvironment = false, SandboxGameTestResult? GameTest = null,
        [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] GraphicsProbeResult? GraphicsProbe = null,
        [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] bool? TemporaryArtifactsRemoved = null,
        [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] bool? GraphicsProbeHangEntered = null,
        [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] NativeProcessProbeResult? NativeProcessProbe = null,
        [property: JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)] NativeEditorBenchmarkResult? NativeEditorBenchmark = null)
    {
        internal static WorkerResponse Ok(string message) => new(ProtocolVersion, "ok", Diagnostics: [message]);
        internal static WorkerResponse Error(string message) => new(ProtocolVersion, "error", Diagnostics: [message]);
        internal static WorkerResponse MissingType(string type) => new(ProtocolVersion, "missing-type", type,
            Diagnostics: [$"Managed type '{type}' was not found."]);
        internal static WorkerResponse Valid(string type, IReadOnlyList<string> methods) => new(ProtocolVersion, "ok", type, methods);
        internal static WorkerResponse Invalid(string type, IReadOnlyList<string> diagnostics) => new(ProtocolVersion, "invalid-binding", type, Diagnostics: diagnostics);
        internal static WorkerResponse Batch(string status, IReadOnlyList<BindingInspection> bindings)
            => new(ProtocolVersion, status, Bindings: bindings);
    }

    internal sealed record GraphicsProbeResult(bool Attempted, bool DeviceCreated, string HResult, string? FeatureLevel,
        string? NativeStatus = null, string? NativeStage = null, string? NativeRenderer = null,
        bool? ReadbackVerified = null, bool? BgfxReadbackVerified = null, bool? FailureDiagnosticVerified = null);
}

internal sealed class SignatureTypeProvider : ISignatureTypeProvider<string, object?>
{
    internal static readonly SignatureTypeProvider Instance = new();
    public string GetArrayType(string elementType, ArrayShape shape) => elementType + "[]";
    public string GetByReferenceType(string elementType) => elementType + "&";
    public string GetFunctionPointerType(MethodSignature<string> signature) => "fnptr";
    public string GetGenericInstantiation(string genericType, ImmutableArray<string> typeArguments) => genericType + "<" + string.Join(',', typeArguments) + ">";
    public string GetGenericMethodParameter(object? genericContext, int index) => "!!" + index;
    public string GetGenericTypeParameter(object? genericContext, int index) => "!" + index;
    public string GetModifiedType(string modifier, string unmodifiedType, bool isRequired) => unmodifiedType;
    public string GetPinnedType(string elementType) => elementType;
    public string GetPointerType(string elementType) => elementType + "*";
    public string GetPrimitiveType(PrimitiveTypeCode typeCode) => typeCode switch
    {
        PrimitiveTypeCode.Int32 => "System.Int32",
        PrimitiveTypeCode.IntPtr => "System.IntPtr",
        PrimitiveTypeCode.Void => "System.Void",
        _ => "System." + typeCode
    };
    public string GetSZArrayType(string elementType) => elementType + "[]";
    public string GetTypeFromDefinition(MetadataReader reader, TypeDefinitionHandle handle, byte rawTypeKind)
        => ProgramTypeName(reader, handle);
    public string GetTypeFromReference(MetadataReader reader, TypeReferenceHandle handle, byte rawTypeKind)
    {
        var reference = reader.GetTypeReference(handle);
        var ns = reader.GetString(reference.Namespace);
        var name = reader.GetString(reference.Name);
        return ns.Length == 0 ? name : ns + "." + name;
    }
    public string GetTypeFromSpecification(MetadataReader reader, object? genericContext, TypeSpecificationHandle handle, byte rawTypeKind)
        => reader.GetTypeSpecification(handle).DecodeSignature(this, genericContext);
    private static string ProgramTypeName(MetadataReader reader, TypeDefinitionHandle handle)
    {
        var definition = reader.GetTypeDefinition(handle);
        var ns = reader.GetString(definition.Namespace);
        var name = reader.GetString(definition.Name);
        return ns.Length == 0 ? name : ns + "." + name;
    }
}

internal static class NativeMethods
{
    internal const int PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES = 0x00020009;
    internal const uint EXTENDED_STARTUPINFO_PRESENT = 0x00080000;
    internal const uint CREATE_SUSPENDED = 0x00000004;
    internal const uint CREATE_NO_WINDOW = 0x08000000;
    internal const uint CREATE_UNICODE_ENVIRONMENT = 0x00000400;
    internal const uint WAIT_OBJECT_0 = 0;
    internal const uint WAIT_TIMEOUT = 258;
    internal const int JobObjectExtendedLimitInformation = 9;
    internal const int JobObjectAssociateCompletionPortInformation = 7;
    internal const uint JOB_OBJECT_LIMIT_ACTIVE_PROCESS = 0x00000008;
    internal const uint JOB_OBJECT_LIMIT_PROCESS_MEMORY = 0x00000100;
    internal const uint JOB_OBJECT_LIMIT_JOB_MEMORY = 0x00000200;
    internal const uint JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x00002000;
    internal const uint JOB_OBJECT_MSG_JOB_MEMORY_LIMIT = 10;
    internal const int ERROR_ALREADY_EXISTS = 183;

    [DllImport("d3d11.dll", ExactSpelling = true)]
    internal static extern int D3D11CreateDevice(IntPtr adapter, int driverType, IntPtr software, uint flags,
        IntPtr featureLevels, uint numFeatureLevels, uint sdkVersion, out IntPtr device,
        out uint featureLevel, out IntPtr immediateContext);

    [StructLayout(LayoutKind.Sequential)] internal struct SecurityCapabilities
    {
        public IntPtr AppContainerSid; public IntPtr Capabilities; public uint CapabilityCount; public uint Reserved;
    }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] internal struct StartupInfo
    {
        public uint cb; public string? lpReserved; public string? lpDesktop; public string? lpTitle;
        public uint dwX; public uint dwY; public uint dwXSize; public uint dwYSize; public uint dwXCountChars; public uint dwYCountChars;
        public uint dwFillAttribute; public uint dwFlags; public ushort wShowWindow; public ushort cbReserved2;
        public IntPtr lpReserved2; public IntPtr hStdInput; public IntPtr hStdOutput; public IntPtr hStdError;
    }
    [StructLayout(LayoutKind.Sequential)] internal struct StartupInfoEx { public StartupInfo StartupInfo; public IntPtr lpAttributeList; }
    [StructLayout(LayoutKind.Sequential)] internal struct ProcessInformation
    {
        public IntPtr hProcess; public IntPtr hThread; public uint dwProcessId; public uint dwThreadId;
    }
    [StructLayout(LayoutKind.Sequential)] internal struct BasicLimitInformation
    {
        public long PerProcessUserTimeLimit; public long PerJobUserTimeLimit; public uint LimitFlags;
        public UIntPtr MinimumWorkingSetSize; public UIntPtr MaximumWorkingSetSize; public uint ActiveProcessLimit;
        public UIntPtr Affinity; public uint PriorityClass; public uint SchedulingClass;
    }
    [StructLayout(LayoutKind.Sequential)] internal struct IoCounters
    {
        public ulong ReadOperationCount, WriteOperationCount, OtherOperationCount, ReadTransferCount, WriteTransferCount, OtherTransferCount;
    }
    [StructLayout(LayoutKind.Sequential)] internal struct ExtendedLimitInformation
    {
        public BasicLimitInformation BasicLimitInformation; public IoCounters IoInfo;
        public UIntPtr ProcessMemoryLimit, JobMemoryLimit, PeakProcessMemoryUsed, PeakJobMemoryUsed;
    }
    [StructLayout(LayoutKind.Sequential)] internal struct AssociateCompletionPortInformation
    {
        public IntPtr CompletionKey;
        public IntPtr CompletionPort;
    }

    [DllImport("userenv.dll", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern int CreateAppContainerProfile(
        string appContainerName, string displayName, string description, IntPtr capabilities, uint capabilityCount, out IntPtr sid);
    [DllImport("userenv.dll", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern int DeleteAppContainerProfile(string appContainerName);
    [DllImport("advapi32.dll", SetLastError = true)] internal static extern IntPtr FreeSid(IntPtr sid);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool InitializeProcThreadAttributeList(IntPtr list, int count, int flags, ref IntPtr size);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool UpdateProcThreadAttribute(IntPtr list, uint flags, IntPtr attribute, IntPtr value, IntPtr size, IntPtr previous, IntPtr returned);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern void DeleteProcThreadAttributeList(IntPtr list);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] internal static extern bool CreateProcessW(
        string applicationName, System.Text.StringBuilder commandLine, IntPtr processAttributes, IntPtr threadAttributes,
        bool inheritHandles, uint creationFlags, IntPtr environment, string currentDirectory,
        ref StartupInfoEx startupInfo, out ProcessInformation processInformation);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern IntPtr CreateJobObjectW(IntPtr attributes, string? name);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern IntPtr CreateIoCompletionPort(IntPtr fileHandle, IntPtr existingCompletionPort, UIntPtr completionKey, uint numberOfConcurrentThreads);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool GetQueuedCompletionStatus(IntPtr completionPort, out uint bytesTransferred, out UIntPtr completionKey, out IntPtr overlapped, uint milliseconds);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool SetInformationJobObject(IntPtr job, int infoClass, ref ExtendedLimitInformation info, uint length);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool SetInformationJobObject(IntPtr job, int infoClass, ref AssociateCompletionPortInformation info, uint length);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool QueryInformationJobObject(IntPtr job, int infoClass, ref ExtendedLimitInformation info, uint length, out uint returnLength);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool TerminateJobObject(IntPtr job, uint exitCode);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool TerminateProcess(IntPtr process, uint exitCode);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern uint ResumeThread(IntPtr thread);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern uint WaitForSingleObject(IntPtr handle, uint milliseconds);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool GetExitCodeProcess(IntPtr process, out uint exitCode);
    [DllImport("kernel32.dll", SetLastError = true)] internal static extern bool CloseHandle(IntPtr handle);
}

internal sealed record WorkerRequest(int SchemaVersion, string Operation, string AssemblyFile = "", string TypeName = "",
    string ProbePath = "", int Port = 0, int DelayMilliseconds = 0, string[]? TypeNames = null,
    string WorkerFile = "", string RuntimeConfigFile = "", string SceneFile = "", ulong EntityId = 0,
    uint StepCount = 0, double DeltaSeconds = 0.0, ManagedDependencyFile[]? ManagedDependencyFiles = null,
    string GraphicsProbeLibrary = "", int GraphicsProbeMode = 0, string NativeProcessFile = "");

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate int NativeGraphicsProbeDelegate(uint mode, IntPtr output, int capacity);

internal sealed record NativeGraphicsProbeResult(string? Status, string? Stage, string? Renderer,
    bool? ReadbackVerified, bool? BgfxReadbackVerified, bool? FailureDiagnosticVerified);

internal sealed record ManagedDependencyInput(string SourcePath, string Sha256);
internal sealed record ManagedDependencyFile(string FileName, string Sha256);

internal sealed record SandboxGameTestResult(int SchemaVersion, string Status, uint Steps, bool AppContainer,
    bool Job, double[] Position, string LogUtf8Hex = "");

internal sealed record NativeProcessProbeResult(bool AppContainer, bool Job, bool OutsideFileDenied,
    bool NetworkDenied, bool MemoryLimitEnforced, ulong CommittedBeforeDenialBytes,
    bool ActiveProcessLimitEnforced, ulong ChildrenStartedBeforeDenial,
    bool AggregateMemoryLimitEnforced, ulong AggregateParentCommittedBytes,
    ulong AggregateChildCommittedBytes, uint AggregateDenialError,
    bool RequiredJobLimitsVerified, ulong ConfiguredProcessMemoryLimitBytes,
    uint ConfiguredActiveProcessLimit,
    bool JobMemoryLimitNotificationObserved, ulong ConfiguredJobMemoryLimitBytes,
    ulong PeakJobCommitBytes,
    bool HangMarkerObserved, bool TimedOut, bool ChildTerminated);

internal sealed record NativeEditorBenchmarkResult(bool AppContainer, bool Job,
    IReadOnlyList<string> SceneMetrics, string Renderer, IReadOnlyList<NativeEditorBenchmarkCapture> Captures);

internal sealed record NativeEditorBenchmarkCapture(string SceneId, int Width, int Height, string PixelSha256);

internal sealed record BindingInspection(string ManagedType, string Status, IReadOnlyList<string>? Methods,
    IReadOnlyList<string>? Diagnostics);

[SupportedOSPlatform("windows")]
internal static class AppContainerWorker
{
    private const uint ProcessMemoryLimitBytes = 512u * 1024u * 1024u;
    private const uint JobMemoryLimitBytes = 768u * 1024u * 1024u;
    private const uint ActiveProcessLimit = 8;
    private const long MaxManagedDependencyAssemblyBytes = 64L * 1024 * 1024;

    internal static bool JobLimitPolicySelfTest(out int rejectedInvalidPolicies,
        out int invalidPoliciesBlocked, out bool validCallbacksInOrder, out int cleanupScenariosPassed)
    {
        const uint requiredFlags = NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
            | NativeMethods.JOB_OBJECT_LIMIT_PROCESS_MEMORY
            | NativeMethods.JOB_OBJECT_LIMIT_ACTIVE_PROCESS
            | NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY;
        var valid = new NativeMethods.ExtendedLimitInformation
        {
            BasicLimitInformation = new NativeMethods.BasicLimitInformation
            {
                LimitFlags = requiredFlags,
                ActiveProcessLimit = ActiveProcessLimit
            },
            ProcessMemoryLimit = (UIntPtr)ProcessMemoryLimitBytes,
            JobMemoryLimit = (UIntPtr)JobMemoryLimitBytes
        };

        rejectedInvalidPolicies = 0;
        invalidPoliciesBlocked = 0;
        validCallbacksInOrder = false;
        cleanupScenariosPassed = 0;
        if (!HasRequiredJobLimits(valid))
            return false;

        var validCallbackOrder = new List<string>(3);
        StartWorkerAfterPolicyVerified(valid,
            () => validCallbackOrder.Add("prepare"),
            () => validCallbackOrder.Add("assign"),
            () => validCallbackOrder.Add("resume"),
            () => { });
        validCallbacksInOrder = validCallbackOrder.SequenceEqual(
            new[] { "prepare", "assign", "resume" }, StringComparer.Ordinal);

        var invalidPolicies = new List<NativeMethods.ExtendedLimitInformation>(10);
        foreach (var flag in new[]
        {
            NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE,
            NativeMethods.JOB_OBJECT_LIMIT_PROCESS_MEMORY,
            NativeMethods.JOB_OBJECT_LIMIT_ACTIVE_PROCESS,
            NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY
        })
        {
            var candidate = valid;
            var basic = candidate.BasicLimitInformation;
            basic.LimitFlags &= ~flag;
            candidate.BasicLimitInformation = basic;
            invalidPolicies.Add(candidate);
        }

        foreach (var processCount in new[] { ActiveProcessLimit - 1, ActiveProcessLimit + 1 })
        {
            var candidate = valid;
            var basic = candidate.BasicLimitInformation;
            basic.ActiveProcessLimit = processCount;
            candidate.BasicLimitInformation = basic;
            invalidPolicies.Add(candidate);
        }

        foreach (var processMemory in new[] { ProcessMemoryLimitBytes - 1, ProcessMemoryLimitBytes + 1 })
        {
            var candidate = valid;
            candidate.ProcessMemoryLimit = (UIntPtr)processMemory;
            invalidPolicies.Add(candidate);
        }

        foreach (var jobMemory in new[] { JobMemoryLimitBytes - 1, JobMemoryLimitBytes + 1 })
        {
            var candidate = valid;
            candidate.JobMemoryLimit = (UIntPtr)jobMemory;
            invalidPolicies.Add(candidate);
        }

        foreach (var invalid in invalidPolicies)
        {
            if (!HasRequiredJobLimits(invalid)) rejectedInvalidPolicies++;
            var preparationCalled = false;
            var assignmentCalled = false;
            var resumeCalled = false;
            try
            {
                StartWorkerAfterPolicyVerified(invalid,
                    () => preparationCalled = true,
                    () => assignmentCalled = true,
                    () => resumeCalled = true,
                    () => { });
            }
            catch (InvalidOperationException)
            {
                if (!preparationCalled && !assignmentCalled && !resumeCalled) invalidPoliciesBlocked++;
            }
        }

        var cleanupSelfTestPassed = WorkerLaunchCleanupSelfTest(out cleanupScenariosPassed);
        return rejectedInvalidPolicies == 10
            && invalidPoliciesBlocked == 10
            && validCallbacksInOrder
            && cleanupSelfTestPassed;
    }

    private static void StartWorkerAfterPolicyVerified(NativeMethods.ExtendedLimitInformation limits,
        Action prepareLaunch, Action assignProcess, Action resumeThread, Action cleanupAfterFailure)
    {
        try
        {
            if (!HasRequiredJobLimits(limits))
                throw new InvalidOperationException(
                    "Job Object resource limits did not match the required process count and memory ceilings.");
            prepareLaunch();
            assignProcess();
            resumeThread();
        }
        catch
        {
            cleanupAfterFailure();
            throw;
        }
    }

    private sealed class WorkerLaunchOwnership
    {
        internal NativeMethods.ProcessInformation Process;
        internal IntPtr Job;
        internal IntPtr CompletionPort;
    }

    private static IReadOnlyList<string> CleanupFailedWorkerLaunch(WorkerLaunchOwnership ownership,
        Action<IntPtr> terminateJob, Action<IntPtr> terminateProcess, Action<IntPtr> closeHandle)
    {
        var process = ownership.Process;
        var job = ownership.Job;
        var completionPort = ownership.CompletionPort;
        ownership.Process = default;
        ownership.Job = IntPtr.Zero;
        ownership.CompletionPort = IntPtr.Zero;

        var failures = new List<string>();
        void Attempt(string operation, Action cleanup)
        {
            try { cleanup(); }
            catch (Exception exception) { failures.Add(operation + ": " + exception.GetType().Name + ": " + exception.Message); }
        }

        if (job != IntPtr.Zero)
        {
            Attempt("terminate-job", () => terminateJob(job));
            Attempt("close-job", () => closeHandle(job));
        }
        if (completionPort != IntPtr.Zero)
            Attempt("close-completion-port", () => closeHandle(completionPort));
        if (process.hProcess != IntPtr.Zero)
            Attempt("terminate-process", () => terminateProcess(process.hProcess));
        if (process.hThread != IntPtr.Zero)
            Attempt("close-thread", () => closeHandle(process.hThread));
        if (process.hProcess != IntPtr.Zero)
            Attempt("close-process", () => closeHandle(process.hProcess));
        return failures;
    }

    private static bool WorkerLaunchCleanupSelfTest(out int scenariosPassed)
    {
        scenariosPassed = 0;
        bool RunScenario(bool includeProcess, bool includeJob, bool includePort,
            string? injectedCleanupFailure, string? injectedStartupFailure)
        {
            var ownership = new WorkerLaunchOwnership
            {
                Process = includeProcess
                    ? new NativeMethods.ProcessInformation { hProcess = new IntPtr(101), hThread = new IntPtr(102) }
                    : default,
                Job = includeJob ? new IntPtr(201) : IntPtr.Zero,
                CompletionPort = includePort ? new IntPtr(301) : IntPtr.Zero
            };
            var calls = new List<string>();
            Action<IntPtr> terminateJob = handle => Record("terminate-job", handle);
            Action<IntPtr> terminateProcess = handle => Record("terminate-process", handle);
            Action<IntPtr> closeHandle = handle =>
            {
                var name = handle == new IntPtr(201) ? "close-job"
                    : handle == new IntPtr(301) ? "close-completion-port"
                    : handle == new IntPtr(102) ? "close-thread" : "close-process";
                Record(name, handle);
            };
            void Record(string operation, IntPtr handle)
            {
                calls.Add(operation + ":" + handle.ToInt64());
                if (string.Equals(injectedCleanupFailure, operation, StringComparison.Ordinal))
                    throw new InvalidOperationException("Injected cleanup failure.");
            }

            IReadOnlyList<string> failures;
            if (injectedStartupFailure is null)
            {
                failures = CleanupFailedWorkerLaunch(ownership, terminateJob, terminateProcess, closeHandle);
            }
            else
            {
                var requiredFlags = NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
                    | NativeMethods.JOB_OBJECT_LIMIT_PROCESS_MEMORY
                    | NativeMethods.JOB_OBJECT_LIMIT_ACTIVE_PROCESS
                    | NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY;
                var validPolicy = new NativeMethods.ExtendedLimitInformation
                {
                    BasicLimitInformation = new NativeMethods.BasicLimitInformation
                    {
                        LimitFlags = requiredFlags,
                        ActiveProcessLimit = ActiveProcessLimit
                    },
                    ProcessMemoryLimit = (UIntPtr)ProcessMemoryLimitBytes,
                    JobMemoryLimit = (UIntPtr)JobMemoryLimitBytes
                };
                IReadOnlyList<string> startupCleanupFailures = Array.Empty<string>();
                string? observedStartupFailure = null;
                try
                {
                    StartWorkerAfterPolicyVerified(validPolicy,
                        () =>
                        {
                            if (injectedStartupFailure == "create-port")
                                throw new InvalidOperationException("Injected port creation failure.");
                            ownership.CompletionPort = new IntPtr(301);
                            if (injectedStartupFailure == "associate-port")
                                throw new InvalidOperationException("Injected port association failure.");
                        },
                        () =>
                        {
                            if (injectedStartupFailure == "assign")
                                throw new InvalidOperationException("Injected process assignment failure.");
                        },
                        () =>
                        {
                            if (injectedStartupFailure == "resume")
                                throw new InvalidOperationException("Injected thread resume failure.");
                        },
                        () => startupCleanupFailures = CleanupFailedWorkerLaunch(
                            ownership, terminateJob, terminateProcess, closeHandle));
                }
                catch (InvalidOperationException exception)
                {
                    observedStartupFailure = exception.Message;
                }
                failures = startupCleanupFailures;
                var expectedStartupFailure = injectedStartupFailure switch
                {
                    "create-port" => "Injected port creation failure.",
                    "associate-port" => "Injected port association failure.",
                    "assign" => "Injected process assignment failure.",
                    "resume" => "Injected thread resume failure.",
                    _ => null
                };
                if (!string.Equals(observedStartupFailure, expectedStartupFailure, StringComparison.Ordinal))
                    return false;
            }

            var expectedCalls = new List<string>();
            if (includeJob)
            {
                expectedCalls.Add("terminate-job:201");
                expectedCalls.Add("close-job:201");
            }
            var ownsPortAfterStartupFailure = injectedStartupFailure is not null
                && injectedStartupFailure != "create-port";
            if (includePort || ownsPortAfterStartupFailure) expectedCalls.Add("close-completion-port:301");
            if (includeProcess)
            {
                expectedCalls.Add("terminate-process:101");
                expectedCalls.Add("close-thread:102");
                expectedCalls.Add("close-process:101");
            }
            return calls.SequenceEqual(expectedCalls, StringComparer.Ordinal)
                && failures.Count == (injectedCleanupFailure is null ? 0 : 1)
                && (injectedCleanupFailure is null || failures[0].StartsWith(injectedCleanupFailure + ":", StringComparison.Ordinal))
                && ownership.Process.hProcess == IntPtr.Zero
                && ownership.Process.hThread == IntPtr.Zero
                && ownership.Job == IntPtr.Zero
                && ownership.CompletionPort == IntPtr.Zero;
        }

        var passed = new List<bool>
        {
            RunScenario(false, false, false, null, null),
            RunScenario(true, false, false, null, null),
            RunScenario(true, true, false, null, null),
            RunScenario(true, true, true, null, null),
            RunScenario(true, true, false, null, "create-port"),
            RunScenario(true, true, false, null, "associate-port"),
            RunScenario(true, true, false, null, "assign"),
            RunScenario(true, true, false, null, "resume")
        };
        foreach (var failure in new[]
        {
            "terminate-job", "close-job", "close-completion-port",
            "terminate-process", "close-thread", "close-process"
        })
            passed.Add(RunScenario(true, true, true, failure, null));

        foreach (var (startupFailure, cleanupFailure) in new[]
        {
            ("create-port", "terminate-job"),
            ("associate-port", "close-completion-port"),
            ("assign", "terminate-process"),
            ("resume", "close-thread")
        })
            passed.Add(RunScenario(true, true, false, cleanupFailure, startupFailure));

        scenariosPassed = passed.Count(result => result);
        return passed.Count == 18 && scenariosPassed == 18;
    }

    private static bool HasRequiredJobLimits(NativeMethods.ExtendedLimitInformation limits)
    {
        const uint requiredFlags = NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
            | NativeMethods.JOB_OBJECT_LIMIT_PROCESS_MEMORY
            | NativeMethods.JOB_OBJECT_LIMIT_ACTIVE_PROCESS
            | NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY;
        return (limits.BasicLimitInformation.LimitFlags & requiredFlags) == requiredFlags
            && limits.BasicLimitInformation.ActiveProcessLimit == ActiveProcessLimit
            && limits.ProcessMemoryLimit.ToUInt64() == ProcessMemoryLimitBytes
            && limits.JobMemoryLimit.ToUInt64() == JobMemoryLimitBytes;
    }

    internal static Program.WorkerResponse RunGameTest(string dotnetRoot, string workerPath,
        string assemblyPath, string runtimeConfigPath, string scenePath, string typeName,
        ulong entityId, uint steps, IReadOnlyList<ManagedDependencyInput> dependencies, TimeSpan timeout)
    {
        var worker = new FileInfo(workerPath);
        var assembly = new FileInfo(assemblyPath);
        var runtimeConfig = new FileInfo(runtimeConfigPath);
        var scene = new FileInfo(scenePath);
        if (!worker.Exists || worker.Length is <= 0 or > 64L * 1024 * 1024
            || !assembly.Exists || assembly.Length is <= 0 or > 64L * 1024 * 1024
            || !runtimeConfig.Exists || runtimeConfig.Length is <= 0 or > 1024 * 1024
            || !scene.Exists || scene.Length is <= 0 or > 16L * 1024 * 1024
            || string.IsNullOrWhiteSpace(typeName) || typeName.Length > 512 || typeName.Any(char.IsControl)
            || entityId == 0 || steps is 0 or > 10000)
            return Program.WorkerResponse.Error("A gameplay test input is missing, invalid, or exceeds its protocol bound.");

        if (dependencies.Count > 16) return Program.WorkerResponse.Error("Managed dependency count exceeds 16.");
        var dependencyFiles = new List<(FileInfo File, string Hash)>();
        var dependencyNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
            { worker.Name, assembly.Name, runtimeConfig.Name, scene.Name };
        long dependencyBytes = 0;
        var assemblyDirectory = Path.GetFullPath(assembly.DirectoryName ?? string.Empty) + Path.DirectorySeparatorChar;
        foreach (var dependency in dependencies)
        {
            if (dependency.Sha256.Length != 64 || dependency.Sha256.Any(character => !Uri.IsHexDigit(character)))
                return Program.WorkerResponse.Error("A managed dependency hash is invalid.");
            var file = new FileInfo(dependency.SourcePath);
            var fullPath = Path.GetFullPath(file.FullName);
            if (!fullPath.StartsWith(assemblyDirectory, StringComparison.OrdinalIgnoreCase)
                || !string.Equals(file.Extension, ".dll", StringComparison.OrdinalIgnoreCase)
                || file.Name.Length is 0 or > 128 || file.Name.Any(character => !(char.IsAsciiLetterOrDigit(character)
                    || character is '_' or '.' or '-'))
                || !dependencyNames.Add(file.Name) || !file.Exists
                || (file.Attributes & FileAttributes.ReparsePoint) != 0
                || file.Length is <= 0 or > MaxManagedDependencyAssemblyBytes)
                return Program.WorkerResponse.Error("A managed dependency is outside the build generation, duplicated, or exceeds 64 MiB.");
            using (var stream = file.OpenRead())
            {
                var actualHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(stream)).ToLowerInvariant();
                if (!StringComparer.Ordinal.Equals(actualHash, dependency.Sha256.ToLowerInvariant()))
                    return Program.WorkerResponse.Error("A managed dependency changed after build validation.");
            }
            using (var stream = file.OpenRead())
            using (var pe = new PEReader(stream))
            {
                if (!pe.HasMetadata || !pe.GetMetadataReader().IsAssembly)
                    return Program.WorkerResponse.Error("A sidecar .dll is not a managed CLI assembly.");
            }
            dependencyBytes += file.Length;
            if (dependencyBytes > 128L * 1024 * 1024)
                return Program.WorkerResponse.Error("Managed dependencies exceed the 128 MiB aggregate limit.");
            dependencyFiles.Add((file, dependency.Sha256.ToLowerInvariant()));
        }

        if (string.IsNullOrWhiteSpace(assembly.Name) || assembly.Name.Length > 128
            || assembly.Name.Contains('/') || assembly.Name.Contains('\\')
            || string.IsNullOrWhiteSpace(runtimeConfig.Name) || runtimeConfig.Name.Length > 128
            || runtimeConfig.Name.Contains('/') || runtimeConfig.Name.Contains('\\'))
            return Program.WorkerResponse.Error("Assembly and runtimeconfig filenames must be plain file names.");
        var request = new WorkerRequest(1, "game-test", AssemblyFile: assembly.Name, TypeName: typeName,
            WorkerFile: "AstroEngine.CSharpSandboxGameTestWorker.exe", RuntimeConfigFile: runtimeConfig.Name,
            SceneFile: "scene.astro-scene", EntityId: entityId, StepCount: steps, DeltaSeconds: 0.1,
            ManagedDependencyFiles: dependencyFiles.Select(item => new ManagedDependencyFile(
                item.File.Name, item.Hash)).ToArray());
        return Run(dotnetRoot, request, timeout, inputRoot =>
        {
            File.Copy(worker.FullName, Path.Combine(inputRoot, request.WorkerFile));
            File.Copy(assembly.FullName, Path.Combine(inputRoot, request.AssemblyFile));
            File.Copy(runtimeConfig.FullName, Path.Combine(inputRoot, request.RuntimeConfigFile));
            File.Copy(scene.FullName, Path.Combine(inputRoot, request.SceneFile));
            foreach (var dependency in dependencyFiles)
            {
                using var input = dependency.File.OpenRead();
                var staged = Path.Combine(inputRoot, dependency.File.Name);
                using (var output = new FileStream(staged, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                    input.CopyTo(output);
                using var verify = File.OpenRead(staged);
                var stagedHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(verify)).ToLowerInvariant();
                if (!StringComparer.Ordinal.Equals(stagedHash, dependency.Hash))
                    throw new InvalidDataException("A managed dependency changed while being staged.");
            }
        });
    }

    internal static Program.WorkerResponse Inspect(string dotnetRoot, string assemblyPath, string managedTypeName, TimeSpan timeout)
    {
        var info = new FileInfo(assemblyPath);
        if (!info.Exists || info.Length <= 0 || info.Length > 64L * 1024 * 1024)
            return Program.WorkerResponse.Error("Assembly is missing, empty, or exceeds 64 MiB.");
        var request = new WorkerRequest(1, "inspect", "project.dll", managedTypeName);
        return Run(dotnetRoot, request, timeout, inputRoot => File.Copy(info.FullName, Path.Combine(inputRoot, "project.dll")));
    }

    internal static Program.WorkerResponse InspectMany(string dotnetRoot, string assemblyPath, IReadOnlyList<string> managedTypeNames, TimeSpan timeout)
    {
        var info = new FileInfo(assemblyPath);
        if (!info.Exists || info.Length <= 0 || info.Length > 64L * 1024 * 1024)
            return Program.WorkerResponse.Error("Assembly is missing, empty, or exceeds 64 MiB.");
        if (managedTypeNames.Count is 0 or > Program.MaxTypesPerWorker || managedTypeNames.Any(name => string.IsNullOrWhiteSpace(name)
            || name.Length > 512 || name.Any(char.IsControl))
            || managedTypeNames.Sum(name => Encoding.UTF8.GetByteCount(name)) > 8192)
            return Program.WorkerResponse.Error("Managed type list is empty or exceeds the protocol limits.");
        var request = new WorkerRequest(1, "inspect-many", "project.dll", TypeNames: managedTypeNames.ToArray());
        return Run(dotnetRoot, request, timeout, inputRoot => File.Copy(info.FullName, Path.Combine(inputRoot, "project.dll")));
    }

    internal static Program.WorkerResponse Probe(string dotnetRoot, string outsidePath, int port,
        string? graphicsProbeLibrary, TimeSpan timeout)
    {
        if (graphicsProbeLibrary is null)
            return Run(dotnetRoot, new WorkerRequest(1, "probe", ProbePath: Path.GetFullPath(outsidePath), Port: port), timeout, null);
        var source = new FileInfo(graphicsProbeLibrary);
        if (!source.Exists || source.Length is <= 0 or > 64L * 1024 * 1024 || !StringComparer.OrdinalIgnoreCase.Equals(source.Extension, ".dll"))
            return Program.WorkerResponse.Error("Trusted graphics probe library is missing or out of bounds.");
        const string stagedName = "astro_appcontainer_graphics_probe.dll";
        var request = new WorkerRequest(1, "probe", ProbePath: Path.GetFullPath(outsidePath), Port: port,
            GraphicsProbeLibrary: stagedName);
        var cleanupConfirmed = false;
        var response = Run(dotnetRoot, request, timeout,
            inputRoot => File.Copy(source.FullName, Path.Combine(inputRoot, stagedName)),
            removed => cleanupConfirmed = removed);
        return response with { TemporaryArtifactsRemoved = cleanupConfirmed };
    }

    internal static Program.WorkerResponse GraphicsTimeoutProbe(string dotnetRoot, string graphicsProbeLibrary)
    {
        var source = new FileInfo(graphicsProbeLibrary);
        if (!source.Exists || source.Length is <= 0 or > 64L * 1024 * 1024
            || !StringComparer.OrdinalIgnoreCase.Equals(source.Extension, ".dll"))
            return Program.WorkerResponse.Error("Trusted graphics probe library is missing or out of bounds.");
        const string stagedName = "astro_appcontainer_graphics_probe.dll";
        var request = new WorkerRequest(1, "probe", ProbePath: Path.Combine(Path.GetTempPath(), "outside-sentinel-not-present"),
            Port: 1, GraphicsProbeLibrary: stagedName, GraphicsProbeMode: 2);
        var cleanupConfirmed = false;
        var hangMarkerVerified = false;
        var response = Run(dotnetRoot, request, TimeSpan.FromSeconds(10),
            inputRoot => File.Copy(source.FullName, Path.Combine(inputRoot, stagedName)),
            removed => cleanupConfirmed = removed,
            markerExists => hangMarkerVerified = markerExists);
        var wasTerminated = response.Status == "error"
            && response.Diagnostics?.Any(message => StringComparer.Ordinal.Equals(message,
                "Metadata worker exceeded its time limit and was terminated.")) == true;
        return wasTerminated && hangMarkerVerified && cleanupConfirmed
            ? new Program.WorkerResponse(1, "terminated", Diagnostics: ["Graphics worker was terminated by its Job Object timeout."],
                TemporaryArtifactsRemoved: true, GraphicsProbeHangEntered: true)
            : Program.WorkerResponse.Error("Graphics timeout probe failed to verify worker termination and cleanup: "
                + (response.Diagnostics is null ? response.Status : string.Join("; ", response.Diagnostics)))
                with { TemporaryArtifactsRemoved = cleanupConfirmed, GraphicsProbeHangEntered = hangMarkerVerified };
    }

    internal static Program.WorkerResponse TimeoutProbe(string dotnetRoot)
    {
        var result = Run(dotnetRoot, new WorkerRequest(1, "sleep", DelayMilliseconds: 10_000), TimeSpan.FromSeconds(5), null);
        return result.Status == "error" && result.Diagnostics?.Any(d => d.Contains("exceeded its time limit", StringComparison.Ordinal)) == true
            ? new Program.WorkerResponse(1, "terminated", Diagnostics: ["Timed worker was terminated by its Job Object."])
            : result;
    }

    internal static Program.WorkerResponse NativeProcessProbe(string dotnetRoot, string executablePath,
        string outsidePath, int port)
    {
        const string stagedName = "AstroEngine.AppContainerNativeProcessProbe.exe";
        var source = new FileInfo(executablePath);
        if (!OperatingSystem.IsWindows() || !source.Exists || (source.Attributes & FileAttributes.ReparsePoint) != 0
            || source.Length is <= 0 or > 64L * 1024 * 1024
            || !StringComparer.OrdinalIgnoreCase.Equals(source.Extension, ".exe")
            || port is < 1 or > 65535 || string.IsNullOrWhiteSpace(outsidePath) || outsidePath.Length > 32768)
            return Program.WorkerResponse.Error("Fixed native test executable or probe parameters are invalid.");
        var request = new WorkerRequest(1, "native-process-probe", ProbePath: Path.GetFullPath(outsidePath),
            Port: port, NativeProcessFile: stagedName);
        var cleanupConfirmed = false;
        var response = Run(dotnetRoot, request, TimeSpan.FromSeconds(20),
            inputRoot => File.Copy(source.FullName, Path.Combine(inputRoot, stagedName)),
            removed => cleanupConfirmed = removed);
        return response with { TemporaryArtifactsRemoved = cleanupConfirmed };
    }

    internal static Program.WorkerResponse NativeEditorBenchmark(string dotnetRoot,
        string executablePath, string fixturePath, string? captureExportDirectory = null)
    {
        const string stagedName = "AstroEngine.EditorBenchmark.exe";
        var executable = new FileInfo(executablePath);
        var fixture = new FileInfo(fixturePath);
        if (!OperatingSystem.IsWindows() || !StringComparer.OrdinalIgnoreCase.Equals(executable.Name, "astro_editor.exe")
            || !executable.Exists || (executable.Attributes & FileAttributes.ReparsePoint) != 0
            || executable.Length is <= 0 or > 128L * 1024 * 1024
            || !StringComparer.OrdinalIgnoreCase.Equals(fixture.Name, "triangle.gltf")
            || !fixture.Exists || (fixture.Attributes & FileAttributes.ReparsePoint) != 0
            || fixture.Length is <= 0 or > 1024 * 1024)
            return Program.WorkerResponse.Error("Fixed Editor benchmark executable or fixture is invalid.");
        var sourceShaderDirectory = Path.Combine(executable.DirectoryName!, "shaders");
        if (!Directory.Exists(sourceShaderDirectory)
            || (File.GetAttributes(sourceShaderDirectory) & FileAttributes.ReparsePoint) != 0)
            return Program.WorkerResponse.Error("Editor benchmark shader directory is missing or linked.");

        string? normalizedCaptureExportDirectory = null;
        if (captureExportDirectory is not null)
        {
            try
            {
                normalizedCaptureExportDirectory = ValidateCaptureExportDirectory(captureExportDirectory);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException)
            {
                return Program.WorkerResponse.Error("Benchmark capture export directory is invalid: " + ex.Message);
            }
        }

        var request = new WorkerRequest(1, "native-editor-benchmark", NativeProcessFile: stagedName);
        var cleanupConfirmed = false;
        var response = Run(dotnetRoot, request, TimeSpan.FromSeconds(60), inputRoot =>
        {
            var stagedEditorDirectory = Path.Combine(inputRoot, "editor");
            Directory.CreateDirectory(stagedEditorDirectory);
            File.Copy(executable.FullName, Path.Combine(stagedEditorDirectory, stagedName));
            CopyBoundedShaderTree(sourceShaderDirectory, Path.Combine(stagedEditorDirectory, "shaders"));
            var stagedFixture = Path.Combine(inputRoot, "fixture", "Assets", "Models");
            Directory.CreateDirectory(stagedFixture);
            File.Copy(fixture.FullName, Path.Combine(stagedFixture, "triangle.gltf"));
        }, removed => cleanupConfirmed = removed,
            responseValidated: normalizedCaptureExportDirectory is null ? null
                : (outputRoot, validatedResponse) => ExportNativeEditorBenchmarkCaptures(
                    outputRoot, normalizedCaptureExportDirectory, validatedResponse));
        return response with { TemporaryArtifactsRemoved = cleanupConfirmed };
    }

    private static string ValidateCaptureExportDirectory(string path)
    {
        var fullPath = Path.GetFullPath(path);
        var root = Path.GetPathRoot(fullPath) ?? throw new IOException("Export path has no volume root.");
        var current = root;
        foreach (var component in Path.GetRelativePath(root, fullPath)
            .Split(Path.DirectorySeparatorChar, StringSplitOptions.RemoveEmptyEntries))
        {
            current = Path.Combine(current, component);
            if (!Directory.Exists(current))
                throw new IOException("Export directory must already exist and be empty.");
            if ((File.GetAttributes(current) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("Export directory cannot contain a link or junction.");
        }

        if (Directory.EnumerateFileSystemEntries(fullPath).Any())
            throw new IOException("Export directory must already exist and be empty.");
        return fullPath;
    }

    private static void ExportNativeEditorBenchmarkCaptures(string outputRoot, string destination,
        Program.WorkerResponse response)
    {
        string[] expectedScenes = ["mesh-grid-1", "mesh-grid-100", "mesh-grid-500", "mesh-grid-1000"];
        var benchmark = response.NativeEditorBenchmark;
        if (response.Status != "ok" || benchmark is null || !benchmark.AppContainer || !benchmark.Job
            || benchmark.Captures is null || benchmark.Captures.Count != expectedScenes.Length)
            throw new InvalidDataException("Only a validated AppContainer and Job benchmark may export captures.");

        var sourceDirectory = Path.Combine(outputRoot, "captures");
        if (!Directory.Exists(sourceDirectory)
            || (File.GetAttributes(sourceDirectory) & FileAttributes.ReparsePoint) != 0)
            throw new InvalidDataException("The validated benchmark capture directory is missing or linked.");
        var sourcePaths = new List<(string Source, string Destination)>();
        for (var index = 0; index < expectedScenes.Length; index++)
        {
            var capture = benchmark.Captures[index];
            if (!StringComparer.Ordinal.Equals(capture.SceneId, expectedScenes[index])
                || capture.Width == 0 || capture.Height == 0
                || !System.Text.RegularExpressions.Regex.IsMatch(capture.PixelSha256, "^[0-9a-f]{64}$"))
                throw new InvalidDataException("Validated benchmark capture metadata is incomplete or out of order.");
            var source = Path.Combine(sourceDirectory, expectedScenes[index] + ".tga");
            var info = new FileInfo(source);
            if (!info.Exists || (info.Attributes & FileAttributes.ReparsePoint) != 0
                || info.Length is < 18 or > 64L * 1024 * 1024)
                throw new InvalidDataException("A validated benchmark capture is missing or out of bounds.");
            var bytes = File.ReadAllBytes(source);
            var width = BitConverter.ToUInt16(bytes, 12);
            var height = BitConverter.ToUInt16(bytes, 14);
            var bytesPerPixel = bytes[16] / 8;
            var pixelLength = (long)width * height * bytesPerPixel;
            var pixelHash = Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(bytes.AsSpan(18)))
                .ToLowerInvariant();
            if (bytes[0] != 0 || bytes[1] != 0 || bytes[2] != 2 || width != capture.Width
                || height != capture.Height || width == 0 || height == 0 || width > 8192 || height > 8192
                || bytes[16] is not (24 or 32) || (bytes[17] & 0xc0) != 0
                || 18L + pixelLength != bytes.LongLength
                || !StringComparer.Ordinal.Equals(pixelHash, capture.PixelSha256))
                throw new InvalidDataException("Benchmark capture bytes do not match their validated pixel metadata.");
            sourcePaths.Add((source, Path.Combine(destination, expectedScenes[index] + ".tga")));
        }
        if (Directory.EnumerateFileSystemEntries(sourceDirectory).Count() != expectedScenes.Length
            || Directory.EnumerateFiles(sourceDirectory, "*", SearchOption.AllDirectories).Count() != expectedScenes.Length
            || Directory.EnumerateDirectories(sourceDirectory, "*", SearchOption.AllDirectories).Any())
            throw new InvalidDataException("The validated benchmark capture directory contains unexpected outputs.");

        var created = new List<string>(sourcePaths.Count);
        try
        {
            foreach (var (source, target) in sourcePaths)
            {
                using var input = new FileStream(source, FileMode.Open, FileAccess.Read, FileShare.Read);
                using var output = new FileStream(target, FileMode.CreateNew, FileAccess.Write, FileShare.None,
                    64 * 1024, FileOptions.WriteThrough);
                created.Add(target);
                input.CopyTo(output);
                output.Flush(flushToDisk: true);
            }
        }
        catch
        {
            foreach (var path in created)
            {
                try { File.Delete(path); } catch { }
            }
            throw;
        }
    }

    private static void CopyBoundedShaderTree(string source, string destination)
    {
        const int maxFiles = 128;
        const long maxBytes = 64L * 1024 * 1024;
        var pending = new Stack<(string Source, string Destination)>();
        pending.Push((source, destination));
        var fileCount = 0;
        long totalBytes = 0;
        while (pending.TryPop(out var directory))
        {
            var directoryInfo = new DirectoryInfo(directory.Source);
            if (!directoryInfo.Exists || (directoryInfo.Attributes & FileAttributes.ReparsePoint) != 0)
                throw new InvalidDataException("Editor shader tree contains a missing or linked directory.");
            Directory.CreateDirectory(directory.Destination);
            foreach (var childDirectory in Directory.EnumerateDirectories(directory.Source))
            {
                var info = new DirectoryInfo(childDirectory);
                if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
                    throw new InvalidDataException("Editor shader tree contains a linked directory.");
                pending.Push((childDirectory, Path.Combine(directory.Destination, info.Name)));
            }
            foreach (var childFile in Directory.EnumerateFiles(directory.Source))
            {
                var info = new FileInfo(childFile);
                if ((info.Attributes & FileAttributes.ReparsePoint) != 0
                    || !StringComparer.OrdinalIgnoreCase.Equals(info.Extension, ".bin")
                    || ++fileCount > maxFiles || info.Length < 0 || totalBytes > maxBytes - info.Length)
                    throw new InvalidDataException("Editor shader tree exceeds its fixed binary-file policy.");
                totalBytes += info.Length;
                File.Copy(info.FullName, Path.Combine(directory.Destination, info.Name));
            }
        }
        if (fileCount == 0)
            throw new InvalidDataException("Editor shader tree is empty.");
    }

    private static Program.WorkerResponse Run(string dotnetRoot, WorkerRequest request, TimeSpan timeout,
        Action<string>? stageInput, Action<bool>? cleanupResult = null, Action<bool>? graphicsHangMarkerResult = null,
        Action<string, Program.WorkerResponse>? responseValidated = null)
    {
        if (!OperatingSystem.IsWindows() || !Environment.Is64BitProcess)
            return Program.WorkerResponse.Error("The metadata validator requires Windows x64.");
        dotnetRoot = Path.GetFullPath(dotnetRoot);
        var runtimeSource = SelectRuntime(dotnetRoot);
        if (runtimeSource is null)
            return Program.WorkerResponse.Error("A local .NET runtime was not found under the supplied dotnet root.");

        var baseDirectory = AppContext.BaseDirectory;
        var workerExe = Path.Combine(baseDirectory, "AstroEngine.CSharpMetadataValidator.exe");
        if (!File.Exists(workerExe))
            return Program.WorkerResponse.Error("The metadata-validator apphost is missing.");

        var tempRoot = Path.Combine(Path.GetTempPath(), "astro-metadata-validator-" + Guid.NewGuid().ToString("N"));
        var inputRoot = Path.Combine(tempRoot, "input");
        var outputRoot = Path.Combine(tempRoot, "output");
        var stagedWorker = Path.Combine(tempRoot, "worker");
        var stagedDotnetRoot = Path.Combine(tempRoot, "runtime");
        var profileName = "AstroEngine.MetadataValidator." + Guid.NewGuid().ToString("N");
        IntPtr appContainerSid = IntPtr.Zero;
        IntPtr job = IntPtr.Zero;
        IntPtr jobCompletionPort = IntPtr.Zero;
        NativeMethods.ProcessInformation process = default;
        var profileCreated = false;
        var timedOut = false;
        try
        {
            Directory.CreateDirectory(inputRoot);
            Directory.CreateDirectory(outputRoot);
            Directory.CreateDirectory(stagedWorker);
            Directory.CreateDirectory(stagedDotnetRoot);
            CopyWorkerFiles(baseDirectory, stagedWorker);
            CopyRuntime(runtimeSource.Value, dotnetRoot, stagedDotnetRoot);
            stageInput?.Invoke(inputRoot);
            var requestPath = Path.Combine(inputRoot, "request.json");
            File.WriteAllBytes(requestPath, JsonSerializer.SerializeToUtf8Bytes(request, Program.JsonOptions));

            var hr = NativeMethods.CreateAppContainerProfile(profileName, "AstroEngine metadata validator",
                "Temporary, no-capability profile for metadata-only inspection.", IntPtr.Zero, 0, out appContainerSid);
            if (hr < 0)
                Marshal.ThrowExceptionForHR(hr);
            profileCreated = true;
            var appContainerIdentity = new SecurityIdentifier(appContainerSid);
            GrantAppContainerAccess(tempRoot, inputRoot, outputRoot, appContainerIdentity);

            var stagedDotnetExe = Path.Combine(stagedDotnetRoot, "dotnet.exe");
            var stagedWorkerDll = Path.Combine(stagedWorker, "AstroEngine.CSharpMetadataValidator.dll");
            var stagedRuntimeConfig = Path.Combine(stagedWorker, "AstroEngine.CSharpMetadataValidator.runtimeconfig.json");
            var stagedDeps = Path.Combine(stagedWorker, "AstroEngine.CSharpMetadataValidator.deps.json");
            var commandLine = new System.Text.StringBuilder(Quote(stagedDotnetExe) + " exec --runtimeconfig " + Quote(stagedRuntimeConfig)
                + " --depsfile " + Quote(stagedDeps) + " " + Quote(stagedWorkerDll) + " --worker " + Quote(inputRoot) + " " + Quote(outputRoot));
            var env = CreateEnvironment(stagedDotnetRoot, outputRoot);
            var envChars = env.ToCharArray();
            var envPtr = Marshal.AllocHGlobal(checked(envChars.Length * sizeof(char)));
            Marshal.Copy(envChars, 0, envPtr, envChars.Length);
            try
            {
                LaunchInAppContainer(stagedDotnetExe, commandLine, envPtr, stagedDotnetRoot, appContainerSid,
                    out process, out job, out jobCompletionPort);
            }
            finally { Marshal.FreeHGlobal(envPtr); }

            var wait = NativeMethods.WaitForSingleObject(process.hProcess, (uint)Math.Clamp(timeout.TotalMilliseconds, 100, 60_000));
            if (wait == NativeMethods.WAIT_TIMEOUT)
            {
                timedOut = true;
                NativeMethods.TerminateJobObject(job, 124);
                NativeMethods.WaitForSingleObject(process.hProcess, 2000);
            }
            else if (wait != NativeMethods.WAIT_OBJECT_0)
            {
                return Program.WorkerResponse.Error("WaitForSingleObject failed: " + Marshal.GetLastWin32Error());
            }

            if (timedOut)
                return Program.WorkerResponse.Error("Metadata worker exceeded its time limit and was terminated.");
            var responsePath = Path.Combine(outputRoot, "response.json");
            var responseBytes = ReadBoundedResponse(responsePath);
            if (responseBytes is null)
                return Program.WorkerResponse.Error("Metadata worker did not produce a bounded response.");
            var response = JsonSerializer.Deserialize<Program.WorkerResponse>(responseBytes, Program.JsonOptions);
            if (response is null || response.SchemaVersion != 1)
                return Program.WorkerResponse.Error("Metadata worker returned an invalid response schema.");
            NativeMethods.GetExitCodeProcess(process.hProcess, out var exitCode);
            var validatedResponse = exitCode == 0 ? response : response.Status == "ok"
                ? Program.WorkerResponse.Error("Metadata worker exited with code " + exitCode + ".")
                : response;
            if (validatedResponse.Status == "ok" && request.Operation == "native-process-probe")
            {
                if (validatedResponse.NativeProcessProbe is not { } nativeProbe)
                    return Program.WorkerResponse.Error("Native process probe omitted its bounded result.");
                var jobLimits = new NativeMethods.ExtendedLimitInformation();
                if (!NativeMethods.QueryInformationJobObject(job, NativeMethods.JobObjectExtendedLimitInformation,
                        ref jobLimits, (uint)Marshal.SizeOf<NativeMethods.ExtendedLimitInformation>(), out _))
                    return Program.WorkerResponse.Error("Could not read the native process probe Job Object peak usage: "
                        + Marshal.GetLastWin32Error());
                validatedResponse = validatedResponse with
                {
                    NativeProcessProbe = nativeProbe with
                    {
                        RequiredJobLimitsVerified = HasRequiredJobLimits(jobLimits),
                        ConfiguredProcessMemoryLimitBytes = jobLimits.ProcessMemoryLimit.ToUInt64(),
                        ConfiguredActiveProcessLimit = jobLimits.BasicLimitInformation.ActiveProcessLimit,
                        JobMemoryLimitNotificationObserved = ReadJobMemoryLimitNotification(jobCompletionPort),
                        ConfiguredJobMemoryLimitBytes = (jobLimits.BasicLimitInformation.LimitFlags
                            & NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY) != 0
                            ? jobLimits.JobMemoryLimit.ToUInt64() : 0,
                        PeakJobCommitBytes = jobLimits.PeakJobMemoryUsed.ToUInt64()
                    }
                };
            }
            if (validatedResponse.Status == "ok") responseValidated?.Invoke(outputRoot, validatedResponse);
            return validatedResponse;
        }
        catch (Exception ex)
        {
            return Program.WorkerResponse.Error(ex.GetType().Name + ": " + ex.Message);
        }
        finally
        {
            if (jobCompletionPort != IntPtr.Zero)
            {
                NativeMethods.CloseHandle(jobCompletionPort);
                jobCompletionPort = IntPtr.Zero;
            }
            if (job != IntPtr.Zero)
            {
                NativeMethods.CloseHandle(job); // KILL_ON_JOB_CLOSE is a final containment guard.
                job = IntPtr.Zero;
            }
            if (process.hThread != IntPtr.Zero) NativeMethods.CloseHandle(process.hThread);
            if (process.hProcess != IntPtr.Zero) NativeMethods.CloseHandle(process.hProcess);
            if (appContainerSid != IntPtr.Zero) NativeMethods.FreeSid(appContainerSid);
            try
            {
                var markerPath = Path.Combine(outputRoot, "graphics-timeout-entered.marker");
                var markerVerified = File.Exists(markerPath)
                    && StringComparer.Ordinal.Equals(File.ReadAllText(markerPath, Encoding.ASCII), "bgfx-initialized");
                graphicsHangMarkerResult?.Invoke(markerVerified);
            }
            catch { }
            var temporaryArtifactsRemoved = false;
            try
            {
                if (Directory.Exists(tempRoot)) Directory.Delete(tempRoot, recursive: true);
                temporaryArtifactsRemoved = !Directory.Exists(tempRoot);
            }
            catch { }
            cleanupResult?.Invoke(temporaryArtifactsRemoved);
            if (profileCreated)
            {
                var deleteHr = NativeMethods.DeleteAppContainerProfile(profileName);
                if (deleteHr < 0)
                    Console.Error.WriteLine("metadata-validator: temporary AppContainer profile cleanup failed: 0x" + deleteHr.ToString("X8"));
            }
        }
    }

    private static void LaunchInAppContainer(string exe, System.Text.StringBuilder commandLine, IntPtr environment,
        string workingDirectory, IntPtr sid, out NativeMethods.ProcessInformation process, out IntPtr job,
        out IntPtr completionPort)
    {
        process = default;
        job = IntPtr.Zero;
        completionPort = IntPtr.Zero;
        var ownership = new WorkerLaunchOwnership();
        var size = IntPtr.Zero;
        NativeMethods.InitializeProcThreadAttributeList(IntPtr.Zero, 1, 0, ref size);
        if (size == IntPtr.Zero) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Attribute-list sizing failed.");
        var list = Marshal.AllocHGlobal(size);
        var capsPtr = IntPtr.Zero;
        var attributeListInitialized = false;
        try
        {
            if (!NativeMethods.InitializeProcThreadAttributeList(list, 1, 0, ref size))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Attribute-list initialization failed.");
            attributeListInitialized = true;
            var caps = new NativeMethods.SecurityCapabilities { AppContainerSid = sid, Capabilities = IntPtr.Zero, CapabilityCount = 0, Reserved = 0 };
            capsPtr = Marshal.AllocHGlobal(Marshal.SizeOf<NativeMethods.SecurityCapabilities>());
            Marshal.StructureToPtr(caps, capsPtr, false);
            if (!NativeMethods.UpdateProcThreadAttribute(list, 0, (IntPtr)NativeMethods.PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES,
                capsPtr, (IntPtr)Marshal.SizeOf<NativeMethods.SecurityCapabilities>(), IntPtr.Zero, IntPtr.Zero))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Security-capabilities attribute failed.");

            var startup = new NativeMethods.StartupInfoEx
            {
                StartupInfo = new NativeMethods.StartupInfo { cb = (uint)Marshal.SizeOf<NativeMethods.StartupInfoEx>(), dwFlags = 0 },
                lpAttributeList = list
            };
            if (!NativeMethods.CreateProcessW(exe, commandLine, IntPtr.Zero, IntPtr.Zero, false,
                NativeMethods.EXTENDED_STARTUPINFO_PRESENT | NativeMethods.CREATE_SUSPENDED | NativeMethods.CREATE_NO_WINDOW | NativeMethods.CREATE_UNICODE_ENVIRONMENT,
                environment, workingDirectory, ref startup, out ownership.Process))
            {
                var error = Marshal.GetLastWin32Error();
                throw new System.ComponentModel.Win32Exception(error, "AppContainer worker creation failed (" + error + "): "
                    + new System.ComponentModel.Win32Exception(error).Message);
            }

            ownership.Job = NativeMethods.CreateJobObjectW(IntPtr.Zero, null);
            if (ownership.Job == IntPtr.Zero) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Job Object creation failed.");
            var limits = new NativeMethods.ExtendedLimitInformation
            {
                BasicLimitInformation = new NativeMethods.BasicLimitInformation
                {
                    LimitFlags = NativeMethods.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
                        | NativeMethods.JOB_OBJECT_LIMIT_PROCESS_MEMORY
                        | NativeMethods.JOB_OBJECT_LIMIT_ACTIVE_PROCESS
                        | NativeMethods.JOB_OBJECT_LIMIT_JOB_MEMORY,
                    ActiveProcessLimit = ActiveProcessLimit
                },
                ProcessMemoryLimit = (UIntPtr)ProcessMemoryLimitBytes,
                JobMemoryLimit = (UIntPtr)JobMemoryLimitBytes
            };
            if (!NativeMethods.SetInformationJobObject(ownership.Job, NativeMethods.JobObjectExtendedLimitInformation, ref limits,
                (uint)Marshal.SizeOf<NativeMethods.ExtendedLimitInformation>()))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Job Object limits failed.");
            var actualLimits = new NativeMethods.ExtendedLimitInformation();
            if (!NativeMethods.QueryInformationJobObject(ownership.Job, NativeMethods.JobObjectExtendedLimitInformation,
                    ref actualLimits, (uint)Marshal.SizeOf<NativeMethods.ExtendedLimitInformation>(), out _))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(),
                    "Job Object limits could not be read back before worker launch.");
            StartWorkerAfterPolicyVerified(actualLimits,
                () =>
                {
                    ownership.CompletionPort = NativeMethods.CreateIoCompletionPort(new IntPtr(-1), IntPtr.Zero, UIntPtr.Zero, 1);
                    if (ownership.CompletionPort == IntPtr.Zero)
                        throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Job Object completion port creation failed.");
                    var completionAssociation = new NativeMethods.AssociateCompletionPortInformation
                    {
                        CompletionKey = (IntPtr)1,
                        CompletionPort = ownership.CompletionPort
                    };
                    if (!NativeMethods.SetInformationJobObject(ownership.Job,
                            NativeMethods.JobObjectAssociateCompletionPortInformation, ref completionAssociation,
                            (uint)Marshal.SizeOf<NativeMethods.AssociateCompletionPortInformation>()))
                        throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Job Object completion port association failed.");
                },
                () =>
                {
                    if (!NativeMethods.AssignProcessToJobObject(ownership.Job, ownership.Process.hProcess))
                        throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Worker could not be assigned to its Job Object.");
                },
                () =>
                {
                    if (NativeMethods.ResumeThread(ownership.Process.hThread) == uint.MaxValue)
                        throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "Worker thread could not be resumed.");
                },
                () => ReportWorkerLaunchCleanupFailures(CleanupFailedWorkerLaunch(ownership,
                    TerminateJobForCleanup, TerminateProcessForCleanup, CloseHandleForCleanup)));
            process = ownership.Process;
            job = ownership.Job;
            completionPort = ownership.CompletionPort;
        }
        catch
        {
            ReportWorkerLaunchCleanupFailures(CleanupFailedWorkerLaunch(ownership,
                TerminateJobForCleanup, TerminateProcessForCleanup, CloseHandleForCleanup));
            process = default;
            job = IntPtr.Zero;
            completionPort = IntPtr.Zero;
            throw;
        }
        finally
        {
            if (capsPtr != IntPtr.Zero) Marshal.FreeHGlobal(capsPtr);
            if (attributeListInitialized) NativeMethods.DeleteProcThreadAttributeList(list);
            Marshal.FreeHGlobal(list);
        }
    }

    private static void TerminateJobForCleanup(IntPtr handle)
    {
        if (!NativeMethods.TerminateJobObject(handle, 1))
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "TerminateJobObject failed during worker launch cleanup.");
    }

    private static void TerminateProcessForCleanup(IntPtr handle)
    {
        if (!NativeMethods.TerminateProcess(handle, 1))
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "TerminateProcess failed during worker launch cleanup.");
    }

    private static void CloseHandleForCleanup(IntPtr handle)
    {
        if (!NativeMethods.CloseHandle(handle))
            throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "CloseHandle failed during worker launch cleanup.");
    }

    private static void ReportWorkerLaunchCleanupFailures(IReadOnlyList<string> failures)
    {
        foreach (var failure in failures)
        {
            try { Console.Error.WriteLine("metadata-validator: worker launch cleanup failure: " + failure); }
            catch { }
        }
    }

    private static bool ReadJobMemoryLimitNotification(IntPtr completionPort)
    {
        if (completionPort == IntPtr.Zero) return false;
        var deadline = Environment.TickCount64 + 1000;
        while (Environment.TickCount64 < deadline)
        {
            var remaining = (uint)Math.Clamp(deadline - Environment.TickCount64, 1, 100);
            if (!NativeMethods.GetQueuedCompletionStatus(completionPort, out var bytesTransferred, out var key,
                    out var overlapped, remaining))
            {
                if (Marshal.GetLastWin32Error() == NativeMethods.WAIT_TIMEOUT) return false;
                return false;
            }
            if (key == (UIntPtr)1
                && bytesTransferred == NativeMethods.JOB_OBJECT_MSG_JOB_MEMORY_LIMIT)
                return true;
        }
        return false;
    }

    private static void GrantAppContainerAccess(string root, string input, string output, SecurityIdentifier sid)
    {
        AddRule(new DirectoryInfo(root), sid, FileSystemRights.ReadAndExecute, InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit);
        AddRule(new DirectoryInfo(input), sid, FileSystemRights.ReadAndExecute, InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit);
        AddRule(new DirectoryInfo(output), sid, FileSystemRights.Modify | FileSystemRights.ReadAndExecute, InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit);
        foreach (var directory in Directory.EnumerateDirectories(root, "*", SearchOption.AllDirectories))
            AddRule(new DirectoryInfo(directory), sid, FileSystemRights.ReadAndExecute, InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit);
        foreach (var file in Directory.EnumerateFiles(root, "*", SearchOption.AllDirectories))
        {
            var rights = file.StartsWith(output + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase)
                ? FileSystemRights.Modify | FileSystemRights.ReadAndExecute : FileSystemRights.ReadAndExecute;
            AddRule(new FileInfo(file), sid, rights, InheritanceFlags.None);
        }
    }

    private static void AddRule(DirectoryInfo directory, SecurityIdentifier sid, FileSystemRights rights, InheritanceFlags inheritance)
    {
        var acl = directory.GetAccessControl(AccessControlSections.Access);
        acl.AddAccessRule(new FileSystemAccessRule(sid, rights, inheritance, PropagationFlags.None, AccessControlType.Allow));
        directory.SetAccessControl(acl);
    }

    private static void AddRule(FileInfo file, SecurityIdentifier sid, FileSystemRights rights, InheritanceFlags inheritance)
    {
        var acl = file.GetAccessControl(AccessControlSections.Access);
        acl.AddAccessRule(new FileSystemAccessRule(sid, rights, inheritance, PropagationFlags.None, AccessControlType.Allow));
        file.SetAccessControl(acl);
    }

    private static (string Fx, string Shared)? SelectRuntime(string root)
    {
        var fxRoot = Path.Combine(root, "host", "fxr");
        var sharedRoot = Path.Combine(root, "shared", "Microsoft.NETCore.App");
        var fx = Directory.Exists(fxRoot) ? Directory.GetDirectories(fxRoot).OrderByDescending(Path.GetFileName, VersionComparer.Instance).FirstOrDefault() : null;
        var shared = Directory.Exists(sharedRoot) ? Directory.GetDirectories(sharedRoot).OrderByDescending(Path.GetFileName, VersionComparer.Instance).FirstOrDefault() : null;
        return fx is null || shared is null ? null : (fx, shared);
    }

    private static void CopyWorkerFiles(string source, string destination)
    {
        foreach (var name in new[] { "AstroEngine.CSharpMetadataValidator.exe", "AstroEngine.CSharpMetadataValidator.dll",
                     "AstroEngine.CSharpMetadataValidator.deps.json", "AstroEngine.CSharpMetadataValidator.runtimeconfig.json" })
        {
            var path = Path.Combine(source, name);
            if (File.Exists(path)) File.Copy(path, Path.Combine(destination, name));
        }
    }

    private static void CopyRuntime((string Fx, string Shared) source, string dotnetRoot, string destination)
    {
        var dotnet = Path.Combine(dotnetRoot, "dotnet.exe");
        if (!File.Exists(dotnet)) throw new FileNotFoundException("Local dotnet.exe is missing.", dotnet);
        File.Copy(dotnet, Path.Combine(destination, "dotnet.exe"));
        CopyDirectory(source.Fx, Path.Combine(destination, "host", "fxr", Path.GetFileName(source.Fx)));
        CopyDirectory(source.Shared, Path.Combine(destination, "shared", "Microsoft.NETCore.App", Path.GetFileName(source.Shared)));
    }

    private static void CopyDirectory(string source, string destination)
    {
        Directory.CreateDirectory(destination);
        foreach (var file in Directory.EnumerateFiles(source))
            File.Copy(file, Path.Combine(destination, Path.GetFileName(file)));
        foreach (var directory in Directory.EnumerateDirectories(source))
            CopyDirectory(directory, Path.Combine(destination, Path.GetFileName(directory)));
    }

    internal static byte[]? ReadBoundedResponse(string path, int maxBytes = 32 * 1024)
    {
        try
        {
            using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.None, 4096, FileOptions.SequentialScan);
            if (stream.Length is <= 0 || stream.Length > maxBytes)
                return null;
            var bytes = new byte[(int)stream.Length];
            var offset = 0;
            while (offset < bytes.Length)
            {
                var read = stream.Read(bytes, offset, bytes.Length - offset);
                if (read == 0)
                    return null;
                offset += read;
            }
            return stream.ReadByte() == -1 ? bytes : null;
        }
        catch (IOException) { return null; }
        catch (UnauthorizedAccessException) { return null; }
    }

    private static string CreateEnvironment(string dotnetRoot, string tempDirectory)
    {
        var windows = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            ["=" + Path.GetPathRoot(Environment.CurrentDirectory)!.TrimEnd(Path.DirectorySeparatorChar)] = Environment.CurrentDirectory,
            ["SystemRoot"] = windows,
            ["SystemDrive"] = Path.GetPathRoot(windows)!.TrimEnd(Path.DirectorySeparatorChar),
            ["WINDIR"] = windows,
            ["USERPROFILE"] = tempDirectory,
            ["APPDATA"] = tempDirectory,
            ["LOCALAPPDATA"] = tempDirectory,
            ["ProgramData"] = tempDirectory,
            ["USERNAME"] = "AstroEngineWorker",
            ["HOMEDRIVE"] = Path.GetPathRoot(tempDirectory)!,
            ["HOMEPATH"] = tempDirectory.Substring(Path.GetPathRoot(tempDirectory)!.Length - 1),
            ["ASTRO_WORKER_PROFILE_ROOT"] = tempDirectory,
            ["PATH"] = dotnetRoot + Path.PathSeparator + Path.Combine(windows, "System32"),
            ["TEMP"] = tempDirectory,
            ["TMP"] = tempDirectory,
            ["DOTNET_ROOT"] = dotnetRoot,
            ["DOTNET_ROOT_X64"] = dotnetRoot,
            ["DOTNET_MULTILEVEL_LOOKUP"] = "0",
            ["DOTNET_ROLL_FORWARD"] = "LatestPatch",
            ["DOTNET_NOLOGO"] = "1",
            ["DOTNET_CLI_TELEMETRY_OPTOUT"] = "1"
        };
        return string.Join('\0', values.OrderBy(item => item.Key, StringComparer.OrdinalIgnoreCase).Select(item => item.Key + "=" + item.Value)) + "\0\0";
    }

    private static string Quote(string value)
    {
        var result = new System.Text.StringBuilder(value.Length + 2).Append('"');
        var slashes = 0;
        foreach (var character in value)
        {
            if (character == '\\') { slashes++; continue; }
            if (character == '"')
            {
                result.Append('\\', slashes * 2 + 1).Append('"');
                slashes = 0;
                continue;
            }
            result.Append('\\', slashes).Append(character);
            slashes = 0;
        }
        result.Append('\\', slashes * 2).Append('"');
        return result.ToString();
    }

    private sealed class VersionComparer : IComparer<string?>
    {
        internal static readonly VersionComparer Instance = new();
        public int Compare(string? x, string? y)
        {
            var hasX = Version.TryParse(x, out var vx);
            var hasY = Version.TryParse(y, out var vy);
            if (hasX && hasY) return vx!.CompareTo(vy);
            return StringComparer.Ordinal.Compare(x, y);
        }
    }
}
