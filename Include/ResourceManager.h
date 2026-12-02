#pragma once

#include "Module.h"
#include "AssetDatabase.h"

#include <vector>

#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>
#include <utility>

struct Texture
{
    int width = 0;
    int height = 0;
    int channels = 0;

    std::vector<unsigned char> pixels;
};

// ============================================================
// MESH
// Datos de geometría almacenados en CPU
// ============================================================

struct Mesh
{
    // Vértices
    GLuint num_vertices = 0;
    float* vertices = nullptr;

    // Índices
    GLuint num_indices = 0;
    GLuint* indices = nullptr;

    // Nombre del mesh
    std::string name;

    // Material
    std::string diffuseTexture;
    glm::vec4 diffuseColor = glm::vec4(1.0f);

    Mesh() = default;

    ~Mesh()
    {
        delete[] vertices;
        delete[] indices;

        vertices = nullptr;
        indices = nullptr;
    }

    // Evitar copias accidentales
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    // Constructor de movimiento
    Mesh(Mesh&& other) noexcept
    {
        num_vertices = other.num_vertices;
        vertices = other.vertices;

        num_indices = other.num_indices;
        indices = other.indices;

        name = std::move(other.name);
        diffuseTexture = std::move(other.diffuseTexture);
        diffuseColor = other.diffuseColor;

        other.num_vertices = 0;
        other.vertices = nullptr;

        other.num_indices = 0;
        other.indices = nullptr;
    }

    // Operador de movimiento
    Mesh& operator=(Mesh&& other) noexcept
    {
        if (this != &other)
        {
            delete[] vertices;
            delete[] indices;

            num_vertices = other.num_vertices;
            vertices = other.vertices;

            num_indices = other.num_indices;
            indices = other.indices;

            name = std::move(other.name);
            diffuseTexture = std::move(other.diffuseTexture);
            diffuseColor = other.diffuseColor;

            other.num_vertices = 0;
            other.vertices = nullptr;

            other.num_indices = 0;
            other.indices = nullptr;
        }

        return *this;
    }
};


// ============================================================
// ASSETS
// ============================================================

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
        const std::string& modelName
    );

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
        Texture& texture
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
private:

    // --------------------------------------------------------
    // Meshes currently loaded
    // --------------------------------------------------------

    std::vector<Mesh> meshes;

    AssetDatabase assetDatabase;
};
