#include "astro/ai/CodexProjectAdapter.hpp"
#include "astro/ai/CodexPlanReviewModel.hpp"
#include "astro/ai/CodexPlanFile.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

bool sameSerializedScene(const astro::scene::Scene& left, const astro::scene::Scene& right)
{
    return left.id() == right.id() && left.name() == right.name()
        && left.entities() == right.entities() && left.prefabInstances() == right.prefabInstances();
}
}

int main()
{
    using namespace astro;
    core::EngineContext context;
    core::CommandRegistry commands(context);
    scene::Scene authoringScene(1701, "Codex Plan Ω");
    const auto existing = authoringScene.createEntity("Existing");
    check(existing.hasValue() && scene::registerSceneCommands(commands, authoringScene).hasValue(),
        "create authoring scene and register Scene commands");
    if (!existing) return EXIT_FAILURE;

    core::AIEditorApi api(commands);
    ai::CodexProjectAdapter adapter(api);
    const auto createdId = authoringScene.nextEntityIdHint();
    const scene::Transform moved{{4.0, 5.0, 6.0}, {0.0, 45.0, 0.0}, {2.0, 2.0, 2.0}};
    ai::CodexChangePlan plan{1, "Create and configure the \"Hero Ω\" object", {
        {"create", "entity.create_primitive", 1, "Create a cube", scene::CreatePrimitiveEntityPayload{R"(Hero "Ω")", std::nullopt}},
        {"transform", "entity.set_transform", 1, "Move the new entity", scene::SetTransformPayload{createdId, moved}},
        {"rename", "entity.set_property", 1, "Set a user-facing name",
            scene::SetScenePropertyPayload{createdId, "name", std::string{"Герой"}}},
        {"camera-add", "camera3d.add", 1, "Add a camera to the existing entity", scene::AddCamera3DPayload{existing.value()}},
        {"camera-lens", "camera3d.set_lens", 1, "Set camera lens",
            scene::SetCamera3DLensPayload{existing.value(), 75.0, 0.2, 500.0}},
        {"camera-active", "camera3d.set_active", 1, "Activate the camera",
            scene::SetActiveCamera3DPayload{existing.value()}},
        {"reparent", "entity.reparent", 1, "Parent the existing entity to the new primitive",
            scene::SetEntityParentPayload{existing.value(), createdId}},
        {"sprite", "entity.set_sprite_renderer", 1, "Add a sprite reference",
            scene::SetSpriteRendererPayload{existing.value(), assets::AssetId{42}, true}},
        {"primitive-shape", "entity.set_primitive_renderer", 1, "Change shape and hide the primitive",
            scene::SetPrimitiveRendererPayload{createdId, scene::Primitive3D::Sphere, false}}
    }};

    const auto serializedPlan = ai::serializeCodexChangePlan(plan);
    const auto parsedPlan = serializedPlan ? ai::parseCodexChangePlan(serializedPlan.value())
        : core::Result<ai::CodexChangePlan>::failure({core::ErrorCode::InternalError, "plan serialization failed"});
    const auto serializedAgain = parsedPlan ? ai::serializeCodexChangePlan(parsedPlan.value())
        : core::Result<std::string>::failure({core::ErrorCode::InternalError, "plan parse failed"});
    check(serializedPlan && parsedPlan && serializedAgain && serializedAgain.value() == serializedPlan.value(),
        "strict versioned UTF-8 plan file round-trips every typed payload and Unicode text");
    auto invalidControlPlan = plan;
    invalidControlPlan.summary = "line one\nline two";
    check(!ai::serializeCodexChangePlan(invalidControlPlan),
        "reject line-breaking control characters rather than generating ambiguous plan records");
    check(!ai::parseCodexChangePlan(R"(ASTRO_CODEX_PLAN 2
SUMMARY "unsupported"
END
)" )
        && !ai::parseCodexChangePlan(R"(ASTRO_CODEX_PLAN 1
SUMMARY "bad"
STEP "x" "unknown.command" 1 "x"
END
)" )
        && !ai::parseCodexChangePlan(R"(ASTRO_CODEX_PLAN 1
SUMMARY "bad"
END
)" ),
        "reject unsupported plan versions, unencoded commands and empty plans");
    check(!ai::parseCodexChangePlan(R"(ASTRO_CODEX_PLAN 1
SUMMARY "invalid primitive"
STEP "shape" "entity.set_primitive_renderer" 1 "Change primitive" 7 9 false
END
)"), "reject invalid primitive IDs and enum values in typed plan files");

    const auto preview = parsedPlan ? adapter.dryRunPlan(authoringScene, parsedPlan.value())
        : core::Result<ai::CodexChangePlanPreview>::failure({core::ErrorCode::InternalError, "plan parse failed"});
    check(preview && preview.value().sceneId == authoringScene.id()
        && preview.value().steps.size() == 9 && preview.value().steps[0].createdEntity == createdId,
        "dry-run validates and executes each allowed typed payload in sequence and exposes created IDs");
    check(authoringScene.entities().size() == 1 && authoringScene.find(createdId) == nullptr,
        "dry-run never mutates the authoring Scene");
    if (preview && preview.value().resultingScene)
    {
        const auto* entity = preview.value().resultingScene->find(createdId);
        const auto* existingEntity = preview.value().resultingScene->find(existing.value());
        const auto* resultingTransform = preview.value().resultingScene->transform(createdId);
        const auto* resultingPrimitive = preview.value().resultingScene->primitiveRenderer(createdId);
        check(entity && entity->name == "Герой" && entity->primitiveRenderer.has_value()
            && resultingTransform && resultingTransform->value == moved
            && resultingPrimitive && resultingPrimitive->primitive == scene::Primitive3D::Sphere
            && !resultingPrimitive->visible
            && existingEntity && existingEntity->parent == createdId
            && existingEntity->camera3d && existingEntity->camera3d->active
            && existingEntity->camera3d->verticalFovDegrees == 75.0
            && existingEntity->spriteRenderer && existingEntity->spriteRenderer->texture.value == 42,
            "preview Scene contains the complete sequential plan result");
    }

    if (preview && preview.value().resultingScene)
    {
        const scene::Scene originalScene = authoringScene;
        const auto initialUndoCount = commands.undoCount();
        const auto applied = adapter.confirmAndApplyPlan(authoringScene, preview.value());
        check(applied && authoringScene == *preview.value().resultingScene
            && commands.undoCount() == initialUndoCount + 1,
            "confirmed plan applies its reviewed Scene result as one undoable history item");
        const auto nextIdAfterApply = authoringScene.nextEntityIdHint();
        const auto undone = commands.undo();
        check(applied && undone && sameSerializedScene(authoringScene, originalScene)
            && authoringScene.nextEntityIdHint() == nextIdAfterApply && commands.canRedo(),
            "one Undo restores serialized Scene data while retaining monotonic stable-ID allocation");
        const auto redone = commands.redo();
        const auto redoMatches = sameSerializedScene(authoringScene, *preview.value().resultingScene);
        if (applied && undone && redone && !redoMatches)
        {
            std::cerr << "Redo diff: entities=" << authoringScene.entities().size() << "/"
                << preview.value().resultingScene->entities().size() << " prefabInstances="
                << authoringScene.prefabInstances().size() << "/"
                << preview.value().resultingScene->prefabInstances().size() << '\n';
            for (std::size_t index = 0; index < std::min(authoringScene.entities().size(),
                preview.value().resultingScene->entities().size()); ++index)
            {
                const auto& actual = authoringScene.entities()[index];
                const auto& expected = preview.value().resultingScene->entities()[index];
                if (!(actual == expected))
                    std::cerr << " Entity[" << index << "] id=" << actual.id << "/" << expected.id
                        << " name=" << actual.name << "/" << expected.name << " parent="
                        << actual.parent.value_or(0) << "/" << expected.parent.value_or(0)
                        << " components=" << actual.components.size() << "/" << expected.components.size()
                        << " camera=" << actual.camera3d.has_value() << "/" << expected.camera3d.has_value()
                        << " sprite=" << actual.spriteRenderer.has_value() << "/" << expected.spriteRenderer.has_value()
                        << " primitive=" << actual.primitiveRenderer.has_value() << "/"
                        << expected.primitiveRenderer.has_value() << '\n';
            }
        }
        check(applied && undone && redone && redoMatches,
            "one Redo reapplies all confirmed plan steps");
        const auto restored = commands.undo();
        check(restored && sameSerializedScene(authoringScene, originalScene),
            "test restores pre-plan serialized Scene data through the public Undo command");
    }

    auto staleScenePreview = preview;
    auto changedName = authoringScene.setProperty(existing.value(), "name", std::string{"Changed after review"});
    const auto staleResult = (changedName && staleScenePreview)
        ? adapter.confirmAndApplyPlan(authoringScene, staleScenePreview.value())
        : core::Result<void>::failure({core::ErrorCode::InternalError, "could not prepare stale Scene preview"});
    check(changedName && !staleResult && staleResult.error().code == core::ErrorCode::InvalidState
        && authoringScene.find(existing.value())->name == "Changed after review",
        "reject a reviewed plan when its authoring Scene changed and preserve the intervening edit");
    if (changedName) (void)authoringScene.setProperty(existing.value(), "name", std::string{"Existing"});

    auto lateFailure = plan;
    lateFailure.steps[2].payload = scene::SetScenePropertyPayload{99999, "name", std::string{"Invalid"}};
    const auto rejectedLate = adapter.dryRunPlan(authoringScene, lateFailure);
    check(!rejectedLate && authoringScene.entities().size() == 1 && authoringScene.find(createdId) == nullptr,
        "a failure in a later step discards every earlier dry-run change");

    auto wrongPayload = plan;
    wrongPayload.steps[1].payload = scene::SetScenePropertyPayload{createdId, "name", std::string{"Wrong"}};
    const auto rejectedType = adapter.dryRunPlan(authoringScene, wrongPayload);
    check(!rejectedType && rejectedType.error().code == core::ErrorCode::TypeMismatch,
        "reject command and payload type mismatches");

    auto deniedCommand = plan;
    deniedCommand.steps[1].commandId = "entity.delete_subtree";
    const auto rejectedDenied = adapter.dryRunPlan(authoringScene, deniedCommand);
    check(!rejectedDenied && rejectedDenied.error().code == core::ErrorCode::PermissionDenied,
        "deny non-reviewable/destructive commands before dry-run");

    ai::CodexChangePlan legacyPlan{1, "Description only", {{"legacy", "entity.set_property", 1, "Legacy plan"}}};
    check(adapter.validatePlan(legacyPlan).hasValue(),
        "preserve existing description-only plan validation API");
    check(!adapter.dryRunPlan(authoringScene, legacyPlan),
        "do not treat a description-only plan as executable");

    core::EngineContext reviewContext;
    core::CommandRegistry reviewCommands(reviewContext);
    scene::Scene reviewScene(1702, "Review Session");
    const auto reviewEntity = reviewScene.createEntity("Review target");
    check(reviewEntity && scene::registerSceneCommands(reviewCommands, reviewScene),
        "create separate document for Editor plan review session");
    if (reviewEntity)
    {
        core::AIEditorApi reviewApi(reviewCommands);
        ai::CodexProjectAdapter reviewAdapter(reviewApi);
        ai::CodexPlanReviewModel reviewModel;
        ai::CodexChangePlan reviewPlan{1, "Review-created primitive", {{"create", "entity.create_primitive", 1,
            "Create a reviewed object", scene::CreatePrimitiveEntityPayload{"Reviewed", std::nullopt}}}};
        const auto initialReviewScene = reviewScene;
        const auto prepared = reviewModel.prepare(reviewAdapter, reviewScene, reviewPlan,
            "C:/project-one", "Scenes/main.astro-scene");
        check(prepared && reviewModel.hasPending() && reviewScene == initialReviewScene,
            "prepare a project-bound plan preview without mutating its Scene");
        const auto wrongDocument = reviewModel.confirmAndApply(reviewAdapter, reviewScene,
            "C:/project-two", "Scenes/main.astro-scene");
        check(!wrongDocument && wrongDocument.error().code == core::ErrorCode::InvalidState
            && reviewScene == initialReviewScene && reviewModel.hasPending(),
            "refuse confirmation from a different project and retain review state");
        reviewModel.cancel();
        check(!reviewModel.hasPending(), "cancel discards a pending multi-step preview");
        const auto preparedAgain = reviewModel.prepare(reviewAdapter, reviewScene, reviewPlan,
            "C:/project-one", "Scenes/main.astro-scene");
        const auto confirmed = preparedAgain ? reviewModel.confirmAndApply(reviewAdapter, reviewScene,
            "C:/project-one", "Scenes/main.astro-scene")
            : core::Result<void>::failure({core::ErrorCode::InternalError, "review preparation failed"});
        check(preparedAgain && confirmed && !reviewModel.hasPending() && reviewScene.entities().size() == 2
            && reviewCommands.undoCount() == 1,
            "explicitly confirmed matching review applies once and closes the pending preview");
    }

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Codex typed plan dry-run checks passed\n";
    return EXIT_SUCCESS;
}
