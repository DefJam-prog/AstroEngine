#include "CSharpSandboxGameTest.hpp"

#include "CSharpPlayApproval.hpp"
#include "astro/scene/SceneFile.hpp"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace astro::editor
{
namespace
{
core::Error sandboxError(const core::ErrorCode code, std::string message)
{
    if (message.size() > ai::maxGameTestSuiteDiagnosticBytes)
    {
        message.resize(ai::maxGameTestSuiteDiagnosticBytes - 16);
        message += " [truncated]";
    }
    return {code, std::move(message)};
}

std::wstring quoteArgument(const std::wstring_view argument)
{
    std::wstring result{L"\""};
    std::size_t slashes = 0;
    for (const wchar_t value : argument)
    {
        if (value == L'\\') { ++slashes; continue; }
        if (value == L'"')
        {
            result.append(slashes * 2 + 1, L'\\');
            result.push_back(L'"');
            slashes = 0;
            continue;
        }
        result.append(slashes, L'\\');
        slashes = 0;
        result.push_back(value);
    }
    result.append(slashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}

struct TemporaryDirectory final
{
    std::filesystem::path path;
    TemporaryDirectory() = default;
    explicit TemporaryDirectory(std::filesystem::path value) : path(std::move(value)) {}
    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;
    TemporaryDirectory(TemporaryDirectory&& other) noexcept : path(std::move(other.path)) { other.path.clear(); }
    TemporaryDirectory& operator=(TemporaryDirectory&& other) noexcept
    {
        if (this != &other) { path = std::move(other.path); other.path.clear(); }
        return *this;
    }
    ~TemporaryDirectory()
    {
        if (path.empty()) return;
        std::error_code error;
        const auto temp = std::filesystem::canonical(std::filesystem::temp_directory_path(), error);
        if (error) return;
        const auto own = std::filesystem::canonical(path, error);
        if (error || own.parent_path() != temp
            || !own.filename().wstring().starts_with(L"AstroEngine-CSharp-GameTest-")) return;
        std::filesystem::remove_all(own, error);
    }
};

core::Result<TemporaryDirectory> makeTemporaryDirectory()
{
    static std::atomic_uint64_t sequence{};
    std::error_code error;
    const auto temp = std::filesystem::temp_directory_path(error);
    if (error) return core::Result<TemporaryDirectory>::failure(sandboxError(
        core::ErrorCode::IoError, "Cannot resolve the operating-system temporary directory"));
    for (unsigned attempt = 0; attempt < 64; ++attempt)
    {
        const auto name = L"AstroEngine-CSharp-GameTest-" + std::to_wstring(GetCurrentProcessId())
            + L"-" + std::to_wstring(sequence.fetch_add(1, std::memory_order_relaxed));
        auto path = temp / name;
        if (std::filesystem::create_directory(path, error))
            return core::Result<TemporaryDirectory>::success(TemporaryDirectory{std::move(path)});
        if (error && error != std::errc::file_exists)
            return core::Result<TemporaryDirectory>::failure(sandboxError(core::ErrorCode::IoError,
                "Cannot create a private temporary directory for the C# game test"));
        error.clear();
    }
    return core::Result<TemporaryDirectory>::failure(sandboxError(core::ErrorCode::AlreadyExists,
        "Cannot reserve a unique C# game-test temporary directory"));
}

class JsonCursor final
{
public:
    explicit JsonCursor(std::string_view text) : text_(text) {}
    bool literal(const std::string_view value)
    {
        if (text_.substr(position_, value.size()) != value) return false;
        position_ += value.size();
        return true;
    }
    bool unsignedInteger(std::uint64_t& value)
    {
        const auto begin = position_;
        while (position_ < text_.size() && text_[position_] >= '0' && text_[position_] <= '9') ++position_;
        if (begin == position_) return false;
        const auto [end, status] = std::from_chars(text_.data() + begin, text_.data() + position_, value);
        return status == std::errc{} && end == text_.data() + position_;
    }
    bool finiteNumber(double& value)
    {
        const auto begin = position_;
        if (position_ < text_.size() && text_[position_] == '-') ++position_;
        if (position_ == text_.size() || text_[position_] < '0' || text_[position_] > '9') return false;
        if (text_[position_] == '0') ++position_;
        else while (position_ < text_.size() && text_[position_] >= '0' && text_[position_] <= '9') ++position_;
        if (position_ < text_.size() && text_[position_] == '.')
        {
            ++position_;
            const auto digits = position_;
            while (position_ < text_.size() && text_[position_] >= '0' && text_[position_] <= '9') ++position_;
            if (digits == position_) return false;
        }
        if (position_ < text_.size() && (text_[position_] == 'e' || text_[position_] == 'E'))
        {
            ++position_;
            if (position_ < text_.size() && (text_[position_] == '+' || text_[position_] == '-')) ++position_;
            const auto digits = position_;
            while (position_ < text_.size() && text_[position_] >= '0' && text_[position_] <= '9') ++position_;
            if (digits == position_) return false;
        }
        const auto [end, status] = std::from_chars(text_.data() + begin, text_.data() + position_, value,
            std::chars_format::general);
        return status == std::errc{} && end == text_.data() + position_ && std::isfinite(value);
    }
    bool hexString(std::string& value)
    {
        if (!literal("\"")) return false;
        std::string hex;
        while (position_ < text_.size() && text_[position_] != '"')
        {
            const char character = text_[position_++];
            if (!((character >= '0' && character <= '9') || (character >= 'a' && character <= 'f')
                || (character >= 'A' && character <= 'F')) || hex.size() >= 8192) return false;
            hex.push_back(character);
        }
        if (!literal("\"") || hex.size() % 2 != 0) return false;
        auto digit = [](const char character) -> unsigned {
            if (character >= '0' && character <= '9') return static_cast<unsigned>(character - '0');
            if (character >= 'a' && character <= 'f') return static_cast<unsigned>(character - 'a' + 10);
            return static_cast<unsigned>(character - 'A' + 10);
        };
        value.clear();
        value.reserve(hex.size() / 2);
        for (std::size_t index = 0; index < hex.size(); index += 2)
            value.push_back(static_cast<char>((digit(hex[index]) << 4) | digit(hex[index + 1])));
        return true;
    }
    [[nodiscard]] std::size_t position() const noexcept { return position_; }
private:
    std::string_view text_;
    std::size_t position_{};
};

core::Result<ai::CSharpGameTestExecution> parseSupervisorResult(const std::string_view output,
    const std::uint32_t expectedSteps)
{
    if (output.size() > 8192) return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(
        core::ErrorCode::ValidationError, "C# sandbox supervisor output exceeded 8 KiB"));
    auto jsonEnd = output.size();
    while (jsonEnd != 0 && (output[jsonEnd - 1] == '\r' || output[jsonEnd - 1] == '\n'
        || output[jsonEnd - 1] == ' ' || output[jsonEnd - 1] == '\t')) --jsonEnd;
    const auto json = output.substr(0, jsonEnd);
    const auto rootStatus = json.find("\"status\":\"ok\"");
    const auto marker = json.find("\"gameTest\":{");
    if (rootStatus == std::string_view::npos || marker == std::string_view::npos || rootStatus > marker)
        return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(core::ErrorCode::ValidationError,
            json.empty() ? "C# sandbox supervisor returned no result" : std::string(json)));
    JsonCursor cursor(json.substr(marker + std::string_view("\"gameTest\":").size()));
    std::uint64_t schema{}, steps{};
    ai::CSharpGameTestExecution result;
    if (!cursor.literal("{\"schemaVersion\":") || !cursor.unsignedInteger(schema) || schema != 1
        || !cursor.literal(",\"status\":\"ok\",\"steps\":") || !cursor.unsignedInteger(steps)
        || steps != expectedSteps || !cursor.literal(",\"appContainer\":true,\"job\":true,\"position\":["))
        return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(core::ErrorCode::ValidationError,
            "C# sandbox result schema or isolation flags are invalid"));
    result.appContainer = true;
    result.jobObject = true;
    for (std::size_t axis = 0; axis < result.position.size(); ++axis)
    {
        if (!cursor.finiteNumber(result.position[axis]))
            return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(core::ErrorCode::ValidationError,
                "C# sandbox returned a non-finite or invalid Transform value"));
        if (axis + 1 < result.position.size() && !cursor.literal(","))
            return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(core::ErrorCode::ParseError,
                "C# sandbox Transform array has an invalid shape"));
    }
    std::string log;
    if (!cursor.literal("],\"logUtf8Hex\":") || !cursor.hexString(log)
        || !cursor.literal("}") || !cursor.literal("}")
        || cursor.position() != json.size() - marker - std::string_view("\"gameTest\":").size())
        return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(core::ErrorCode::ParseError,
            "C# sandbox result contains unexpected fields or trailing data"));
    if (!log.empty()) result.log.push_back(std::move(log));
    return core::Result<ai::CSharpGameTestExecution>::success(result);
}
}

