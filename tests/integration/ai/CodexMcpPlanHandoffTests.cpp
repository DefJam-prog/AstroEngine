#include "astro/ai/CodexPlanFile.hpp"
#include "astro/ai/CodexPlanReviewModel.hpp"
#include "astro/ai/CodexProjectFiles.hpp"
#include "astro/core/AIEditorApi.hpp"
#include "astro/core/CommandRegistry.hpp"
#include "astro/scene/Scene.hpp"

#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace
{
int runHandoff(const std::filesystem::path& projectRoot)
{
    using namespace astro;
    const std::filesystem::path relativePlan = std::filesystem::path{"AI"} / "Plans"
        / "mcp-smoke.astro-codex-plan";
    ai::CodexProjectReadPolicy readPolicy;
    readPolicy.allowedRoots = {std::filesystem::path{"AI"} / "Plans"};
    readPolicy.maxFiles = 1;
    readPolicy.maxFileBytes = ai::maxCodexProjectReadFileBytes;
    readPolicy.maxTotalBytes = ai::maxCodexProjectReadFileBytes;
    const auto files = ai::readCodexProjectFiles(projectRoot, {relativePlan}, readPolicy);
    if (!files || files.value().size() != 1
        || files.value().front().relativePathUtf8 != "AI/Plans/mcp-smoke.astro-codex-plan")
    {
        std::cerr << "MCP-created plan was not readable through the Editor project-read policy.\n";
        return EXIT_FAILURE;
    }

    const auto plan = ai::parseCodexChangePlan(files.value().front().utf8Contents);
    if (!plan)
    {
        std::cerr << "MCP-created plan failed the production typed-plan parser: "
            << plan.error().message << '\n';
        return EXIT_FAILURE;
    }

    core::EngineContext context;
    core::CommandRegistry commands(context);
    scene::Scene authoringScene{1702, "MCP handoff integration"};
    const auto entity = authoringScene.createEntity("Existing");
    if (!entity || entity.value() != 1 || !scene::registerSceneCommands(commands, authoringScene))
    {
        std::cerr << "Could not prepare the deterministic MCP handoff Scene.\n";
        return EXIT_FAILURE;
    }

    core::AIEditorApi api(commands);
    ai::CodexProjectAdapter adapter(api);
    ai::CodexPlanReviewModel review;
    const auto prepared = review.prepare(adapter, authoringScene, plan.value(), projectRoot,
        projectRoot / "Scenes" / "Main.scene");
    if (!prepared || !review.pending() || !review.pending()->resultingScene
        || review.pending()->steps.size() != 1
        || authoringScene.find(entity.value())->name != "Existing"
        || review.pending()->resultingScene->find(entity.value())->name != "Probe")
    {
        std::cerr << "MCP-created plan failed production Editor dry-run or mutated the authoring Scene.\n";
        return EXIT_FAILURE;
    }

    review.cancel();
    if (review.hasPending() || authoringScene.find(entity.value())->name != "Existing")
    {
        std::cerr << "Cancelling MCP plan review did not discard only its preview.\n";
        return EXIT_FAILURE;
    }

    const auto preparedAgain = review.prepare(adapter, authoringScene, plan.value(), projectRoot,
        projectRoot / "Scenes" / "Main.scene");
    const auto undoCountBeforeApply = commands.undoCount();
    const auto confirmed = preparedAgain ? review.confirmAndApply(adapter, authoringScene, projectRoot,
        projectRoot / "Scenes" / "Main.scene")
        : core::Result<void>::failure({core::ErrorCode::InternalError, "MCP plan could not be reviewed again"});
    if (!confirmed || review.hasPending() || commands.undoCount() != undoCountBeforeApply + 1
        || authoringScene.find(entity.value())->name != "Probe")
    {
        std::cerr << "Explicitly confirmed MCP plan did not apply once through the Editor review model.\n";
        return EXIT_FAILURE;
    }

    const auto undone = commands.undo();
    if (!undone || authoringScene.find(entity.value())->name != "Existing" || !commands.canRedo())
    {
        std::cerr << "Undo did not restore the pre-plan Scene after confirmed MCP apply.\n";
        return EXIT_FAILURE;
    }
    const auto redone = commands.redo();
    if (!redone || authoringScene.find(entity.value())->name != "Probe")
    {
        std::cerr << "Redo did not restore the confirmed MCP plan result.\n";
        return EXIT_FAILURE;
    }

    std::cout << "MCP-created plan passed project-read policy, typed parsing, dry-run, cancel, confirmed apply, Undo, and Redo.\n";
    return EXIT_SUCCESS;
}
}

#if defined(_WIN32)
int wmain(const int argc, wchar_t** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected the temporary MCP project root.\n";
        return EXIT_FAILURE;
    }
    return runHandoff(std::filesystem::path{argv[1]});
}
#else
int main(const int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected the temporary MCP project root.\n";
        return EXIT_FAILURE;
    }
    return runHandoff(std::filesystem::path{argv[1]});
}
#endif
