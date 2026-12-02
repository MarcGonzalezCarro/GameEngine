// ============================================================
// INCLUDES
// ============================================================

#include "ResourceManager.h"
#include "Log.h"
#include "Engine.h"
#include "Scene/Scene.h"
#include "Scene/GameObject.h"
#include "Components/MeshRenderer.h"
#include <IL/il.h>
#include <IL/ilu.h>
#include <IL/ilut.h>
#include <glm/ext/vector_float4.hpp>
#include <filesystem>
#include <cstdio>
#include <cctype>
#include <array>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <map>
#include <random>
#include <sstream>
#include "MeshSerializer.h"

namespace
{
    // ============================================================
    // COMPROBAR SI UN ARCHIVO ESTÁ DENTRO DE ASSETS
    // ============================================================

    bool IsInsideAssetsDirectory(const std::string& filePath)
    {
        namespace fs = std::filesystem;

        std::error_code error;

        fs::path absoluteFile =
            fs::absolute(filePath, error).lexically_normal();

        if (error)
            return false;

        fs::path absoluteAssets =
            fs::absolute("Assets", error).lexically_normal();

        if (error)
            return false;

        fs::path relative =
            absoluteFile.lexically_relative(absoluteAssets);

        if (relative.empty() || relative.is_absolute())
            return false;

        auto first = relative.begin();

        return first != relative.end() && *first != "..";
    }


    // ============================================================
    // VALIDAR GUID
    // Formato: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx
    // ============================================================

    bool IsValidGUID(const std::string& guid)
    {
        if (guid.size() != 36)
            return false;

        for (size_t i = 0; i < guid.size(); ++i)
        {
            if (i == 8 || i == 13 || i == 18 || i == 23)
            {
                if (guid[i] != '-')
                    return false;
            }
            else if (!std::isxdigit(
                static_cast<unsigned char>(guid[i])))
            {
                return false;
            }
        }

        return true;
    }


    // ============================================================
    // GENERAR GUID V4
    // ============================================================

    std::string GenerateGUID()
    {
        std::array<uint8_t, 16> bytes{};

        std::random_device randomDevice;
        std::mt19937_64 generator(randomDevice());

        for (uint8_t& byte : bytes)
        {
            byte = static_cast<uint8_t>(
                generator() & 0xFF
                );
        }

        // UUID version 4
        bytes[6] = (bytes[6] & 0x0F) | 0x40;

        // UUID variant
        bytes[8] = (bytes[8] & 0x3F) | 0x80;

        std::ostringstream result;

        result << std::hex
            << std::setfill('0');

        for (size_t i = 0; i < bytes.size(); ++i)
        {
            if (i == 4 || i == 6 || i == 8 || i == 10)
                result << '-';

            result << std::setw(2)
                << static_cast<int>(bytes[i]);
        }

        return result.str();
    }


    // ============================================================
    // CREAR O RECUPERAR META
    // ============================================================

    bool EnsureMetaFile(
        const std::string& assetPath,
        const std::string& assetType,
        const std::string& importer,
        const std::map<std::string, std::string>& defaultOptions)
    {
        namespace fs = std::filesystem;

        fs::path metaPath = assetPath;
        metaPath += ".meta";

        std::map<std::string, std::string> metadata;

        // --------------------------------------------------------
        // LEER META EXISTENTE
        // --------------------------------------------------------

        if (fs::exists(metaPath))
        {
            std::ifstream input(metaPath);

            if (input.is_open())
            {
                std::string line;

                while (std::getline(input, line))
                {
                    const size_t separator =
                        line.find('=');

                    if (separator == std::string::npos)
                        continue;

                    const std::string key =
                        line.substr(0, separator);

                    const std::string value =
                        line.substr(separator + 1);

                    metadata[key] = value;
                }

                input.close();
            }
        }

        bool changed = false;

        // --------------------------------------------------------
        // GUID
        // --------------------------------------------------------

        auto guidIt = metadata.find("guid");

        if (guidIt == metadata.end() ||
            !IsValidGUID(guidIt->second))
        {
            metadata["guid"] = GenerateGUID();
            changed = true;
        }

        // --------------------------------------------------------
        // METADATA GENERAL
        // --------------------------------------------------------

        auto SetIfMissing =
            [&](const std::string& key,
                const std::string& value)
            {
                if (metadata.find(key) == metadata.end())
                {
                    metadata[key] = value;
                    changed = true;
                }
            };

        SetIfMissing("meta_version", "1");
        SetIfMissing("asset_type", assetType);
        SetIfMissing("importer", importer);

        // --------------------------------------------------------
        // IMPORT OPTIONS
        // No sobrescribir opciones que ya existan.
        // --------------------------------------------------------

        for (const auto& option : defaultOptions)
        {
            SetIfMissing(
                option.first,
                option.second
            );
        }

        // --------------------------------------------------------
        // SI NO HA CAMBIADO NADA, NO REESCRIBIR EL ARCHIVO
        // --------------------------------------------------------

        if (!changed)
            return true;

        // --------------------------------------------------------
        // GUARDAR META
        // --------------------------------------------------------

        std::ofstream output(
            metaPath,
            std::ios::out | std::ios::trunc
        );

        if (!output.is_open())
            return false;

        for (const auto& entry : metadata)
        {
            output << entry.first
                << "="
                << entry.second
                << "\n";
        }

        output.close();

        return output.good();
    }
}


