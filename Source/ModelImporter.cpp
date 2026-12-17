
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
#include "ResourceManager.h"
#include "TextureSerializer.h"

#include <IL/il.h>

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <cstring>
#include <memory>

namespace
{

    // ============================================================
    // GENERATE DETERMINISTIC GUID FOR EMBEDDED TEXTURES
    // ============================================================

    uint64_t HashString64(
        const std::string& value,
        uint64_t seed)
    {
        uint64_t hash = seed;

        for (unsigned char c : value)
        {
            hash ^= c;
            hash *= 1099511628211ULL;
        }

        return hash;
    }

    std::string GenerateEmbeddedTextureGUID(
        const std::string& modelGUID,
        unsigned int textureIndex)
    {
        const std::string key =
            modelGUID + ":embedded:" +
            std::to_string(textureIndex);

        const uint64_t hash1 =
            HashString64(key, 14695981039346656037ULL);

        const uint64_t hash2 =
            HashString64(key, 1099511628211ULL);

        const uint32_t a =
            static_cast<uint32_t>(hash1 >> 32);

        const uint16_t b =
            static_cast<uint16_t>(hash1 >> 16);

        const uint16_t c =
            static_cast<uint16_t>(
                (hash1 & 0x0FFF) | 0x5000
                );

        const uint16_t d =
            static_cast<uint16_t>(
                ((hash2 >> 48) & 0x3FFF) | 0x8000
                );

        const uint64_t e =
            hash2 & 0x0000FFFFFFFFFFFFULL;

        std::ostringstream result;

        result << std::hex
            << std::setfill('0')
            << std::setw(8) << a << "-"
            << std::setw(4) << b << "-"
            << std::setw(4) << c << "-"
            << std::setw(4) << d << "-"
            << std::setw(12) << e;

        return result.str();
    }


    // ============================================================
    // FLIP TEXTURE VERTICALLY
    // Match ResourceManager::LoadTexture behaviour.
    // ============================================================

    void FlipTextureVertically(Texture& texture)
    {
        if (texture.width <= 0 ||
            texture.height <= 1 ||
            texture.channels != 4)
        {
            return;
        }

        const size_t rowSize =
            static_cast<size_t>(texture.width) * 4;

        std::vector<unsigned char> temporaryRow(rowSize);

        for (int y = 0; y < texture.height / 2; ++y)
        {
            const size_t topOffset =
                static_cast<size_t>(y) * rowSize;

            const size_t bottomOffset =
                static_cast<size_t>(
                    texture.height - 1 - y
                    ) * rowSize;

            std::memcpy(
                temporaryRow.data(),
                texture.pixels.data() + topOffset,
                rowSize
            );

            std::memcpy(
                texture.pixels.data() + topOffset,
                texture.pixels.data() + bottomOffset,
                rowSize
            );

            std::memcpy(
                texture.pixels.data() + bottomOffset,
                temporaryRow.data(),
                rowSize
            );
        }
    }


    // ============================================================
    // IMPORT EMBEDDED ASSIMP TEXTURE
    //
    // Supports:
    // - Compressed textures: mHeight == 0
    // - Uncompressed textures: mHeight > 0
    //
    // Saves the result as a normal Library texture.
    // ============================================================

