#include "CSharpMetadataDiagnostics.hpp"
#include "CSharpMetadataPathPolicy.hpp"
#include "CSharpMetadataWorker.hpp"

#include <algorithm>
#include <string_view>
#include <system_error>

namespace astro::editor
{
namespace
{
using astro::core::ErrorCode;
using astro::core::Result;

constexpr std::size_t maxReportOutputBytes = 128 * 1024;
constexpr std::size_t maxWorkerTypeCount = 64;
constexpr std::size_t maxTypeNameCharactersPerBatch = 8192;
constexpr std::size_t maxManagedTypeCount = 256;

Result<CSharpMetadataValidationPlan> failure(const ErrorCode code, std::string message)
{
    return Result<CSharpMetadataValidationPlan>::failure({code, std::move(message)});
}

template<typename T>
Result<T> failureAs(const ErrorCode code, std::string message)
{
    return Result<T>::failure({code, std::move(message)});
}

}

Result<CSharpMetadataValidationPlan> prepareCSharpMetadataValidation(
    const astro::assets::AssetRegistry& registry, const astro::assets::ScriptBuildReport& buildReport)
{
    if (buildReport.freshness != astro::assets::ScriptBuildFreshness::Current)
        return failure(ErrorCode::InvalidState, "Metadata validation requires a current C# build");
    if (buildReport.assemblyRelativePath.empty())
        return failure(ErrorCode::ValidationError, "Current C# build has no managed assembly path");

    std::error_code error;
    const auto projectRoot = std::filesystem::canonical(registry.projectRoot(), error);
    if (error) return failure(ErrorCode::IoError, "Cannot resolve project root: " + error.message());
    const auto assemblyPath = resolveCSharpMetadataAssemblyPath(projectRoot, buildReport.assemblyRelativePath);
    if (!assemblyPath) return failureAs<CSharpMetadataValidationPlan>(
        assemblyPath.error().code, assemblyPath.error().message);

    std::vector<std::string> managedTypes;
    for (const auto& binding : buildReport.bindings)
    {
        if (!binding.registered) continue;
        if (!binding.assetId)
            return failure(ErrorCode::InvalidState, "Registered C# binding has no AssetId");
        const auto resolved = registry.resolveScript(*binding.assetId);
        if (!resolved)
            return failure(resolved.error().code, resolved.error().message);
        const auto registeredAssembly = std::filesystem::canonical(resolved.value().assemblyPath, error);
        if (error || registeredAssembly != assemblyPath.value()
            || resolved.value().managedTypeName != binding.managedTypeName)
            return failure(ErrorCode::InvalidState, "Registered C# binding no longer matches the current build output");
        if (std::find(managedTypes.begin(), managedTypes.end(), binding.managedTypeName) == managedTypes.end())
            managedTypes.push_back(binding.managedTypeName);
    }
    if (managedTypes.empty())
        return failure(ErrorCode::InvalidState, "Register at least one current C# binding before metadata validation");

    return Result<CSharpMetadataValidationPlan>::success({projectRoot, assemblyPath.value(), std::move(managedTypes)});
}

Result<std::vector<CSharpMetadataValidationPlan>> splitCSharpMetadataValidationPlan(
    const CSharpMetadataValidationPlan& plan)
{
    if (plan.managedTypes.empty() || plan.managedTypes.size() > maxManagedTypeCount)
        return failureAs<std::vector<CSharpMetadataValidationPlan>>(ErrorCode::ValidationError,
            "Metadata validation accepts from one to 256 managed types");

    std::vector<CSharpMetadataValidationPlan> batches;
    CSharpMetadataValidationPlan current{plan.projectRoot, plan.assemblyPath, {}};
    std::size_t currentNameCharacters = 0;
    for (const auto& typeName : plan.managedTypes)
    {
        if (typeName.empty() || typeName.size() > 512
            || std::any_of(typeName.begin(), typeName.end(), [](const unsigned char character) { return character < 0x20 || character == 0x7F; }))
            return failureAs<std::vector<CSharpMetadataValidationPlan>>(ErrorCode::ValidationError,
                "Managed type names must be printable UTF-8 and no longer than 512 bytes");

        if (current.managedTypes.size() == maxWorkerTypeCount
            || currentNameCharacters + typeName.size() > maxTypeNameCharactersPerBatch)
        {
            batches.push_back(std::move(current));
            current = {plan.projectRoot, plan.assemblyPath, {}};
            currentNameCharacters = 0;
        }
        currentNameCharacters += typeName.size();
        current.managedTypes.push_back(typeName);
    }
    if (!current.managedTypes.empty()) batches.push_back(std::move(current));
    return Result<std::vector<CSharpMetadataValidationPlan>>::success(std::move(batches));
}

CSharpMetadataValidationResult runCSharpMetadataValidation(const std::filesystem::path& dotnetRoot,
    const std::filesystem::path& validatorAssembly, const CSharpMetadataValidationPlan& plan)
{
    CSharpMetadataValidationResult result;
    const auto batches = splitCSharpMetadataValidationPlan(plan);
    if (!batches)
    {
        result.output = batches.error().message;
        return result;
    }
    result.managedTypeCount = plan.managedTypes.size();
    result.workerBatchCount = batches.value().size();

    bool allStarted = true;
    bool outputTruncated = false;
    result.passed = true;
    for (std::size_t batchIndex = 0; batchIndex < batches.value().size(); ++batchIndex)
    {
        const auto& batch = batches.value()[batchIndex];
        const auto worker = runCSharpMetadataWorker(dotnetRoot, validatorAssembly, batch);
        result.exitCode = worker.exitCode;
        result.timedOut = result.timedOut || worker.timedOut;
        allStarted = allStarted && worker.started;
        if (result.output.size() < maxReportOutputBytes)
        {
            const auto remaining = maxReportOutputBytes - result.output.size();
            result.output.append(worker.output.data(), std::min(remaining, worker.output.size()));
            outputTruncated = outputTruncated || worker.output.size() > remaining;
        }
        else outputTruncated = true;
        result.passed = result.passed && worker.started && !worker.timedOut && result.exitCode == 0;
        if (!worker.started || worker.timedOut) break;
    }
    if (result.timedOut) result.output = "Metadata validation exceeded the 90-second process limit and was terminated.\n" + result.output;
    else if (!allStarted) result.output = "Could not start the isolated metadata validator process.\n" + result.output;
    if (outputTruncated)
    {
        constexpr std::string_view marker = "\n[additional metadata results truncated at 128 KiB]";
        if (result.output.size() + marker.size() > maxReportOutputBytes)
            result.output.resize(maxReportOutputBytes - marker.size());
        result.output += marker;
    }
    return result;
}
}