// ============================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================

// Constructor
ResourceManager::ResourceManager() : Module()
{
    name = "ResourceManager";
}


// Destructor
ResourceManager::~ResourceManager()
{
}


// ============================================================
// AWAKE
// Inicialización del módulo Assets
// ============================================================

bool ResourceManager::Awake()
{
    LOG("ResourceManager::Awake");

    ilInit();
    iluInit();

    ILenum error = ilGetError();

    if (error != IL_NO_ERROR)
    {
        LOG(
            "ERROR: DevIL initialization failed: %d",
            error
        );

        return false;
    }

    LOG("DevIL initialized successfully");

    return true;
}


// ============================================================
// START
// ============================================================

// Called before the first frame
bool ResourceManager::Start()
{
    LOG("ResourceManager::Start");

    if (!assetDatabase.Refresh("Assets"))
    {
        LOG("WARNING: AssetDatabase could not scan Assets");
    }
    else
    {
        LOG("AssetDatabase initialized: %d assets registered",
            static_cast<int>(assetDatabase.GetAssetCount()));
    }

    return true;
}


// ============================================================
// PRE UPDATE
// ============================================================

bool ResourceManager::PreUpdate()
{
    bool ret = true;

    return ret;
}


// ============================================================
// UPDATE
// ============================================================

bool ResourceManager::Update(float dt)
{
    bool ret = true;

    return ret;
}


// ============================================================
// POST UPDATE
// ============================================================

bool ResourceManager::PostUpdate()
{
    bool ret = true;

    return ret;
}


// ============================================================
// LOAD MODEL
// Carga un fichero mediante Assimp
// ============================================================