    bool SaveEmbeddedTexture(
        const aiScene* scene,
        const std::string& reference,
        const std::string& modelGUID,
        std::string& outputGUID)
    {
        outputGUID.clear();

        if (scene == nullptr ||
            reference.size() < 2 ||
            reference[0] != '*')
        {
            return false;
        }

        // --------------------------------------------------------
        // PARSE EMBEDDED INDEX (*0, *1, ...)
        // --------------------------------------------------------

        char* end = nullptr;

        const unsigned long parsedIndex =
            std::strtoul(reference.c_str() + 1, &end, 10);

        if (end == reference.c_str() + 1 ||
            *end != '\0' ||
            parsedIndex >= scene->mNumTextures)
        {
            LOG(
                "ERROR: Invalid embedded texture reference: %s",
                reference.c_str()
            );

            return false;
        }

        const unsigned int textureIndex =
            static_cast<unsigned int>(parsedIndex);

        const aiTexture* embedded =
            scene->mTextures[textureIndex];

        if (embedded == nullptr || embedded->pcData == nullptr)
        {
            LOG(
                "ERROR: Embedded texture is empty: %s",
                reference.c_str()
            );

            return false;
        }

        Texture texture;

        // ========================================================
        // CASE 1: COMPRESSED IMAGE
        // mHeight == 0 means mWidth contains the compressed byte size.
        // ========================================================

        if (embedded->mHeight == 0)
        {
            if (embedded->mWidth == 0)
                return false;

            ILuint imageID = 0;

            ilGenImages(1, &imageID);
            ilBindImage(imageID);

            const bool loaded =
                ilLoadL(
                    IL_TYPE_UNKNOWN,
                    embedded->pcData,
                    static_cast<ILuint>(embedded->mWidth)
                ) == IL_TRUE;

            if (!loaded)
            {
                LOG(
                    "ERROR: DevIL could not decode embedded texture: %s",
                    reference.c_str()
                );

                ilDeleteImages(1, &imageID);
                return false;
            }

            if (!ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE))
            {
                LOG(
                    "ERROR: Could not convert embedded texture to RGBA"
                );

                ilDeleteImages(1, &imageID);
                return false;
            }

            texture.width =
                static_cast<int>(ilGetInteger(IL_IMAGE_WIDTH));

            texture.height =
                static_cast<int>(ilGetInteger(IL_IMAGE_HEIGHT));

            texture.channels = 4;

            if (texture.width <= 0 || texture.height <= 0)
            {
                ilDeleteImages(1, &imageID);
                return false;
            }

            const size_t pixelSize =
                static_cast<size_t>(texture.width) *
                static_cast<size_t>(texture.height) * 4;

            const ILubyte* pixels = ilGetData();

            if (pixels == nullptr)
            {
                ilDeleteImages(1, &imageID);
                return false;
            }

            texture.pixels.resize(pixelSize);

            std::memcpy(
                texture.pixels.data(),
                pixels,
                pixelSize
            );

            ilDeleteImages(1, &imageID);
        }

        // ========================================================
        // CASE 2: UNCOMPRESSED IMAGE
        // Assimp stores texels in BGRA field order.
        // ========================================================

        else
        {
            texture.width =
                static_cast<int>(embedded->mWidth);

            texture.height =
                static_cast<int>(embedded->mHeight);

            texture.channels = 4;

            if (texture.width <= 0 || texture.height <= 0)
                return false;

            const size_t pixelCount =
                static_cast<size_t>(texture.width) *
                static_cast<size_t>(texture.height);

            texture.pixels.resize(pixelCount * 4);

            for (size_t i = 0; i < pixelCount; ++i)
            {
                const aiTexel& source = embedded->pcData[i];

                texture.pixels[i * 4 + 0] = source.r;
                texture.pixels[i * 4 + 1] = source.g;
                texture.pixels[i * 4 + 2] = source.b;
                texture.pixels[i * 4 + 3] = source.a;
            }
        }

        // --------------------------------------------------------
        // MATCH EXTERNAL TEXTURE ORIENTATION
        // --------------------------------------------------------

        FlipTextureVertically(texture);

        // --------------------------------------------------------
        // GENERATE STABLE GUID
        // --------------------------------------------------------

        outputGUID = GenerateEmbeddedTextureGUID(
            modelGUID,
            textureIndex
        );

        // --------------------------------------------------------
        // SAVE TO LIBRARY
        // --------------------------------------------------------

        std::string outputPath;

        if (!TextureSerializer::SaveTexture(
            texture,
            outputGUID,
            outputPath))
        {
            LOG(
                "ERROR: Could not save embedded texture: %s",
                reference.c_str()
            );

            outputGUID.clear();
            return false;
        }

        LOG(
            "Embedded texture saved: %s | GUID: %s | %dx%d",
            outputPath.c_str(),
            outputGUID.c_str(),
            texture.width,
            texture.height
        );