core::Result<ai::CSharpGameTestExecution> runCSharpGameTestInSandbox(
    const std::filesystem::path& dotnetRoot, const std::filesystem::path& validatorAssembly,
    const std::filesystem::path& nativeWorker, const assets::AssetRegistry& registry,
    const scene::Scene& sceneSnapshot, const ai::CSharpGameTestScenario& scenario,
    const std::stop_token cancellation)
{
    auto failure = [](const core::ErrorCode code, std::string message) {
        return core::Result<ai::CSharpGameTestExecution>::failure(sandboxError(code, std::move(message)));
    };
    if (cancellation.stop_requested()) return failure(core::ErrorCode::Cancelled, "C# sandbox test was cancelled");
    if (dotnetRoot.empty() || validatorAssembly.empty() || nativeWorker.empty())
        return failure(core::ErrorCode::InvalidState, "C# sandbox worker is not configured in this Editor build");
    std::error_code error;
    const auto dotnet = dotnetRoot / L"dotnet.exe";
    if (!std::filesystem::is_regular_file(dotnet, error) || error
        || !std::filesystem::is_regular_file(validatorAssembly, error) || error
        || !std::filesystem::is_regular_file(nativeWorker, error) || error)
        return failure(core::ErrorCode::NotFound, "C# sandbox runtime, validator, or worker executable is missing");

    const scene::EntityId entityId{scenario.entityId};
    if (!sceneSnapshot.find(entityId)) return failure(core::ErrorCode::NotFound,
        "C# game test entity is not present in the copied Scene");
    const auto* scriptReference = registry.findScript({scenario.scriptAssetId});
    if (!scriptReference) return failure(core::ErrorCode::NotFound,
        "C# game test Script AssetId is not registered in the project");
    bool attached = false;
    for (const auto& behavior : sceneSnapshot.scriptBehaviors(entityId))
        if (behavior.enabled && behavior.scriptAsset.value == scenario.scriptAssetId
            && behavior.managedTypeName == scriptReference->managedTypeName)
            attached = true;
    if (!attached) return failure(core::ErrorCode::ValidationError,
        "C# game test script must be enabled and attached to its selected entity");

    const auto approvedBuild = CSharpPlayApproval::capture(sceneSnapshot, {}, registry);
    if (!approvedBuild) return failure(approvedBuild.error().code,
        "C# gameplay test requires a fresh, registered project build: " + approvedBuild.error().message);
    const auto buildReport = registry.inspectScriptBuild();
    if (buildReport.freshness != assets::ScriptBuildFreshness::Current
        || buildReport.managedDependencies.size() > 16)
        return failure(core::ErrorCode::InvalidState,
            "C# gameplay test managed dependency list is stale or exceeds 16 files");
    const auto resolvedScript = registry.resolveScript({scenario.scriptAssetId});
    if (!resolvedScript) return failure(resolvedScript.error().code, resolvedScript.error().message);

    auto temp = makeTemporaryDirectory();
    if (!temp) return core::Result<ai::CSharpGameTestExecution>::failure(temp.error());
    const auto sceneFile = temp.value().path / L"scene.astro-scene";
    const auto saved = scene::saveSceneFile(sceneFile, sceneSnapshot);
    if (!saved) return failure(saved.error().code, "Could not stage a copy of the active Scene: " + saved.error().message);

    const auto& managedType = scriptReference->managedTypeName;
    const int managedTypeLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, managedType.data(),
        static_cast<int>(managedType.size()), nullptr, 0);
    if (managedTypeLength <= 0 || managedTypeLength > 2048)
        return failure(core::ErrorCode::ValidationError, "Registered managed type name is not valid bounded UTF-8");
    std::wstring managedTypeWide(static_cast<std::size_t>(managedTypeLength), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, managedType.data(),
            static_cast<int>(managedType.size()), managedTypeWide.data(), managedTypeLength) != managedTypeLength)
        return failure(core::ErrorCode::ValidationError, "Registered managed type name could not be converted from UTF-8");

    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readPipe = nullptr, writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &security, 0))
        return failure(core::ErrorCode::IoError, "Could not create bounded C# supervisor output pipe");
    if (!SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0))
    {
        CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not restrict inheritance of the C# supervisor output pipe");
    }
    HANDLE nullInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nullInput == INVALID_HANDLE_VALUE)
    {
        CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not create a null standard-input handle for the C# supervisor");
    }

    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job)
    {
        CloseHandle(nullInput); CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not create the Editor-side supervisor Job Object");
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
    {
        CloseHandle(job); CloseHandle(nullInput); CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not configure the Editor-side supervisor Job Object");
    }

    std::wstring command = quoteArgument(dotnet.wstring()) + L" " + quoteArgument(validatorAssembly.wstring())
        + L" game-test " + quoteArgument(dotnetRoot.wstring()) + L" " + quoteArgument(nativeWorker.wstring())
        + L" " + quoteArgument(resolvedScript.value().assemblyPath.wstring())
        + L" " + quoteArgument(resolvedScript.value().runtimeConfigPath.wstring())
        + L" " + quoteArgument(sceneFile.wstring()) + L" "
        + quoteArgument(managedTypeWide)
        + L" " + std::to_wstring(scenario.entityId) + L" " + std::to_wstring(scenario.fixedSteps)
        + L" " + std::to_wstring(buildReport.managedDependencies.size());
    for (const auto& dependency : buildReport.managedDependencies)
    {
        if (dependency.sha256.size() != 64)
            return failure(core::ErrorCode::ValidationError, "C# managed dependency hash is invalid");
        command += L" " + quoteArgument(dependency.path.wstring()) + L" "
            + quoteArgument(std::wstring(dependency.sha256.begin(), dependency.sha256.end()));
    }
    std::vector<wchar_t> commandLine(command.begin(), command.end());
    commandLine.push_back(L'\0');
    SIZE_T attributesBytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributesBytes);
    auto* attributes = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
        HeapAlloc(GetProcessHeap(), 0, attributesBytes));
    if (!attributes || !InitializeProcThreadAttributeList(attributes, 1, 0, &attributesBytes))
    {
        if (attributes) HeapFree(GetProcessHeap(), 0, attributes);
        CloseHandle(job); CloseHandle(nullInput); CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not initialize the C# supervisor's restricted handle list");
    }
    const std::array<HANDLE, 2> inheritedHandles{nullInput, writePipe};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
            const_cast<HANDLE*>(inheritedHandles.data()), sizeof(inheritedHandles), nullptr, nullptr))
    {
        DeleteProcThreadAttributeList(attributes); HeapFree(GetProcessHeap(), 0, attributes);
        CloseHandle(job); CloseHandle(nullInput); CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not restrict inherited handles for the C# supervisor");
    }
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = nullInput;
    startup.StartupInfo.hStdOutput = writePipe;
    startup.StartupInfo.hStdError = writePipe;
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(dotnet.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr,
            temp.value().path.c_str(), &startup.StartupInfo, &process))
    {
        DeleteProcThreadAttributeList(attributes); HeapFree(GetProcessHeap(), 0, attributes);
        CloseHandle(job); CloseHandle(nullInput); CloseHandle(readPipe); CloseHandle(writePipe);
        return failure(core::ErrorCode::IoError, "Could not start the local .NET C# sandbox supervisor");
    }
    DeleteProcThreadAttributeList(attributes); HeapFree(GetProcessHeap(), 0, attributes);
    CloseHandle(nullInput);
    CloseHandle(writePipe);
    if (!AssignProcessToJobObject(job, process.hProcess))
    {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 2000);
        CloseHandle(process.hThread); CloseHandle(process.hProcess);
        CloseHandle(job); CloseHandle(readPipe);
        return failure(core::ErrorCode::PermissionDenied,
            "Could not place the C# supervisor in a kill-on-close Job Object");
    }
    if (ResumeThread(process.hThread) == static_cast<DWORD>(-1))
    {
        TerminateJobObject(job, 1); WaitForSingleObject(process.hProcess, 2000);
        CloseHandle(process.hThread); CloseHandle(process.hProcess);
        CloseHandle(job); CloseHandle(readPipe);
        return failure(core::ErrorCode::IoError, "Could not resume the C# sandbox supervisor");
    }
    CloseHandle(process.hThread);

    std::string output;
    std::thread drain([&] {
        std::array<char, 1024> buffer{};
        DWORD read = 0;
        while (ReadFile(readPipe, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr) && read != 0)
        {
            const auto remaining = 8192 - std::min<std::size_t>(output.size(), 8192);
            if (remaining != 0) output.append(buffer.data(), std::min<std::size_t>(read, remaining));
        }
    });
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(35);
    bool cancelled = false, timedOut = false, waitFailed = false;
    for (;;)
    {
        const auto wait = WaitForSingleObject(process.hProcess, 50);
        if (wait == WAIT_OBJECT_0) break;
        if (wait != WAIT_TIMEOUT)
        {
            waitFailed = true;
            TerminateJobObject(job, 1);
            WaitForSingleObject(process.hProcess, 2000);
            break;
        }
        if (cancellation.stop_requested()) { cancelled = true; break; }
        if (std::chrono::steady_clock::now() >= deadline) { timedOut = true; break; }
    }
    if (cancelled || timedOut)
    {
        TerminateJobObject(job, cancelled ? 2 : 124);
        WaitForSingleObject(process.hProcess, 2000);
    }
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(job); // KILL_ON_JOB_CLOSE also terminates any remaining descendants.
    CloseHandle(process.hProcess);
    drain.join();
    CloseHandle(readPipe);
    if (cancelled) return failure(core::ErrorCode::Cancelled, "C# sandbox gameplay test was cancelled and its worker tree was terminated");
    if (timedOut) return failure(core::ErrorCode::InvalidState,
        "C# sandbox supervisor exceeded its 35-second wall-time limit");
    if (waitFailed) return failure(core::ErrorCode::IoError, "Waiting for the C# sandbox supervisor failed");
    if (output.find("\"status\":\"ok\"") == std::string::npos)
        return failure(core::ErrorCode::ValidationError, output.empty()
            ? "C# sandbox supervisor returned no result" : output);
    if (exitCode != 0) return failure(core::ErrorCode::ValidationError,
        "C# sandbox supervisor exited with a failure code despite reporting success");
    auto parsed = parseSupervisorResult(output, scenario.fixedSteps);
    if (!parsed) return parsed;
    return parsed;
}
}
