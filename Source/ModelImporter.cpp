
#include "ModelImporter.h"

#include "Log.h"
#include "MeshSerializer.h"

#include <assimp/cimport.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include <glm/glm.hpp>

#include <filesystem>
#include <cstring>
#include <memory>

namespace
{
    std::string GetOption(
        const AssetInfo* asset,
        const std::string& key,
        const std::string& defaultValue)
    {
        if (asset == nullptr)
            return defaultValue;

        auto it = asset->importOptions.find(key);

        if (it == asset->importOptions.end())
            return defaultValue;

        return it->second;
    }

    float GetFloatOption(
        const AssetInfo* asset,
        const std::string& key,
        float defaultValue)
    {
        try
        {
            return std::stof(
                GetOption(asset, key, std::to_string(defaultValue))
            );
        }
        catch (...)
        {
            return defaultValue;
        }
    }

    glm::vec3 ParseAxis(const std::string& axis)
    {
        if (axis == "X")  return glm::vec3(1, 0, 0);
        if (axis == "-X") return glm::vec3(-1, 0, 0);

        if (axis == "Y")  return glm::vec3(0, 1, 0);
        if (axis == "-Y") return glm::vec3(0, -1, 0);

        if (axis == "Z")  return glm::vec3(0, 0, 1);
        if (axis == "-Z") return glm::vec3(0, 0, -1);

        return glm::vec3(0, 0, -1);
    }

    glm::mat3 BuildAxisConversion(
        const std::string& upAxis,
        const std::string& forwardAxis)
    {
        glm::vec3 sourceUp = ParseAxis(upAxis);
        glm::vec3 sourceForward = ParseAxis(forwardAxis);

        // No permitir que Up y Forward sean paralelos.
        if (std::abs(glm::dot(sourceUp, sourceForward)) > 0.001f)
        {
            sourceUp = glm::vec3(0, 1, 0);
            sourceForward = glm::vec3(0, 0, -1);
        }

        const glm::vec3 sourceRight =
            glm::normalize(glm::cross(sourceForward, sourceUp));

        const glm::vec3 destinationRight(1, 0, 0);
        const glm::vec3 destinationUp(0, 1, 0);
        const glm::vec3 destinationForward(0, 0, -1);

        const glm::mat3 sourceBasis(
            sourceRight,
            sourceUp,
            sourceForward
        );

        const glm::mat3 destinationBasis(
            destinationRight,
            destinationUp,
            destinationForward
        );

        return destinationBasis * glm::transpose(sourceBasis);
    }
}


