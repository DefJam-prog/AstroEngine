#pragma once

#include "astro/assets/AssetRegistry.hpp"
#include "astro/scene/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace astro::editor
{
struct SceneViewSortItem final
{
    scene::EntityId entity = 0;
    assets::MaterialAlphaMode alphaMode = assets::MaterialAlphaMode::Opaque;
    float cameraSpaceDepth = 0.0f;
    std::size_t drawItemIndex = 0;
};

/// Stable opaque -> masked -> blended ordering. Blended entities are sorted
/// far-to-near by camera-space Z, then by stable EntityId for equal/non-finite Z.
void sortSceneViewItems(std::vector<SceneViewSortItem>& items);

/// A persistent Scene View mesh entry is valid only for the exact registered
/// model identity and import digest it was built from.
[[nodiscard]] inline bool sceneViewModelCacheMatches(const assets::AssetId cachedModel,
    const std::string_view cachedImportDigest, const assets::AssetId currentModel,
    const std::string_view currentImportDigest) noexcept
{
    return currentModel.value != 0 && !currentImportDigest.empty()
        && cachedModel == currentModel && cachedImportDigest == currentImportDigest;
}
}