        return true;
    }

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

    const bool reverseWinding =
        glm::determinant(axisConversion) < 0.0f;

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
        // NORMALS: XYZ
        // ----------------------------------------------------

        mesh.num_vertices = aiMeshData->mNumVertices;

        unsigned int uvIndex = 0;
        aiTextureMapping mapping = aiTextureMapping_UV;

        if (aiMeshData->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* uvMaterial =
                scene->mMaterials[aiMeshData->mMaterialIndex];

            if (uvMaterial->GetTextureCount(aiTextureType_DIFFUSE) > 0)
            {
                aiString uvTexturePath;

                uvMaterial->GetTexture(
                    aiTextureType_DIFFUSE,
                    0,
                    &uvTexturePath,
                    &mapping,
                    &uvIndex
                );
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

            if (aiMeshData->HasNormals())
            {
                mesh.normals = new float[
                    static_cast<size_t>(mesh.num_vertices) * 3
                ];
            }

            for (unsigned int v = 0;
                v < mesh.num_vertices;
                ++v)
            {
                const aiVector3D& originalPosition =
                    aiMeshData->mVertices[v];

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

                if (mesh.normals != nullptr)
                {
                    const aiVector3D& originalNormal =
                        aiMeshData->mNormals[v];

                    glm::vec3 convertedNormal =
                        axisConversion *
                        glm::vec3(
                            originalNormal.x,
                            originalNormal.y,
                            originalNormal.z
                        );

                    if (glm::dot(convertedNormal, convertedNormal) >
                        0.000001f)
                    {
                        convertedNormal =
                            glm::normalize(convertedNormal);
                    }
                    else
                    {
                        convertedNormal =
                            glm::vec3(0.0f, 1.0f, 0.0f);
                    }

                    mesh.normals[v * 3 + 0] = convertedNormal.x;
                    mesh.normals[v * 3 + 1] = convertedNormal.y;
                    mesh.normals[v * 3 + 2] = convertedNormal.z;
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

                if (face.mNumIndices != 3)
                {
                    LOG(
                        "WARNING: Assimp returned a non-triangle face in mesh %u",
                        i
                    );

                    continue;
                }

                const GLuint i0 = face.mIndices[0];
                const GLuint i1 = face.mIndices[1];
                const GLuint i2 = face.mIndices[2];

                if (i0 >= mesh.num_vertices ||
                    i1 >= mesh.num_vertices ||
                    i2 >= mesh.num_vertices)
                {
                    continue;
                }

                indices.push_back(i0);
                indices.push_back(i1);
                indices.push_back(i2);
            }

            if (reverseWinding)
            {
                for (size_t index = 0; index + 2 < indices.size(); index += 3)
                {
                    std::swap(
                        indices[index + 1],
                        indices[index + 2]
                    );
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
        // GENERATE MISSING NORMALS
        // ----------------------------------------------------

        if (mesh.normals == nullptr)
        {
            if (!mesh.GenerateNormals())
            {
                LOG(
                    "ERROR: Could not generate normals for mesh: %s",
                    mesh.name.c_str()
                );

                continue;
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
                    const std::string textureReference =
                        texturePath.C_Str();

                    // ====================================================
                    // EMBEDDED TEXTURE (*0, *1, ...)
                    // ====================================================

                    if (!textureReference.empty() &&
                        textureReference[0] == '*')
                    {
                        std::string embeddedGUID;

                        if (SaveEmbeddedTexture(
                            scene.get(),
                            textureReference,
                            modelGUID,
                            embeddedGUID))
                        {
                            mesh.diffuseTexture = embeddedGUID;

                            LOG(
                                "Embedded texture assigned to mesh %s: %s",
                                mesh.name.c_str(),
                                embeddedGUID.c_str()
                            );
                        }
                        else
                        {
                            LOG(
                                "ERROR: Could not import embedded texture: %s",
                                textureReference.c_str()
                            );

                            return false;
                        }
                    }

                    // ====================================================
                    // EXTERNAL TEXTURE
                    // ====================================================

                    else
                    {
                        std::string resolvedTexture;

                        if (ResolveTexturePath(
                            textureReference,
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
                                    "External texture resolved to GUID: %s",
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
                            LOG(
                                "WARNING: Could not resolve texture: %s",
                                textureReference.c_str()
                            );
                        }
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