bool ResourceManager::LoadModel(const char* file_path)
{
    LOG("Loading model: %s", file_path);

    std::string modelPath = file_path;

    size_t lastSlash = modelPath.find_last_of("/\\");

    std::string modelDirectory;

    if (lastSlash != std::string::npos)
    {
        modelDirectory = modelPath.substr(0, lastSlash + 1);
    }

    // ========================================================
    // IMPORTAR ESCENA
    // ========================================================

    const aiScene* scene = aiImportFile(
        file_path,
        aiProcessPreset_TargetRealtime_MaxQuality |
        aiProcess_Triangulate
    );

    if (scene == nullptr)
    {
        LOG(
            "Error loading scene %s: %s",
            file_path,
            aiGetErrorString()
        );

        return false;
    }

    if (!scene->HasMeshes())
    {
        LOG("Scene contains no meshes: %s", file_path);

        aiReleaseImport(scene);
        return false;
    }

    auto engineScene = Engine::GetInstance().scene;

    if (!engineScene)
    {
        LOG("ERROR: No active scene available");

        aiReleaseImport(scene);
        return false;
    }
    

    // ========================================================
    // ASSET META
    // ========================================================

    if (IsInsideAssetsDirectory(modelPath))
    {
        const std::map<std::string, std::string> importOptions =
        {
            { "option.triangulate", "true" },
            { "option.assimp_preset", "TargetRealtime_MaxQuality" }
        };

        if (!EnsureMetaFile(
            modelPath,
            "model",
            "Assimp",
            importOptions))
        {
            LOG(
                "ERROR: Could not create model meta: %s",
                modelPath.c_str()
            );

            aiReleaseImport(scene);
            return false;
        }
    }

    std::string modelGUID;

    if (IsInsideAssetsDirectory(modelPath))
    {
        LOG("Looking for asset path: %s", modelPath.c_str());

        for (const AssetInfo& asset : assetDatabase.GetAssets())
        {
            LOG("Registered asset: %s | GUID: %s",
                asset.path.c_str(),
                asset.guid.c_str());
        }

        const AssetInfo* assetInfo =
            assetDatabase.FindByPath(modelPath);

        // Si el archivo se ha añadido después del escaneo inicial,
        // actualizar la base de datos.
        if (assetInfo == nullptr)
        {
            assetDatabase.Refresh("Assets");

            assetInfo = assetDatabase.FindByPath(modelPath);
        }

        if (assetInfo != nullptr)
        {
            modelGUID = assetInfo->guid;
        }
        else
        {
            LOG("ERROR: Model not registered in AssetDatabase: %s",
                modelPath.c_str());
        }
    }

    std::string modelName = modelPath.substr(lastSlash + 1);

    const size_t dot = modelName.find_last_of('.');

    if (dot != std::string::npos)
    {
        modelName = modelName.substr(0, dot);
    }

    GameObject& modelObject =
        engineScene->CreateGameObject(modelName);

    // ========================================================
    // COMPROBAR RESULTADO
    // ========================================================

    if (scene == nullptr)
    {
        LOG(
            "Error loading scene %s: %s",
            file_path,
            aiGetErrorString()
        );

        return false;
    }


    if (!scene->HasMeshes())
    {
        LOG(
            "Error: scene %s does not contain meshes",
            file_path
        );

        aiReleaseImport(scene);

        return false;
    }


    LOG(
        "Scene loaded successfully: %s",
        file_path
    );

    LOG(
        "Number of meshes: %d",
        scene->mNumMeshes
    );

    const size_t firstMeshIndex = meshes.size();

    // ========================================================
    // ITERAR MESHES
    // ========================================================

    for (GLuint i = 0; i < scene->mNumMeshes; ++i)
    {
        const aiMesh* ai_mesh = scene->mMeshes[i];



        if (ai_mesh == nullptr)
        {
            LOG(
                "WARNING: Mesh %d is null",
                i
            );

            continue;
        }


        Mesh mesh;


        // ====================================================
        // VÉRTICES
        // ====================================================

        mesh.num_vertices = ai_mesh->mNumVertices;

        if (mesh.num_vertices > 0)
        {
            mesh.vertices =
                new float[mesh.num_vertices * 5];

            for (GLuint v = 0; v < mesh.num_vertices; ++v)
            {
                mesh.vertices[v * 5 + 0] =
                    ai_mesh->mVertices[v].x;

                mesh.vertices[v * 5 + 1] =
                    ai_mesh->mVertices[v].y;

                mesh.vertices[v * 5 + 2] =
                    ai_mesh->mVertices[v].z;

                if (ai_mesh->HasTextureCoords(0))
                {
                    mesh.vertices[v * 5 + 3] =
                        ai_mesh->mTextureCoords[0][v].x;

                    mesh.vertices[v * 5 + 4] =
                        ai_mesh->mTextureCoords[0][v].y;
                }
                else
                {
                    mesh.vertices[v * 5 + 3] = 0.0f;
                    mesh.vertices[v * 5 + 4] = 0.0f;
                }
            }

            
        }


        LOG(
            "New mesh %d with %d vertices",
            i,
            mesh.num_vertices
        );


        // ====================================================
        // ÍNDICES
        // ====================================================

        if (ai_mesh->HasFaces())
        {
            mesh.num_indices =
                ai_mesh->mNumFaces * 3;

            mesh.indices =
                new GLuint[mesh.num_indices];


            for (GLuint j = 0;
                j < ai_mesh->mNumFaces;
                ++j)
            {
                const aiFace& face =
                    ai_mesh->mFaces[j];


                if (face.mNumIndices != 3)
                {
                    LOG(
                        "WARNING: Mesh %d face %d has %d indices",
                        i,
                        j,
                        face.mNumIndices
                    );

                    // Evitamos dejar basura en el buffer
                    mesh.indices[j * 3 + 0] = 0;
                    mesh.indices[j * 3 + 1] = 0;
                    mesh.indices[j * 3 + 2] = 0;

                    continue;
                }


                memcpy(
                    &mesh.indices[j * 3],
                    face.mIndices,
                    3 * sizeof(GLuint)
                );
            }


            LOG(
                "Mesh %d with %d indices",
                i,
                mesh.num_indices
            );
        }
        else
        {
            LOG(
                "WARNING: Mesh %d has no faces",
                i
            );
        }

        // ========================================================
        // MATERIAL / TEXTURA
        // ========================================================

        if (ai_mesh->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* material =
                scene->mMaterials[ai_mesh->mMaterialIndex];

            // ========================================================
            // COLOR DIFUSO DEL MATERIAL
            // ========================================================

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

            LOG("Mesh %d diffuse color: R=%.2f G=%.2f B=%.2f",
                i,
                mesh.diffuseColor.r,
                mesh.diffuseColor.g,
                mesh.diffuseColor.b);

            if (material->GetTextureCount(
                aiTextureType_DIFFUSE) > 0)
            {
                aiString texturePath;

                if (material->GetTexture(
                    aiTextureType_DIFFUSE,
                    0,
                    &texturePath) == AI_SUCCESS)
                {
                    std::string texturePathString =
                        texturePath.C_Str();

                    std::string resolvedTexture;

                    if (ResolveTexturePath(
                        texturePathString,
                        modelDirectory,
                        resolvedTexture))
                    {
                        mesh.diffuseTexture = resolvedTexture;

                        LOG(
                            "Mesh %d texture resolved: %s",
                            i,
                            mesh.diffuseTexture.c_str()
                        );
                    }
                    else
                    {
                        mesh.diffuseTexture.clear();

                        LOG(
                            "WARNING: Mesh %d has no valid texture",
                            i
                        );
                    }
                }
            }
        }


        // ====================================================
        // GUARDAR MESH
        // ====================================================

       // Obtener el nombre original del mesh desde Assimp.
        std::string meshName = ai_mesh->mName.C_Str();

        // Si el mesh no tiene nombre, utilizar uno por defecto.
        if (meshName.empty())
        {
            meshName = "Mesh" + std::to_string(i);
        }

        // Guardar el nombre dentro del propio Mesh.
        mesh.name = meshName;

        const size_t meshIndex = meshes.size();

        meshes.push_back(std::move(mesh));

        GameObject& meshObject =
            modelObject.CreateChild(meshName);

        Component& component =
            meshObject.CreateComponent(ComponentType::MeshRenderer);

        auto* meshRenderer =
            static_cast<MeshRenderer*>(&component);

        meshRenderer->SetMeshIndex(meshIndex);
    }

    // ========================================================
    // SERIALIZAR MODELO EN LIBRARY
    // ========================================================

    if (!modelGUID.empty())
    {
        std::string binaryPath;

        if (MeshSerializer::SaveModel(
            meshes,
            firstMeshIndex,
            modelGUID,
            binaryPath))
        {
            LOG("Model serialized successfully: %s",
                binaryPath.c_str());
        }
        else
        {
            LOG("ERROR: Could not serialize model: %s",
                modelPath.c_str());

            aiReleaseImport(scene);
            return false;
        }
    }
    else
    {
        LOG("Model is outside Assets. Skipping Library serialization.");
    }
    // ========================================================
    // LIBERAR ASSIMP
    // ========================================================

    aiReleaseImport(scene);


    LOG(
        "Model loaded. Total meshes: %d",
        meshes.size()
    );


    return true;
}

