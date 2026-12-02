
#include "Components/MeshRenderer.h"

#include <cstdint>
#include <limits>

MeshRenderer::MeshRenderer(GameObject* owner)
    : Component(owner, ComponentType::MeshRenderer)
{
}

void MeshRenderer::SetModelReference(
    const std::string& guid,
    std::size_t index)
{
    modelGUID = guid;
    subMeshIndex = index;
}

const std::string& MeshRenderer::GetModelGUID() const
{
    return modelGUID;
}

std::size_t MeshRenderer::GetSubMeshIndex() const
{
    return subMeshIndex;
}

bool MeshRenderer::HasMesh() const
{
    return !modelGUID.empty() &&
        subMeshIndex != InvalidIndex;
}

void MeshRenderer::SetTexturePath(const std::string& path)
{
    texturePath = path;
}

const std::string& MeshRenderer::GetTexturePath() const
{
    return texturePath;
}

bool MeshRenderer::HasTextureOverride() const
{
    return !texturePath.empty();
}

void MeshRenderer::ClearTextureOverride()
{
    texturePath.clear();
}

// ============================================================
// SERIALIZATION
// ============================================================

nlohmann::json MeshRenderer::Serialize() const
{
    nlohmann::json data = Component::Serialize();

    data["MeshGUID"] = modelGUID;
    data["SubMeshIndex"] = subMeshIndex;

    data["TexturePath"] = texturePath;

    data["ShowFaceNormals"] = showFaceNormals;
    data["ShowVertexNormals"] = showVertexNormals;
    data["UseCheckerboard"] = useCheckerboard;

    return data;
}

bool MeshRenderer::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object())
        return false;

    if (!data.contains("MeshGUID") ||
        !data["MeshGUID"].is_string() ||
        !data.contains("SubMeshIndex") ||
        !data["SubMeshIndex"].is_number_unsigned())
    {
        return false;
    }

    const std::uint64_t index =
        data["SubMeshIndex"].get<std::uint64_t>();

    if (index >= std::numeric_limits<std::size_t>::max())
        return false;

    if (!data.contains("TexturePath") ||
        !data["TexturePath"].is_string())
    {
        return false;
    }

    if (!data.contains("ShowFaceNormals") ||
        !data["ShowFaceNormals"].is_boolean() ||
        !data.contains("ShowVertexNormals") ||
        !data["ShowVertexNormals"].is_boolean() ||
        !data.contains("UseCheckerboard") ||
        !data["UseCheckerboard"].is_boolean())
    {
        return false;
    }

    if (!Component::Deserialize(data))
        return false;

    modelGUID = data["MeshGUID"].get<std::string>();
    subMeshIndex = static_cast<std::size_t>(index);

    texturePath = data["TexturePath"].get<std::string>();

    showFaceNormals = data["ShowFaceNormals"].get<bool>();
    showVertexNormals = data["ShowVertexNormals"].get<bool>();
    useCheckerboard = data["UseCheckerboard"].get<bool>();

    return true;
}
void MeshRenderer::SetMeshIndex(std::size_t index)
{
    meshIndex = index;
}

std::size_t MeshRenderer::GetMeshIndex() const
{
    return meshIndex;
}