
#include "ModelImporter.h"

#include "Log.h"
#include "MeshSerializer.h"

#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <glm/glm.hpp>

#include <filesystem>
#include <cstring>
#include <memory>

bool ModelImporter::ImportModel(
    const std::string& modelPath,
    const std::string& modelGUID,
    const AssetDatabase& assetDatabase,
    std::vector<Mesh>& importedMeshes,
    std::string& outputBinaryPath)
{
    LOG("ModelImporter: importing model: %s", modelPath.c_str());

    importedMeshes.clear();
    outputBinaryPath.clear();

    // --------------------------------------------------------
    // IMPORTAR CON ASSIMP
    // --------------------------------------------------------

    const aiScene* importedScene = aiImportFile(
        modelPath.c_str(),
        aiProcessPreset_TargetRealtime_MaxQuality |
        aiProcess_Triangulate |
        aiProcess_PreTransformVertices |
        aiProcess_TransformUVCoords
    );

    if (importedScene == nullptr)
    {
        LOG("ERROR: Assimp could not import model: %s | %s",
            modelPath.c_str(),
            aiGetErrorString());

        return false;
    }

    // Garantizar que Assimp se libera incluso si hay un error.
    std::unique_ptr<const aiScene, decltype(&aiReleaseImport)> scene(
        importedScene,
        &aiReleaseImport
    );

    if (!scene->HasMeshes())
    {
        LOG("ERROR: Model contains no meshes: %s",
            modelPath.c_str());

        return false;
    }

    const std::filesystem::path modelDirectory =
        std::filesystem::path(modelPath).parent_path();

    const std::string directory =
        modelDirectory.string() + "/";

    LOG("Assimp imported %u meshes", scene->mNumMeshes);

    // --------------------------------------------------------
    // CONVERTIR MESHES
    // --------------------------------------------------------

    importedMeshes.reserve(scene->mNumMeshes);

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        const aiMesh* aiMeshData = scene->mMeshes[i];

        if (aiMeshData == nullptr)
        {
            LOG("WARNING: Mesh %u is null", i);
            continue;
        }

        Mesh mesh;

        // ----------------------------------------------------
        // NOMBRE
        // ----------------------------------------------------

        mesh.name = aiMeshData->mName.C_Str();

        if (mesh.name.empty())
        {
            mesh.name = "Mesh" + std::to_string(i);
        }

        // ----------------------------------------------------
        // VÉRTICES: XYZ + UV
        // ----------------------------------------------------

        mesh.num_vertices = aiMeshData->mNumVertices;

        // Obtener el canal UV que utiliza la textura del material.
        unsigned int uvIndex = 0;
        aiTextureMapping mapping = aiTextureMapping_UV;

        if (aiMeshData->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* uvMaterial =
                scene->mMaterials[aiMeshData->mMaterialIndex];

            if (uvMaterial->GetTextureCount(aiTextureType_DIFFUSE) > 0)
            {
                aiString uvTexturePath;

                if (uvMaterial->GetTexture(
                    aiTextureType_DIFFUSE,
                    0,
                    &uvTexturePath,
                    &mapping,
                    &uvIndex
                ) == AI_SUCCESS)
                {
                    LOG(
                        "Mesh %s | UV channel: %u | Available channels: %u",
                        mesh.name.c_str(),
                        uvIndex,
                        aiMeshData->GetNumUVChannels()
                    );
                }
                aiUVTransform uvTransform;

                if (uvMaterial->Get(
                    AI_MATKEY_UVTRANSFORM(aiTextureType_DIFFUSE, 0),
                    uvTransform) == AI_SUCCESS)
                {
                    LOG(
                        "UV TRANSFORM | Mesh: %s | "
                        "Translation: %.3f, %.3f | "
                        "Scaling: %.3f, %.3f | "
                        "Rotation: %.3f radians",
                        mesh.name.c_str(),
                        uvTransform.mTranslation.x,
                        uvTransform.mTranslation.y,
                        uvTransform.mScaling.x,
                        uvTransform.mScaling.y,
                        uvTransform.mRotation
                    );
                }
                else
                {
                    LOG("UV TRANSFORM | Mesh: %s | No transform found",
                        mesh.name.c_str());
                }
            }
        }

        if (mapping != aiTextureMapping_UV)
        {
            LOG(
                "WARNING: Mesh %s uses non-UV texture mapping",
                mesh.name.c_str()
            );
        }

        if (mesh.num_vertices > 0)
        {
            mesh.vertices = new float[
                static_cast<size_t>(mesh.num_vertices) * 5
            ];

            for (unsigned int v = 0; v < mesh.num_vertices; ++v)
            {
                // Posición XYZ.
                mesh.vertices[v * 5 + 0] =
                    aiMeshData->mVertices[v].x;

                mesh.vertices[v * 5 + 1] =
                    aiMeshData->mVertices[v].y;

                mesh.vertices[v * 5 + 2] =
                    aiMeshData->mVertices[v].z;

                // Coordenadas UV del canal indicado por el material.
                if (uvIndex < AI_MAX_NUMBER_OF_TEXTURECOORDS &&
                    aiMeshData->HasTextureCoords(uvIndex))
                {
                    mesh.vertices[v * 5 + 3] =
                        aiMeshData->mTextureCoords[uvIndex][v].x;

                    mesh.vertices[v * 5 + 4] =
                        aiMeshData->mTextureCoords[uvIndex][v].y;
                }
                else
                {
                    mesh.vertices[v * 5 + 3] = 0.0f;
                    mesh.vertices[v * 5 + 4] = 0.0f;
                }
            }
        }

        if (mesh.num_vertices > 0)
        {
            float minU = mesh.vertices[3];
            float maxU = mesh.vertices[3];
            float minV = mesh.vertices[4];
            float maxV = mesh.vertices[4];

            for (unsigned int v = 1; v < mesh.num_vertices; ++v)
            {
                const float u = mesh.vertices[v * 5 + 3];
                const float uv = mesh.vertices[v * 5 + 4];

                minU = std::min(minU, u);
                maxU = std::max(maxU, u);
                minV = std::min(minV, uv);
                maxV = std::max(maxV, uv);
            }

            LOG(
                "UV RANGE | Mesh: %s | U: [%.3f, %.3f] | V: [%.3f, %.3f]",
                mesh.name.c_str(),
                minU, maxU, minV, maxV
            );
        }


        // ----------------------------------------------------
        // ÍNDICES
        // ----------------------------------------------------

        if (aiMeshData->HasFaces())
        {
            std::vector<GLuint> indices;

            for (unsigned int f = 0;
                f < aiMeshData->mNumFaces;
                ++f)
            {
                const aiFace& face = aiMeshData->mFaces[f];

                // Una cara necesita al menos 3 vértices.
                if (face.mNumIndices < 3)
                {
                    LOG(
                        "WARNING: Ignoring face %u in mesh %u: "
                        "only %u indices",
                        f,
                        i,
                        face.mNumIndices
                    );

                    continue;
                }

                // Validar índices.
                bool validFace = true;

                for (unsigned int j = 0;
                    j < face.mNumIndices;
                    ++j)
                {
                    if (face.mIndices[j] >= mesh.num_vertices)
                    {
                        validFace = false;
                        break;
                    }
                }

                if (!validFace)
                {
                    LOG(
                        "WARNING: Ignoring invalid face %u in mesh %u",
                        f,
                        i
                    );

                    continue;
                }

                // Triangular la cara mediante triangle fan.
                for (unsigned int j = 1;
                    j < face.mNumIndices - 1;
                    ++j)
                {
                    indices.push_back(face.mIndices[0]);
                    indices.push_back(face.mIndices[j]);
                    indices.push_back(face.mIndices[j + 1]);
                }
            }

            mesh.num_indices =
                static_cast<unsigned int>(indices.size());

            if (mesh.num_indices > 0)
            {
                mesh.indices = new GLuint[mesh.num_indices];

                std::memcpy(
                    mesh.indices,
                    indices.data(),
                    mesh.num_indices * sizeof(GLuint)
                );
            }
        }


        // ----------------------------------------------------
        // MATERIAL Y TEXTURA
        // ----------------------------------------------------

        if (aiMeshData->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* material =
                scene->mMaterials[aiMeshData->mMaterialIndex];

            aiColor4D diffuseColor(1.0f, 1.0f, 1.0f, 1.0f);

            if (aiGetMaterialColor(
                material,
                AI_MATKEY_COLOR_DIFFUSE,
                &diffuseColor) == AI_SUCCESS)
            {
                mesh.diffuseColor = glm::vec4(
                    diffuseColor.r,
                    diffuseColor.g,
                    diffuseColor.b,
                    diffuseColor.a
                );
            }
            else
            {
                mesh.diffuseColor = glm::vec4(1.0f);
            }

            if (material->GetTextureCount(
                aiTextureType_DIFFUSE) > 0)
            {
                aiString texturePath;

                if (material->GetTexture(
                    aiTextureType_DIFFUSE,
                    0,
                    &texturePath) == AI_SUCCESS)
                {
                    std::string resolvedTexture;

                    if (ResolveTexturePath(
                        texturePath.C_Str(),
                        directory,
                        resolvedTexture))
                    {
                        const AssetInfo* textureAsset =
                            assetDatabase.FindByPath(resolvedTexture);

                        if (textureAsset != nullptr &&
                            textureAsset->assetType == "texture")
                        {
                            mesh.diffuseTexture = textureAsset->guid;

                            LOG(
                                "Mesh texture resolved to GUID: %s",
                                mesh.diffuseTexture.c_str()
                            );
                        }
                        else
                        {
                            mesh.diffuseTexture.clear();

                            LOG(
                                "WARNING: Texture not registered in AssetDatabase: %s",
                                resolvedTexture.c_str()
                            );
                        }
                    }
                    else
                    {
                        LOG("WARNING: Could not resolve texture: %s",
                            texturePath.C_Str());
                    }
                }
            }
        }

        LOG("Imported mesh: %s | Vertices: %u | Indices: %u",
            mesh.name.c_str(),
            mesh.num_vertices,
            mesh.num_indices);

        importedMeshes.push_back(std::move(mesh));
    }

    // --------------------------------------------------------
    // COMPROBAR RESULTADO
    // --------------------------------------------------------

    if (importedMeshes.empty())
    {
        LOG("ERROR: No valid meshes were imported");
        return false;
    }

    // --------------------------------------------------------
    // SERIALIZAR EN LIBRARY
    // --------------------------------------------------------

    if (!MeshSerializer::SaveModel(
        importedMeshes,
        0,
        modelGUID,
        outputBinaryPath))
    {
        LOG("ERROR: Could not serialize imported model: %s",
            modelPath.c_str());

        importedMeshes.clear();
        return false;
    }

    LOG("Model imported and serialized successfully: %s",
        outputBinaryPath.c_str());

    LOG("Total imported meshes: %d",
        static_cast<int>(importedMeshes.size()));

    return true;
}