bool ResourceManager::LoadTexture(
    const char* file_path,
    Texture& texture)
{
    LOG("Loading texture: %s", file_path);

    ILuint imageID = 0;
    ilGenImages(1, &imageID);
    ilBindImage(imageID);

    if (!ilLoadImage(file_path))
    {
        LOG("ERROR: Could not load texture: %s", file_path);
        ilDeleteImages(1, &imageID);
        return false;
    }

    if (!ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE))
    {
        LOG("ERROR: Could not convert texture to RGBA");
        ilDeleteImages(1, &imageID);
        return false;
    }

    // Normalizar el origen de la imagen para OpenGL.
    iluFlipImage();

    texture.width = ilGetInteger(IL_IMAGE_WIDTH);
    texture.height = ilGetInteger(IL_IMAGE_HEIGHT);
    texture.channels = 4;

    const size_t size =
        static_cast<size_t>(texture.width) *
        static_cast<size_t>(texture.height) * 4;

    texture.pixels.resize(size);

    memcpy(texture.pixels.data(), ilGetData(), size);


    // ========================================================
    // TEXTURE META
    // ========================================================

    if (IsInsideAssetsDirectory(file_path))
    {
        const std::map<std::string, std::string> importOptions =
        {
            { "option.output_format", "RGBA8" },
            { "option.flip_vertical", "true" }
        };

        if (!EnsureMetaFile(
            file_path,
            "texture",
            "DevIL",
            importOptions))
        {
            LOG(
                "ERROR: Could not create texture meta: %s",
                file_path
            );

            ilDeleteImages(1, &imageID);
            return false;
        }
    }


    LOG("Texture loaded: %dx%d",
        texture.width, texture.height);

    ilDeleteImages(1, &imageID);
    return true;
}

