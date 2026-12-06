#include "astro/render3d/SceneMeshResolver.hpp"

#include "astro/render3d/GltfImporter.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>

namespace astro::render3d
{
namespace
{
core::Result<ResolvedSceneMesh> failure(const core::ErrorCode code, std::string message)
{
    return core::Result<ResolvedSceneMesh>::failure({code, std::move(message)});
}

std::filesystem::path pathFromUtf8(const std::string& value)
{
    return std::filesystem::path(std::u8string(
        reinterpret_cast<const char8_t*>(value.data()), value.size()));
}
}

template <typename ImportedModel>
core::Result<ResolvedSceneMesh> resolveMeshRendererImported(const assets::AssetRegistry& registry,
    const scene::MeshRendererComponent& component, const assets::ResolvedModelAsset& resolvedModel,
    ImportedModel& importedModel)
{
    if ((component.schemaVersion != 1 && component.schemaVersion != 2) || component.model.value == 0
        || component.materialOverride.value == UINT64_MAX)
        return failure(core::ErrorCode::ValidationError,
            "MeshRenderer component schema or model AssetId is invalid");

    const auto* reference = registry.findModel(component.model);
    if (!reference)
        return failure(core::ErrorCode::NotFound, "MeshRenderer model AssetId is not registered");
    if (resolvedModel.id != component.model
        || reference->importContentHash != resolvedModel.importContentHash
        || importedModel.contentHash != resolvedModel.importContentHash)
        return failure(core::ErrorCode::InvalidState,
            "Cached model geometry does not match the registered model AssetId and import digest");

    auto& meshes = importedModel.meshes;
    if (component.meshIndex >= meshes.size())
        return failure(core::ErrorCode::ValidationError,
            "MeshRenderer mesh index is outside the imported model");
    auto& mesh = importedModel.meshes[component.meshIndex];
    if (component.primitiveIndex >= mesh.primitives.size())
        return failure(core::ErrorCode::ValidationError,
            "MeshRenderer primitive index is outside the selected mesh");

    std::optional<std::uint32_t> sourceMaterialIndex;
    if (component.primitiveIndex < mesh.primitiveMaterialIndices.size())
        sourceMaterialIndex = mesh.primitiveMaterialIndices[component.primitiveIndex];
    std::optional<ResolvedSceneSourceMaterial> sourceMaterial;
    if (sourceMaterialIndex)
    {
        if (*sourceMaterialIndex >= importedModel.materials.size())
            return failure(core::ErrorCode::ValidationError,
                "MeshRenderer source material index is outside the imported material table");
        const auto& importedMaterial = importedModel.materials[*sourceMaterialIndex];
        sourceMaterial.emplace();
        sourceMaterial->values = importedMaterial.values;
        if (importedMaterial.baseColorTexture)
        {
            const auto& binding = *importedMaterial.baseColorTexture;
            sourceMaterial->hasBaseColorTexture = true;
            sourceMaterial->baseColorTexCoord = binding.texCoord;
            sourceMaterial->baseColorTransform = binding.transform;
            if (binding.textureIndex >= importedModel.textures.size())
                return failure(core::ErrorCode::ValidationError,
                    "MeshRenderer source base-color texture index is outside the imported texture table");
            const auto& texture = importedModel.textures[binding.textureIndex];
            if (texture.samplerIndex)
            {
                if (*texture.samplerIndex >= importedModel.samplers.size())
                    return failure(core::ErrorCode::ValidationError,
                        "MeshRenderer source base-color sampler index is outside the imported sampler table");
                sourceMaterial->baseColorSampler = importedModel.samplers[*texture.samplerIndex];
            }
            if (!texture.imageIndex || *texture.imageIndex >= importedModel.images.size())
            {
                sourceMaterial->baseColorImageAvailable = false;
                sourceMaterial->diagnostic = "Source base-color texture has no supported image; using vertex-color fallback";
            }
            else
            {
                const auto& image = importedModel.images[*texture.imageIndex];
                if (image.sourceKind != GltfImageSourceKind::ExternalFile || !image.available)
                {
                    sourceMaterial->baseColorImageAvailable = false;
                    sourceMaterial->diagnostic = "Source base-color image is missing or not a local external file; using vertex-color fallback";
                }
                else
                {
                    const auto imageRelative = pathFromUtf8(image.reference);
                    const auto safeRelative = imageRelative.lexically_normal();
                    if (imageRelative.empty() || imageRelative.is_absolute() || imageRelative.has_root_name()
                        || safeRelative != imageRelative
                        || std::any_of(imageRelative.begin(), imageRelative.end(), [](const auto& part) {
                            return part == "..";
                        }))
                    {
                        sourceMaterial->baseColorImageAvailable = false;
                        sourceMaterial->diagnostic = "Source base-color image path is invalid; using vertex-color fallback";
                    }
                    else
                    {
                        sourceMaterial->baseColorImagePath = registry.projectRoot()
                            / std::filesystem::path("Assets") / imageRelative;
                        sourceMaterial->baseColorImageHash = image.sourceHash;
                    }
                }
            }
        }
    }
    if (component.materialOverride.value != 0)
    {
        auto material = registry.resolveMaterial(component.materialOverride);
        if (!material) return failure(material.error().code, material.error().message);
    }

    return core::Result<ResolvedSceneMesh>::success({component.model, component.meshIndex,
        component.primitiveIndex, sourceMaterialIndex, component.materialOverride, std::move(sourceMaterial),
        std::move(mesh.name),
        std::move(mesh.primitives[component.primitiveIndex]), component.visible});
}

core::Result<ResolvedModelGeometry> resolveModelGeometry(const assets::AssetRegistry& registry,
    const assets::AssetId model)
{
    const auto* reference = registry.findModel(model);
    if (!reference)
        return core::Result<ResolvedModelGeometry>::failure({core::ErrorCode::NotFound,
            "MeshRenderer model AssetId is not registered"});

    auto resolved = registry.resolveModel(model);
    if (!resolved) return core::Result<ResolvedModelGeometry>::failure(resolved.error());

    const auto sourceRelativePath = std::filesystem::path(std::u8string(u8"Assets"))
        / pathFromUtf8(reference->sourceRelativePath);
    auto imported = GltfImporter::importFile(registry.projectRoot(), sourceRelativePath);
    if (!imported) return core::Result<ResolvedModelGeometry>::failure(imported.error());
    if (imported.value().contentHash != resolved.value().importContentHash)
        return core::Result<ResolvedModelGeometry>::failure({core::ErrorCode::InvalidState,
            "Model geometry inputs changed after registration; import and register the model again"});
    return core::Result<ResolvedModelGeometry>::success({
        ResolvedModelGeometry(std::move(resolved).value(), std::move(imported).value())});
}

core::Result<ResolvedSceneMesh> resolveMeshRenderer(const assets::AssetRegistry& registry,
    const scene::MeshRendererComponent& component)
{
    if ((component.schemaVersion != 1 && component.schemaVersion != 2) || component.model.value == 0
        || component.materialOverride.value == UINT64_MAX)
        return failure(core::ErrorCode::ValidationError,
            "MeshRenderer component schema or model AssetId is invalid");
    auto model = resolveModelGeometry(registry, component.model);
    if (!model) return failure(model.error().code, model.error().message);
    return resolveMeshRendererImported(registry, component, model.value().model_, model.value().imported_);
}

core::Result<ResolvedSceneMesh> resolveMeshRenderer(const assets::AssetRegistry& registry,
    const scene::MeshRendererComponent& component, const ResolvedModelGeometry& model)
{
    if ((component.schemaVersion != 1 && component.schemaVersion != 2) || component.model.value == 0
        || component.materialOverride.value == UINT64_MAX)
        return failure(core::ErrorCode::ValidationError,
            "MeshRenderer component schema or model AssetId is invalid");
    if (!registry.findModel(component.model) || model.model().id != component.model)
        return failure(core::ErrorCode::NotFound, "Resolved model geometry does not match a registered MeshRenderer model");
    return resolveMeshRendererImported(registry, component, model.model(), model.imported());
}
}
