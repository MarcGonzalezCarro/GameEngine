
#pragma once

#include "Scene/Component.h"
#include "Scene/AABB.h"

#include <cstddef>
#include <limits>
#include <string>

class MeshRenderer final : public Component
{
public:
    explicit MeshRenderer(GameObject* owner);

    // Referencia persistente al mesh.
    void SetModelReference(
        const std::string& guid,
        std::size_t subMeshIndex
    );

    void SetLocalBounds(const AABB& bounds);
    const AABB& GetLocalBounds() const;

    const std::string& GetModelGUID() const;
    std::size_t GetSubMeshIndex() const;
    bool HasMesh() const;

    // Textura asignada manualmente.
    void SetTextureGUID(const std::string& guid)
    {
        textureGUID = guid;
    }

    const std::string& GetTextureGUID() const
    {
        return textureGUID;
    }

    bool HasTextureOverride() const
    {
        return !textureGUID.empty();
    }

    void ClearTextureOverride()
    {
        textureGUID.clear();
    }

    void SetMeshIndex(std::size_t index);
    std::size_t GetMeshIndex() const;

    bool GetShowFaceNormals() const { return showFaceNormals; }
    void SetShowFaceNormals(bool value) { showFaceNormals = value; }

    bool GetShowVertexNormals() const { return showVertexNormals; }
    void SetShowVertexNormals(bool value) { showVertexNormals = value; }

    bool GetUseCheckerboard() const { return useCheckerboard; }
    void SetUseCheckerboard(bool value) { useCheckerboard = value; }

    // SERIALIZATION
    nlohmann::json Serialize() const override;
    bool Deserialize(const nlohmann::json& data) override;

private:
    static constexpr std::size_t InvalidIndex =
        std::numeric_limits<std::size_t>::max();

    std::string modelGUID;
    std::size_t subMeshIndex = InvalidIndex;

    std::string textureGUID;

    bool showFaceNormals = false;
    bool showVertexNormals = false;
    bool useCheckerboard = false;

    std::size_t meshIndex =
        std::numeric_limits<std::size_t>::max();

    AABB localBounds;
};