// ============================================================
// GET MESHES
// ============================================================

const std::vector<Mesh>& ResourceManager::GetMeshes() const
{
    return meshes;
}


// ============================================================
// CLEAR MESHES
// ============================================================

void ResourceManager::ClearMeshes()
{
    meshes.clear();
}


// ============================================================
// CLEAN UP
// ============================================================

// Called before quitting
bool ResourceManager::CleanUp()
{
    LOG("ResourceManager::CleanUp");

    ClearMeshes();

    ilShutDown();

    return true;
}


bool ResourceManager::ResolveTexturePath(
    const std::string& originalPath,
    const std::string& modelDirectory,
    std::string& resolvedPath)
{
    if (originalPath.empty())
        return false;

    // Normalizar separadores.
    std::string texturePath = originalPath;

    for (char& c : texturePath)
    {
        if (c == '\\')
            c = '/';
    }

    // Comprobar si es una ruta absoluta.
    bool isAbsolute = false;

    if (texturePath.size() >= 3 &&
        std::isalpha(static_cast<unsigned char>(texturePath[0])) &&
        texturePath[1] == ':' &&
        texturePath[2] == '/')
    {
        isAbsolute = true;
    }

    if (texturePath.size() >= 2 &&
        texturePath[0] == '/' &&
        texturePath[1] == '/')
    {
        isAbsolute = true;
    }

    // Función para comprobar si existe un archivo.
    auto FileExists = [](const std::string& path) -> bool
        {
            FILE* file = fopen(path.c_str(), "rb");

            if (file)
            {
                fclose(file);
                return true;
            }

            return false;
        };

    // 1. Intentar ruta absoluta original.
    if (isAbsolute)
    {
        if (FileExists(texturePath))
        {
            resolvedPath = texturePath;
            return true;
        }
    }
    else
    {
        // 2. Intentar ruta relativa al FBX.
        std::string relativePath =
            modelDirectory + texturePath;

        if (FileExists(relativePath))
        {
            resolvedPath = relativePath;
            return true;
        }
    }

    // 3. Extraer únicamente el nombre del archivo.
    size_t lastSlash =
        texturePath.find_last_of('/');

    std::string filename =
        (lastSlash != std::string::npos)
        ? texturePath.substr(lastSlash + 1)
        : texturePath;

    // 4. Buscar directamente junto al FBX.
    std::string fallbackPath =
        modelDirectory + filename;

    if (FileExists(fallbackPath))
    {
        resolvedPath = fallbackPath;

        LOG(
            "Texture resolved using filename: %s",
            resolvedPath.c_str()
        );

        return true;
    }

    LOG(
        "ERROR: Could not resolve texture: %s",
        originalPath.c_str()
    );

    return false;
}