// ============================================================
// RESOLVER RUTA DE TEXTURA
// ============================================================

bool ModelImporter::ResolveTexturePath(
    const std::string& originalPath,
    const std::string& modelDirectory,
    std::string& resolvedPath)
{
    if (originalPath.empty())
        return false;

    std::string texturePath = originalPath;

    // Normalizar separadores.
    for (char& c : texturePath)
    {
        if (c == '\\')
            c = '/';
    }

    namespace fs = std::filesystem;

    auto FileExists = [](const fs::path& path) -> bool
        {
            std::error_code error;

            return fs::exists(path, error) &&
                fs::is_regular_file(path, error);
        };

    const fs::path original(texturePath);

    // 1. Ruta absoluta.
    if (original.is_absolute() && FileExists(original))
    {
        resolvedPath = original.lexically_normal().string();
        return true;
    }

    // 2. Ruta relativa al modelo.
    const fs::path relativePath =
        fs::path(modelDirectory) / original;

    if (FileExists(relativePath))
    {
        resolvedPath = relativePath.lexically_normal().string();
        return true;
    }

    // 3. Buscar por nombre de archivo junto al modelo.
    const fs::path filename = original.filename();

    const fs::path fallbackPath =
        fs::path(modelDirectory) / filename;

    if (FileExists(fallbackPath))
    {
        resolvedPath = fallbackPath.lexically_normal().string();

        LOG("Texture resolved using filename: %s",
            resolvedPath.c_str());

        return true;
    }

    return false;
}
