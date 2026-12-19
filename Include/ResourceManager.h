#pragma once

#include "Module.h"
#include "AssetDatabase.h"
#include "Mesh.h"
#include "TextureSerializer.h"
#include <unordered_set>
#include <vector>
#include <filesystem>
#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <utility>
#include <unordered_map>
#include <cstddef>
#include <limits>

struct Texture
{
    int width = 0;
    int height = 0;
    int channels = 0;

    std::vector<unsigned char> pixels;
};

// ============================================================
// ASSETS
// ============================================================

struct ResourceReference
{
    std::string guid;
    std::string resourceName;
    std::string resourceType;

    // UID de los GameObjects que utilizan este recurso.
    std::unordered_set<std::string> users;
};

class Scene;

class ResourceManager : public Module
{
public:

    // Constructor
    ResourceManager();

    // Destructor
    ~ResourceManager();


    // --------------------------------------------------------
    // Module lifecycle
    // --------------------------------------------------------

    bool Awake() override;

    bool Start() override;

    bool PreUpdate() override;

    bool Update(float dt) override;

    bool PostUpdate() override;

    bool CleanUp() override;

    bool ResolveTexturePath(const std::string& originalPath, const std::string& modelDirectory, std::string& resolvedPath);


    // --------------------------------------------------------
    // MODEL LOADING
    // --------------------------------------------------------

    bool LoadModel(const char* file_path);

    bool LoadModelFromLibrary(
        const std::string& modelGUID,
        const std::string& modelName,
        bool createSceneInstance = true
    );

    bool LoadTextureFromLibrary(
        const std::string& textureGUID,
        Texture& texture);
    // --------------------------------------------------------
    // ACCESS TO LOADED MESHES
    // --------------------------------------------------------

    const std::vector<Mesh>& GetMeshes() const;


    // --------------------------------------------------------
    // Clear current meshes
    // --------------------------------------------------------

    void ClearMeshes();


    bool LoadTexture(
        const char* file_path,
        Texture& texture,
        const std::map<std::string, std::string>* optionsOverride = nullptr
    );

    // --------------------------------------------------------
    // ASSET DATABASE
    // --------------------------------------------------------

    AssetDatabase& GetAssetDatabase()
    {
        return assetDatabase;
    }

    const AssetDatabase& GetAssetDatabase() const
    {
        return assetDatabase;
    }

    // ========================================================
    // MESH REFERENCES
    // ========================================================

    bool LoadMeshFromLibrary(
        const std::string& meshGUID,
        std::size_t subMeshIndex,
        std::size_t& outputMeshIndex
    );

    bool RegisterMesh(
        const std::string& meshGUID,
        std::size_t subMeshIndex,
        std::size_t meshIndex
    );

    bool RegisterPrimitive(
        Mesh&& mesh,
        const std::string& primitiveName,
        std::string& outputGUID,
        std::size_t& outputMeshIndex
    );

    const Mesh* GetMesh(
        const std::string& meshGUID,
        std::size_t subMeshIndex
    ) const;

    const std::filesystem::path& GetAssetsRoot() const
    {
        return assetsRoot;
    }

    bool ReimportAsset(const std::string& assetPath);
    bool DeleteAsset(const std::string& assetPath);

    // ========================================================
    // RESOURCE REFERENCES
    // ========================================================

    void RegisterResourceUser(
        const std::string& guid,
        const std::string& resourceName,
        const std::string& resourceType,
        const std::string& gameObjectUID
    );

    void UnregisterResourceUser(
        const std::string& guid,
        const std::string& gameObjectUID
    );

    void ClearResourceUsers();

    const std::unordered_map<std::string, ResourceReference>&
        GetResourceReferences() const;

    void RebuildResourceReferences(const Scene& scene);

private:

    // --------------------------------------------------------
    // Meshes currently loaded
    // --------------------------------------------------------

    std::vector<Mesh> meshes;
    std::unordered_map<std::string, std::vector<std::size_t>> meshRegistry;

    AssetDatabase assetDatabase;

    // --------------------------------------------------------
    // PROJECT PATHS
    // --------------------------------------------------------

    std::filesystem::path projectRoot;
    std::filesystem::path assetsRoot;
    std::filesystem::path libraryRoot;

    static constexpr std::size_t InvalidMeshIndex =
        std::numeric_limits<std::size_t>::max();

    // GUID -> información de referencias del recurso.
    std::unordered_map<std::string, ResourceReference>
        resourceReferences;
};