bool ModelImporter::ImportModel(
    const std::string& modelPath,
    const std::string& modelGUID,
    const AssetDatabase& assetDatabase,
    std::vector<Mesh>& importedMeshes,
    std::string& outputBinaryPath,
    bool saveToLibrary,
    const std::map<std::string, std::string>* optionsOverride)
{
    LOG("ModelImporter: importing model: %s", modelPath.c_str());

    importedMeshes.clear();
    outputBinaryPath.clear();

    // ========================================================
    // IMPORT SETTINGS (.META)
    // ========================================================

    float globalScale = 1.0f;
    std::string upAxis = "Y";
    std::string forwardAxis = "-Z";

    const AssetInfo* modelAsset =
        assetDatabase.FindByGUID(modelGUID);

    // Si recibimos opciones temporales, tienen prioridad.
    // Si no, utilizamos las opciones guardadas en el .meta.
    const std::map<std::string, std::string>* options = optionsOverride;

    if (options == nullptr && modelAsset != nullptr)
    {
        options = &modelAsset->importOptions;
    }

    if (options != nullptr)
    {
        auto GetOption = [options](
            const std::string& key,
            const std::string& defaultValue) -> std::string
            {
                auto it = options->find(key);

                if (it != options->end())
                    return it->second;

                return defaultValue;
            };

        try
        {
            globalScale = std::stof(
                GetOption("option.global_scale", "1.0")
            );

            if (!std::isfinite(globalScale) || globalScale <= 0.0f)
            {
                LOG("WARNING: Invalid global scale. Using 1.0");
                globalScale = 1.0f;
            }
        }
        catch (...)
        {
            LOG("WARNING: Could not parse global scale. Using 1.0");
            globalScale = 1.0f;
        }

        upAxis = GetOption("option.up_axis", "Y");
        forwardAxis = GetOption("option.forward_axis", "-Z");
    }

    LOG("Import settings | Scale: %.3f | Up: %s | Forward: %s",
        globalScale,
        upAxis.c_str(),
        forwardAxis.c_str());

    // ========================================================
    // AXIS CONVERSION
    // ========================================================

    auto ParseAxis = [](std::string axis, glm::vec3& result) -> bool
        {
            // Normalize to uppercase.
            for (char& c : axis)
                c = static_cast<char>(std::toupper(
                    static_cast<unsigned char>(c)));

            if (axis == "X")
                result = glm::vec3(1, 0, 0);
            else if (axis == "-X")
                result = glm::vec3(-1, 0, 0);
            else if (axis == "Y")
                result = glm::vec3(0, 1, 0);
            else if (axis == "-Y")
                result = glm::vec3(0, -1, 0);
            else if (axis == "Z")
                result = glm::vec3(0, 0, 1);
            else if (axis == "-Z")
                result = glm::vec3(0, 0, -1);
            else
                return false;

            return true;
        };

    glm::vec3 sourceUp;
    glm::vec3 sourceForward;

    glm::mat3 axisConversion(1.0f);

    bool validAxes =
        ParseAxis(upAxis, sourceUp) &&
        ParseAxis(forwardAxis, sourceForward);

    // Up and Forward must be perpendicular.
    if (validAxes &&
        std::abs(glm::dot(sourceUp, sourceForward)) < 0.001f)
    {
        // Engine coordinate system:
        // Up      = +Y
        // Forward = -Z

        const glm::vec3 targetUp(0, 1, 0);
        const glm::vec3 targetForward(0, 0, -1);

        // Construct source and target coordinate bases.
        const glm::vec3 sourceRight =
            glm::normalize(glm::cross(sourceForward, sourceUp));

        const glm::vec3 targetRight =
            glm::normalize(glm::cross(targetForward, targetUp));

        const glm::mat3 sourceBasis(
            sourceRight,
            sourceUp,
            sourceForward
        );

        const glm::mat3 targetBasis(
            targetRight,
            targetUp,
            targetForward
        );

        // Orthonormal basis inverse = transpose.
        axisConversion = targetBasis * glm::transpose(sourceBasis);
    }
    else
    {
        LOG("WARNING: Invalid axis configuration. Using default axes.");
    }

    // ========================================================
    // IMPORT WITH ASSIMP
    // ========================================================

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

    // ========================================================
    // CONVERT MESHES
    // ========================================================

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
        // NAME
        // ----------------------------------------------------

        mesh.name = aiMeshData->mName.C_Str();

        if (mesh.name.empty())
            mesh.name = "Mesh" + std::to_string(i);

        // ----------------------------------------------------
        // VERTICES: XYZ + UV
        // ----------------------------------------------------

        mesh.num_vertices = aiMeshData->mNumVertices;

        // Get the UV channel used by the diffuse material.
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
            LOG("WARNING: Mesh %s uses non-UV texture mapping",
                mesh.name.c_str());
        }

        if (mesh.num_vertices > 0)
        {
            mesh.vertices = new float[
                static_cast<size_t>(mesh.num_vertices) * 5
            ];

            for (unsigned int v = 0; v < mesh.num_vertices; ++v)
            {
                // Original position.
                const aiVector3D& originalPosition =
                    aiMeshData->mVertices[v];

                // Apply axis conversion and global scale.
                const glm::vec3 convertedPosition =
                    axisConversion *
                    glm::vec3(
                        originalPosition.x,
                        originalPosition.y,
                        originalPosition.z
                    ) * globalScale;

                mesh.vertices[v * 5 + 0] = convertedPosition.x;
                mesh.vertices[v * 5 + 1] = convertedPosition.y;
                mesh.vertices[v * 5 + 2] = convertedPosition.z;

                // UV coordinates.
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

        // ----------------------------------------------------
        // UV RANGE LOG
        // ----------------------------------------------------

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
        // INDICES
        // ----------------------------------------------------

        if (aiMeshData->HasFaces())
        {
            std::vector<GLuint> indices;

            for (unsigned int f = 0;
                f < aiMeshData->mNumFaces;
                ++f)
            {
                const aiFace& face = aiMeshData->mFaces[f];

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
                    LOG("WARNING: Ignoring invalid face %u in mesh %u",
                        f, i);

                    continue;
                }

                // Triangulate using triangle fan.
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
        // MATERIAL AND TEXTURE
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

            if (material->GetTextureCount(aiTextureType_DIFFUSE) > 0)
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

                            LOG("Mesh texture resolved to GUID: %s",
                                mesh.diffuseTexture.c_str());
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

    // ========================================================
    // CHECK RESULT
    // ========================================================

    if (importedMeshes.empty())
    {
        LOG("ERROR: No valid meshes were imported");
        return false;
    }

    // ========================================================
    // SERIALIZE INTO LIBRARY
    // ========================================================

    if (saveToLibrary)
{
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
}
else
{
    LOG("Model imported for preview only: %s",
        modelPath.c_str());
}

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
