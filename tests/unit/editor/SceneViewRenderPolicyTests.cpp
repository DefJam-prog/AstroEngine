#include "SceneViewRenderPolicy.hpp"

#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}
}

int main()
{
    using astro::assets::MaterialAlphaMode;
    using astro::editor::SceneViewSortItem;
    std::vector<SceneViewSortItem> items{
        {40, MaterialAlphaMode::Blend, -2.0f, 0},
        {7, MaterialAlphaMode::Opaque, 0.0f, 1},
        {9, MaterialAlphaMode::Blend, -8.0f, 2},
        {3, MaterialAlphaMode::Mask, 0.0f, 3},
        {11, MaterialAlphaMode::Blend, -8.0f, 4},
        {5, MaterialAlphaMode::Blend, std::numeric_limits<float>::quiet_NaN(), 5},
    };
    astro::editor::sortSceneViewItems(items);
    const std::vector<astro::scene::EntityId> expected{7, 3, 9, 11, 40, 5};
    std::vector<astro::scene::EntityId> actual;
    for (const auto& item : items) actual.push_back(item.entity);
    check(actual == expected, "opaque and mask precede back-to-front blend with stable finite/non-finite ties");
    const std::vector<std::size_t> expectedDrawItemIndices{1, 3, 2, 4, 0, 5};
    std::vector<std::size_t> actualDrawItemIndices;
    for (const auto& item : items) actualDrawItemIndices.push_back(item.drawItemIndex);
    check(actualDrawItemIndices == expectedDrawItemIndices,
        "draw item indices remain attached to their entities through sorting");

    std::vector<SceneViewSortItem> repeated{
        {2, MaterialAlphaMode::Blend, -3.0f, 20}, {1, MaterialAlphaMode::Blend, -3.0f, 10},
        {3, MaterialAlphaMode::Blend, -3.0f, 30}};
    astro::editor::sortSceneViewItems(repeated);
    check(repeated[0].entity == 1 && repeated[1].entity == 2 && repeated[2].entity == 3,
        "same-depth transparent sort is deterministic by stable EntityId");
    check(repeated[0].drawItemIndex == 10 && repeated[1].drawItemIndex == 20
        && repeated[2].drawItemIndex == 30,
        "draw item indices remain attached to deterministic transparent order");

    const astro::assets::AssetId model{42};
    const std::string originalDigest(64, 'a');
    const std::string refreshedDigest(64, 'b');
    check(astro::editor::sceneViewModelCacheMatches(model, originalDigest, model, originalDigest),
        "reuse mesh cache for the same registered model import digest");
    check(!astro::editor::sceneViewModelCacheMatches(model, originalDigest, model, refreshedDigest),
        "refresh mesh cache after explicit model reimport changes its digest");
    check(!astro::editor::sceneViewModelCacheMatches(model, originalDigest, astro::assets::AssetId{43}, originalDigest),
        "invalidate mesh cache when the component switches to another AssetId");
    check(!astro::editor::sceneViewModelCacheMatches(model, originalDigest, model, {}),
        "invalidate mesh cache when its model is no longer registered");

    if (failures == 0) std::cout << "Scene View alpha sort policy checks passed\n";
    return failures == 0 ? 0 : 1;
}
