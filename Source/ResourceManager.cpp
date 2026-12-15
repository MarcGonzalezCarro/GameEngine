// ============================================================
// INCLUDES
// ============================================================

#include "ResourceManager.h"
#include "ModelImporter.h"
#include "TextureSerializer.h"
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
#include <cstring>
#include <limits>

#ifndef SUPERENGINE_PROJECT_ROOT
#define SUPERENGINE_PROJECT_ROOT "."
#endif

namespace
{
    // ============================================================
    // COMPROBAR SI UN ARCHIVO ESTÁ DENTRO DE ASSETS
    // ============================================================

    bool IsInsideAssetsDirectory(
        const std::string& filePath,
        const std::filesystem::path& assetsDirectory)
    {
        namespace fs = std::filesystem;

        std::error_code error;

        fs::path absoluteFile =
            fs::absolute(filePath, error).lexically_normal();

        if (error)
            return false;

        error.clear();

        fs::path absoluteAssets =
            fs::absolute(assetsDirectory, error).lexically_normal();

        if (error)
            return false;

        // Convertir ambas rutas a formato comparable.
        std::string fileString = absoluteFile.generic_string();
        std::string assetsString = absoluteAssets.generic_string();

        // Windows no distingue entre mayúsculas y minúsculas
        // en las rutas. Normalizamos para reproducir ese comportamiento.
        auto toLower = [](std::string& value)
            {
                for (char& character : value)
                {
                    character = static_cast<char>(
                        std::tolower(static_cast<unsigned char>(character))
                        );
                }
            };

        toLower(fileString);
        toLower(assetsString);

        // Eliminar posibles barras finales de Assets.
        while (!assetsString.empty() && assetsString.back() == '/')
        {
            assetsString.pop_back();
        }

        // El archivo debe estar dentro de Assets, no fuera
        // ni en una carpeta cuyo nombre simplemente empiece igual.
        if (fileString.size() <= assetsString.size())
            return false;

        return fileString.compare(
            0,
            assetsString.size(),
            assetsString
        ) == 0
            && fileString[assetsString.size()] == '/';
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

    // ============================================================
// MESH BINARY READER
// ============================================================

    constexpr char MESH_MAGIC[8] =
    {
        'S', 'M', 'E', 'S', 'H', '0', '0', '1'
    };

    constexpr uint32_t MESH_FORMAT_VERSION = 1;

    // ------------------------------------------------------------
    // Leer bytes comprobando que no superamos el tamaño del archivo.
    // ------------------------------------------------------------

    bool ReadBytes(
        std::ifstream& file,
        void* data,
        size_t size,
        uint64_t& remaining)
    {
        if (size == 0)
            return true;

        if (size > remaining)
            return false;

        if (size > static_cast<size_t>(
            (std::numeric_limits<std::streamsize>::max)()))
        {
            return false;
        }

        file.read(
            static_cast<char*>(data),
            static_cast<std::streamsize>(size)
        );

        if (!file.good())
            return false;

        remaining -= size;

        return true;
    }

    // ------------------------------------------------------------
    // Leer un valor.
    // ------------------------------------------------------------

    template<typename T>
    bool ReadValue(
        std::ifstream& file,
        T& value,
        uint64_t& remaining)
    {
        return ReadBytes(
            file,
            &value,
            sizeof(T),
            remaining
        );
    }

    // ------------------------------------------------------------
    // Leer un string.
    // ------------------------------------------------------------

    bool ReadString(
        std::ifstream& file,
        std::string& value,
        uint64_t& remaining)
    {
        uint32_t length = 0;

        if (!ReadValue(file, length, remaining))
            return false;

        // Evitar strings excesivamente grandes o corruptos.
        constexpr uint32_t MAX_STRING_LENGTH = 1024 * 1024;

        if (length > MAX_STRING_LENGTH)
            return false;

        if (length > remaining)
            return false;

        value.resize(length);

        if (length == 0)
            return true;

        return ReadBytes(
            file,
            value.data(),
            length,
            remaining
        );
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

    namespace fs = std::filesystem;

    // --------------------------------------------------------
    // RESOLVER RUTAS
    // --------------------------------------------------------

    projectRoot = fs::path(SUPERENGINE_PROJECT_ROOT)
        .lexically_normal();

    assetsRoot = projectRoot / "Assets";

    // Library está dentro del directorio de trabajo.
    // En nuestra configuración corresponde a build/Library.
    libraryRoot = fs::current_path() / "Library";

    LOG("Project root: %s", projectRoot.string().c_str());
    LOG("Assets root: %s", assetsRoot.string().c_str());
    LOG("Library root: %s", libraryRoot.string().c_str());

    // --------------------------------------------------------
    // COMPROBAR ASSETS
    // --------------------------------------------------------

    if (!fs::exists(assetsRoot) ||
        !fs::is_directory(assetsRoot))
    {
        LOG("ERROR: Assets directory not found: %s",
            assetsRoot.string().c_str());

        return false;
    }

    // --------------------------------------------------------
    // CREAR LIBRARY SI NO EXISTE
    // --------------------------------------------------------

    std::error_code error;

    fs::create_directories(libraryRoot, error);

    if (error)
    {
        LOG("ERROR: Could not create Library directory: %s",
            error.message().c_str());

        return false;
    }

    // --------------------------------------------------------
    // INICIALIZAR ASSET DATABASE
    // --------------------------------------------------------

    if (!assetDatabase.Refresh(assetsRoot.string()))
    {
        LOG("ERROR: AssetDatabase could not scan Assets");
        return false;
    }

    LOG("AssetDatabase initialized: %d assets registered",
        static_cast<int>(assetDatabase.GetAssetCount()));

    // --------------------------------------------------------
    // REGENERAR BINARIOS DE MODELOS QUE FALTEN
    // --------------------------------------------------------

    const std::vector<AssetInfo>& assets =
        assetDatabase.GetAssets();

    for (const AssetInfo& asset : assets)
    {
        LOG(
            "[AssetDatabase] Path: %s | Type: %s | GUID: %s",
            asset.path.c_str(),
            asset.assetType.c_str(),
            asset.guid.c_str()
        );

        if (asset.assetType != "model")
            continue;

        const std::string folderName = asset.guid.substr(0, 2);

        const fs::path binaryPath =
            libraryRoot / "Meshes" / folderName /
            (asset.guid + ".meshbin");

        error.clear();

        if (fs::is_regular_file(binaryPath, error))
        {
            LOG("Model binary already exists: %s",
                binaryPath.string().c_str());
            continue;
        }

        LOG("Model binary missing. Regenerating: %s",
            asset.path.c_str());

        std::vector<Mesh> importedMeshes;
        std::string outputBinaryPath;

        if (!ModelImporter::ImportModel(
            asset.path,
            asset.guid,
            assetDatabase,
            importedMeshes,
            outputBinaryPath))
        {
            LOG("ERROR: Could not regenerate model: %s",
                asset.path.c_str());
            return false;
        }

        LOG("Model binary generated successfully: %s",
            outputBinaryPath.c_str());
    }

    // ------------------------------------------------------------
// REGENERATE MISSING TEXTURE BINARIES
// ------------------------------------------------------------

    for (const AssetInfo& asset : assets)
    {
        if (asset.assetType != "texture")
            continue;

        const std::string folderName = asset.guid.substr(0, 2);

        const fs::path binaryPath =
            libraryRoot / "Textures" / folderName /
            (asset.guid + ".texturebin");

        error.clear();

        // Si ya existe, no necesitamos volver a importarla.
        if (fs::is_regular_file(binaryPath, error))
        {
            LOG("Texture binary already exists: %s",
                binaryPath.string().c_str());

            continue;
        }

        LOG("Texture binary missing. Regenerating: %s",
            asset.path.c_str());

        // Importar la textura original utilizando DevIL.
        Texture importedTexture;

        if (!LoadTexture(
            asset.path.c_str(),
            importedTexture))
        {
            LOG("ERROR: Could not import texture: %s",
                asset.path.c_str());

            return false;
        }

        // Guardar en nuestro formato binario.
        std::string outputBinaryPath;

        if (!TextureSerializer::SaveTexture(
            importedTexture,
            asset.guid,
            outputBinaryPath))
        {
            LOG("ERROR: Could not serialize texture: %s",
                asset.path.c_str());

            return false;
        }

        LOG("Texture binary generated successfully: %s",
            outputBinaryPath.c_str());
    }

    // ------------------------------------------------------------
// REGENERATE MISSING PRIMITIVE BINARIES
// ------------------------------------------------------------

    for (const AssetInfo& asset : assets)
    {
        if (asset.assetType != "primitive")
            continue;

        const std::string folderName = asset.guid.substr(0, 2);

        const fs::path binaryPath =
            libraryRoot / "Meshes" / folderName /
            (asset.guid + ".meshbin");

        error.clear();

        // Si ya existe, no necesitamos regenerarla.
        if (fs::is_regular_file(binaryPath, error))
        {
            LOG("Primitive binary already exists: %s",
                binaryPath.string().c_str());

            continue;
        }

        LOG("Primitive binary missing. Regenerating: %s",
            asset.path.c_str());

        // Crear el directorio de destino.
        error.clear();

        fs::create_directories(binaryPath.parent_path(), error);

        if (error)
        {
            LOG("ERROR: Could not create primitive directory: %s",
                error.message().c_str());

            return false;
        }

        // Copiar el archivo .primitive al formato de Library.
        error.clear();

        fs::copy_file(
            asset.path,
            binaryPath,
            fs::copy_options::overwrite_existing,
            error
        );

        if (error)
        {
            LOG("ERROR: Could not regenerate primitive: %s",
                error.message().c_str());

            return false;
        }

        LOG("Primitive binary generated successfully: %s",
            binaryPath.string().c_str());
    }

    LOG("ResourceManager initialized successfully");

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
        aiProcess_Triangulate |
        aiProcess_TransformUVCoords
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

    if (IsInsideAssetsDirectory(modelPath, assetsRoot))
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

    if (IsInsideAssetsDirectory(modelPath, assetsRoot))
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
            LOG("Asset not found in database. Refreshing...");

            if (!assetDatabase.Refresh(assetsRoot.string()))
            {
                LOG("ERROR: Could not refresh AssetDatabase");
                aiReleaseImport(scene);
                return false;
            }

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

            aiReleaseImport(scene);
            return false;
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

    LOG("========== RESOURCE MANAGER SCENE DEBUG ==========");
    LOG("Scene pointer: %p", static_cast<void*>(&engineScene));
    LOG("Model pointer: %p", static_cast<void*>(&modelObject));

    const auto& roots = engineScene->GetRootObjects();

    LOG("Root objects count: %d", static_cast<int>(roots.size()));

    if (!roots.empty())
    {
        GameObject* root = roots.front().get();

        LOG("Root name: %s", root->GetName().c_str());
        LOG("Root pointer: %p", static_cast<void*>(root));
        LOG(
            "Root children AFTER CreateGameObject: %d",
            static_cast<int>(root->GetChildren().size())
        );
    }

    LOG("Model name: %s", modelObject.GetName().c_str());
    LOG("========== END RESOURCE MANAGER DEBUG ==========");


    LOG(
        "Created model GameObject: %s | UID: %s",
        modelObject.GetName().c_str(),
        modelObject.GetUID().c_str()
    );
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
            std::vector<GLuint> indices;

            for (GLuint j = 0; j < ai_mesh->mNumFaces; ++j)
            {
                const aiFace& face = ai_mesh->mFaces[j];

                if (face.mNumIndices < 3)
                {
                    LOG(
                        "WARNING: Mesh %d face %d ignored: only %d indices",
                        i,
                        j,
                        face.mNumIndices
                    );

                    continue;
                }

                // Comprobar que todos los índices apuntan
                // a vértices existentes.
                bool validFace = true;

                for (GLuint k = 0; k < face.mNumIndices; ++k)
                {
                    if (face.mIndices[k] >= ai_mesh->mNumVertices)
                    {
                        validFace = false;
                        break;
                    }
                }

                if (!validFace)
                {
                    LOG(
                        "WARNING: Mesh %d face %d has invalid vertex indices",
                        i,
                        j
                    );

                    continue;
                }

                // Triangular la cara mediante triangle fan.
                // Para triángulos normales genera exactamente
                // el mismo resultado.
                for (GLuint k = 1; k < face.mNumIndices - 1; ++k)
                {
                    indices.push_back(face.mIndices[0]);
                    indices.push_back(face.mIndices[k]);
                    indices.push_back(face.mIndices[k + 1]);
                }
            }

            mesh.num_indices = static_cast<GLuint>(indices.size());

            if (mesh.num_indices > 0)
            {
                mesh.indices = new GLuint[mesh.num_indices];

                memcpy(
                    mesh.indices,
                    indices.data(),
                    mesh.num_indices * sizeof(GLuint)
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
            LOG("WARNING: Mesh %d has no faces", i);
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

        // Registrar la referencia persistente del submesh.
        if (!modelGUID.empty())
        {
            if (!RegisterMesh(modelGUID, i, meshIndex))
            {
                LOG(
                    "ERROR: Could not register imported mesh. GUID: %s | Submesh: %u",
                    modelGUID.c_str(),
                    i
                );

                aiReleaseImport(scene);
                return false;
            }
        }

        GameObject& meshObject =
            modelObject.CreateChild(meshName);

        Component& component =
            meshObject.CreateComponent(ComponentType::MeshRenderer);

        auto* meshRenderer =
            static_cast<MeshRenderer*>(&component);

        meshRenderer->SetModelReference(modelGUID, i);
        meshRenderer->SetMeshIndex(meshIndex);

        // --------------------------------------------------------
        // CALCULAR AABB LOCAL DEL MESH
        // --------------------------------------------------------

        const Mesh& storedMesh = meshes[meshIndex];

        AABB localBounds;
        localBounds.Clear();

        if (storedMesh.vertices != nullptr &&
            storedMesh.num_vertices > 0)
        {
            for (GLuint vertex = 0;
                vertex < storedMesh.num_vertices;
                ++vertex)
            {
                const std::size_t offset =
                    static_cast<std::size_t>(vertex) * 5;

                const glm::vec3 position(
                    storedMesh.vertices[offset],
                    storedMesh.vertices[offset + 1],
                    storedMesh.vertices[offset + 2]
                );

                localBounds.Encapsulate(position);
            }
        }

        meshRenderer->SetLocalBounds(localBounds);

        LOG(
            "Mesh local bounds: %s | Valid: %s",
            storedMesh.name.c_str(),
            localBounds.valid ? "YES" : "NO"
        );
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

// ============================================================
// LOAD MODEL FROM LIBRARY
// Carga un modelo desde nuestro formato binario.
// No utiliza Assimp.
// ============================================================


bool ResourceManager::LoadModelFromLibrary(
    const std::string& modelGUID,
    const std::string& modelName)
{
    LOG("Loading model from Library: %s", modelGUID.c_str());

    // --------------------------------------------------------
    // VALIDAR GUID
    // --------------------------------------------------------

    if (!IsValidGUID(modelGUID))
    {
        LOG("ERROR: Invalid model GUID: %s", modelGUID.c_str());
        return false;
    }

    // --------------------------------------------------------
    // OBTENER ESCENA ACTIVA
    // --------------------------------------------------------

    auto engineScene = Engine::GetInstance().scene;

    if (!engineScene)
    {
        LOG("ERROR: No active Scene available");
        return false;
    }

    // --------------------------------------------------------
    // CREAR INSTANCIA DEL MODELO
    // --------------------------------------------------------

    auto InstantiateModel = [&]() -> bool
        {
            auto registered = meshRegistry.find(modelGUID);

            if (registered == meshRegistry.end() ||
                registered->second.empty())
            {
                LOG("ERROR: Model meshes are not registered: %s",
                    modelGUID.c_str());

                return false;
            }

            const std::vector<std::size_t>& registeredMeshes =
                registered->second;

            // Comprobar todos los índices antes de crear objetos.
            for (std::size_t i = 0; i < registeredMeshes.size(); ++i)
            {
                const std::size_t meshIndex = registeredMeshes[i];

                if (meshIndex == InvalidMeshIndex ||
                    meshIndex >= meshes.size())
                {
                    LOG(
                        "ERROR: Invalid mesh reference. GUID: %s | Submesh: %zu",
                        modelGUID.c_str(),
                        i
                    );

                    return false;
                }
            }

            // Crear GameObject raíz del modelo.
            GameObject& modelObject =
                engineScene->CreateGameObject(modelName);

            LOG("Created model GameObject: %s",
                modelName.c_str());

            // Crear un hijo por cada submesh.
            for (std::size_t i = 0; i < registeredMeshes.size(); ++i)
            {
                const std::size_t meshIndex = registeredMeshes[i];

                const Mesh& mesh = meshes[meshIndex];

                GameObject& meshObject =
                    modelObject.CreateChild(mesh.name);

                Component& component =
                    meshObject.CreateComponent(ComponentType::MeshRenderer);

                auto* meshRenderer =
                    static_cast<MeshRenderer*>(&component);

                meshRenderer->SetModelReference(modelGUID, i);
                meshRenderer->SetMeshIndex(meshIndex);

                // ------------------------------------------------
                // CALCULAR AABB LOCAL DEL MESH
                // ------------------------------------------------

                AABB localBounds;
                localBounds.Clear();

                if (mesh.vertices != nullptr && mesh.num_vertices > 0)
                {
                    for (GLuint vertex = 0;
                        vertex < mesh.num_vertices;
                        ++vertex)
                    {
                        const std::size_t offset =
                            static_cast<std::size_t>(vertex) * 5;

                        glm::vec3 position(
                            mesh.vertices[offset],
                            mesh.vertices[offset + 1],
                            mesh.vertices[offset + 2]
                        );

                        localBounds.Encapsulate(position);
                    }
                }

                meshRenderer->SetLocalBounds(localBounds);

                LOG(
                    "Mesh local bounds: %s | Valid: %s",
                    mesh.name.c_str(),
                    localBounds.valid ? "YES" : "NO"
                );

                LOG(
                    "Created MeshRenderer: %s | Submesh: %zu | Mesh index: %zu",
                    mesh.name.c_str(),
                    i,
                    meshIndex
                );
            }

            // ----------------------------------------------------
            // ACTUALIZAR AABB DEL MODELO
            // ----------------------------------------------------

            modelObject.UpdateWorldAABB();

            LOG(
                "Model instance created successfully: %s | Children: %zu",
                modelName.c_str(),
                registeredMeshes.size()
            );

            LOG(
                "Model world AABB valid: %s",
                modelObject.GetWorldAABB().valid ? "YES" : "NO"
            );

            return true;
        };

    // --------------------------------------------------------
    // COMPROBAR SI EL MODELO YA ESTÁ CARGADO
    // --------------------------------------------------------

    auto registered = meshRegistry.find(modelGUID);

    if (registered != meshRegistry.end() &&
        !registered->second.empty())
    {
        bool alreadyLoaded = true;

        for (std::size_t meshIndex : registered->second)
        {
            if (meshIndex == InvalidMeshIndex ||
                meshIndex >= meshes.size())
            {
                alreadyLoaded = false;
                break;
            }
        }

        if (alreadyLoaded)
        {
            LOG("Model already loaded in ResourceManager: %s",
                modelGUID.c_str());

            // Los meshes ya existen en memoria.
            // Solo necesitamos crear una nueva instancia en la escena.
            return InstantiateModel();
        }
    }

    // --------------------------------------------------------
    // CONSTRUIR RUTA DEL BINARIO
    // --------------------------------------------------------

    const std::string folderName = modelGUID.substr(0, 2);

    const std::filesystem::path binaryPath =
        libraryRoot /
        "Meshes" /
        folderName /
        (modelGUID + ".meshbin");

    LOG("Binary path: %s", binaryPath.string().c_str());

    // --------------------------------------------------------
    // ABRIR ARCHIVO
    // --------------------------------------------------------

    std::ifstream file(
        binaryPath,
        std::ios::binary | std::ios::in
    );

    if (!file.is_open())
    {
        LOG("ERROR: Could not open mesh binary: %s",
            binaryPath.string().c_str());

        return false;
    }

    // --------------------------------------------------------
    // OBTENER TAMAÑO DEL ARCHIVO
    // --------------------------------------------------------

    file.seekg(0, std::ios::end);

    const std::streamoff fileSize = file.tellg();

    if (fileSize < 0)
    {
        LOG("ERROR: Could not determine binary file size");
        return false;
    }

    file.seekg(0, std::ios::beg);

    uint64_t remaining = static_cast<uint64_t>(fileSize);

    // --------------------------------------------------------
    // LEER MAGIC NUMBER
    // --------------------------------------------------------

    char magic[8] = {};

    if (!ReadBytes(file, magic, sizeof(magic), remaining))
    {
        LOG("ERROR: Could not read mesh binary header");
        return false;
    }

    if (std::memcmp(magic, MESH_MAGIC, sizeof(MESH_MAGIC)) != 0)
    {
        LOG("ERROR: Invalid mesh binary format");
        return false;
    }

    // --------------------------------------------------------
    // LEER VERSION
    // --------------------------------------------------------

    uint32_t version = 0;

    if (!ReadValue(file, version, remaining))
    {
        LOG("ERROR: Could not read mesh format version");
        return false;
    }

    if (version != MESH_FORMAT_VERSION)
    {
        LOG("ERROR: Unsupported mesh format version: %u", version);
        return false;
    }

    // --------------------------------------------------------
    // LEER CANTIDAD DE MESHES
    // --------------------------------------------------------

    uint32_t meshCount = 0;

    if (!ReadValue(file, meshCount, remaining))
    {
        LOG("ERROR: Could not read mesh count");
        return false;
    }

    if (meshCount == 0)
    {
        LOG("ERROR: Binary contains no meshes");
        return false;
    }

    if (meshCount > remaining / 32)
    {
        LOG("ERROR: Invalid mesh count in binary");
        return false;
    }

    LOG("Binary contains %u meshes", meshCount);

    // --------------------------------------------------------
    // LEER MESHES
    // --------------------------------------------------------

    std::vector<Mesh> loadedMeshes;
    loadedMeshes.reserve(meshCount);

    for (uint32_t i = 0; i < meshCount; ++i)
    {
        Mesh mesh;

        // Nombre
        if (!ReadString(file, mesh.name, remaining))
        {
            LOG("ERROR: Could not read mesh name: %u", i);
            return false;
        }

        // Cantidades
        uint32_t vertexCount = 0;
        uint32_t indexCount = 0;

        if (!ReadValue(file, vertexCount, remaining) ||
            !ReadValue(file, indexCount, remaining))
        {
            LOG("ERROR: Could not read mesh counts: %u", i);
            return false;
        }

        if (vertexCount == 0 && indexCount > 0)
        {
            LOG("ERROR: Mesh has indices but no vertices: %u", i);
            return false;
        }

        if (vertexCount >
            (std::numeric_limits<size_t>::max)() /
            (5 * sizeof(float)))
        {
            LOG("ERROR: Vertex count is too large");
            return false;
        }

        if (indexCount >
            (std::numeric_limits<size_t>::max)() /
            sizeof(GLuint))
        {
            LOG("ERROR: Index count is too large");
            return false;
        }

        mesh.num_vertices = vertexCount;
        mesh.num_indices = indexCount;

        // Color difuso
        float diffuseColor[4] = {};

        if (!ReadBytes(
            file,
            diffuseColor,
            sizeof(diffuseColor),
            remaining))
        {
            LOG("ERROR: Could not read mesh material: %u", i);
            return false;
        }

        mesh.diffuseColor = glm::vec4(
            diffuseColor[0],
            diffuseColor[1],
            diffuseColor[2],
            diffuseColor[3]
        );

        // Textura
        if (!ReadString(
            file,
            mesh.diffuseTexture,
            remaining))
        {
            LOG("ERROR: Could not read mesh texture: %u", i);
            return false;
        }

        // Vértices: XYZ + UV
        const size_t vertexDataSize =
            static_cast<size_t>(vertexCount) *
            5 *
            sizeof(float);

        if (vertexDataSize > remaining)
        {
            LOG("ERROR: Invalid vertex data size: %u", i);
            return false;
        }

        if (vertexCount > 0)
        {
            mesh.vertices = new float[
                static_cast<size_t>(vertexCount) * 5
            ];

            if (!ReadBytes(
                file,
                mesh.vertices,
                vertexDataSize,
                remaining))
            {
                LOG("ERROR: Could not read vertices: %u", i);
                return false;
            }
        }

        // Índices
        const size_t indexDataSize =
            static_cast<size_t>(indexCount) *
            sizeof(GLuint);

        if (indexDataSize > remaining)
        {
            LOG("ERROR: Invalid index data size: %u", i);
            return false;
        }

        if (indexCount > 0)
        {
            mesh.indices = new GLuint[indexCount];

            if (!ReadBytes(
                file,
                mesh.indices,
                indexDataSize,
                remaining))
            {
                LOG("ERROR: Could not read indices: %u", i);
                return false;
            }

            for (uint32_t j = 0; j < indexCount; ++j)
            {
                if (mesh.indices[j] >= vertexCount)
                {
                    LOG(
                        "ERROR: Invalid index in mesh %u at position %u",
                        i,
                        j
                    );

                    return false;
                }
            }
        }

        LOG(
            "Mesh loaded: %s | Vertices: %u | Indices: %u",
            mesh.name.c_str(),
            vertexCount,
            indexCount
        );

        loadedMeshes.push_back(std::move(mesh));
    }

    // --------------------------------------------------------
    // COMPROBAR QUE SE HA LEÍDO TODO EL ARCHIVO
    // --------------------------------------------------------

    if (remaining != 0)
    {
        LOG("ERROR: Unexpected remaining data in mesh binary: %llu",
            static_cast<unsigned long long>(remaining));

        return false;
    }

    file.close();

    // --------------------------------------------------------
    // AÑADIR MESHES AL RESOURCE MANAGER
    // --------------------------------------------------------

    const std::size_t firstMeshIndex = meshes.size();
    const std::size_t loadedMeshCount = loadedMeshes.size();

    for (Mesh& mesh : loadedMeshes)
    {
        meshes.push_back(std::move(mesh));
    }

    // --------------------------------------------------------
    // REGISTRAR REFERENCIAS GUID + SUBMESH
    // --------------------------------------------------------

    for (std::size_t i = 0; i < loadedMeshCount; ++i)
    {
        const std::size_t meshIndex = firstMeshIndex + i;

        if (!RegisterMesh(modelGUID, i, meshIndex))
        {
            LOG(
                "ERROR: Could not register mesh reference. GUID: %s | Submesh: %zu",
                modelGUID.c_str(),
                i
            );

            return false;
        }
    }

    LOG(
        "Model loaded successfully from Library: %s",
        modelGUID.c_str()
    );

    LOG(
        "Loaded %zu meshes. Total meshes in ResourceManager: %zu",
        loadedMeshCount,
        meshes.size()
    );

    // Crear la instancia del modelo en la escena.
    return InstantiateModel();
}


bool ResourceManager::LoadTextureFromLibrary(
    const std::string& textureGUID,
    Texture& texture)
{
    if (!IsValidGUID(textureGUID))
    {
        LOG(
            "ERROR: Invalid texture GUID: %s",
            textureGUID.c_str()
        );

        return false;
    }

    std::string inputPath;

    LOG(
        "Loading texture from Library: %s",
        textureGUID.c_str()
    );

    if (!TextureSerializer::LoadTexture(
        textureGUID,
        texture,
        inputPath))
    {
        LOG(
            "ERROR: Could not load texture from Library: %s",
            textureGUID.c_str()
        );

        return false;
    }

    LOG(
        "Texture loaded from Library: %s (%dx%d)",
        inputPath.c_str(),
        texture.width,
        texture.height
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

    if (IsInsideAssetsDirectory(file_path, assetsRoot))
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
    meshRegistry.clear();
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

bool ResourceManager::RegisterMesh(
    const std::string& meshGUID,
    std::size_t subMeshIndex,
    std::size_t meshIndex)
{
    if (!IsValidGUID(meshGUID))
        return false;

    if (meshIndex >= meshes.size())
        return false;

    std::vector<std::size_t>& registeredMeshes =
        meshRegistry[meshGUID];

    if (registeredMeshes.size() <= subMeshIndex)
    {
        registeredMeshes.resize(
            subMeshIndex + 1,
            InvalidMeshIndex
        );
    }

    registeredMeshes[subMeshIndex] = meshIndex;

    return true;
}

const Mesh* ResourceManager::GetMesh(
    const std::string& meshGUID,
    std::size_t subMeshIndex) const
{
    if (!IsValidGUID(meshGUID))
        return nullptr;

    const auto it = meshRegistry.find(meshGUID);

    if (it == meshRegistry.end())
        return nullptr;

    if (subMeshIndex >= it->second.size())
        return nullptr;

    const std::size_t meshIndex =
        it->second[subMeshIndex];

    if (meshIndex == InvalidMeshIndex ||
        meshIndex >= meshes.size())
    {
        return nullptr;
    }

    return &meshes[meshIndex];
}

bool ResourceManager::LoadMeshFromLibrary(
    const std::string& meshGUID,
    std::size_t subMeshIndex,
    std::size_t& outputMeshIndex)
{
    outputMeshIndex = InvalidMeshIndex;

    if (!IsValidGUID(meshGUID))
    {
        LOG("ERROR: Invalid mesh GUID: %s",
            meshGUID.c_str());

        return false;
    }

    // --------------------------------------------------------
    // CARGAR EL MODELO SI TODAVÍA NO ESTÁ EN MEMORIA
    // --------------------------------------------------------

    auto registered = meshRegistry.find(meshGUID);

    if (registered == meshRegistry.end())
    {
        if (!LoadModelFromLibrary(meshGUID, ""))
        {
            LOG(
                "ERROR: Could not load model from Library: %s",
                meshGUID.c_str()
            );

            return false;
        }
    }

    // --------------------------------------------------------
    // RESOLVER SUBMESH
    // --------------------------------------------------------

    registered = meshRegistry.find(meshGUID);

    if (registered == meshRegistry.end() ||
        subMeshIndex >= registered->second.size())
    {
        LOG(
            "ERROR: Submesh not registered. GUID: %s | Submesh: %zu",
            meshGUID.c_str(),
            subMeshIndex
        );

        return false;
    }

    const std::size_t meshIndex =
        registered->second[subMeshIndex];

    if (meshIndex == InvalidMeshIndex ||
        meshIndex >= meshes.size())
    {
        LOG(
            "ERROR: Invalid registered mesh index. GUID: %s | Submesh: %zu",
            meshGUID.c_str(),
            subMeshIndex
        );

        return false;
    }

    outputMeshIndex = meshIndex;

    return true;
}

bool ResourceManager::RegisterPrimitive(
    Mesh&& mesh,
    const std::string& primitiveName,
    std::string& outputGUID,
    std::size_t& outputMeshIndex)
{
    namespace fs = std::filesystem;

    outputGUID.clear();
    outputMeshIndex = (std::numeric_limits<std::size_t>::max)();

    if (primitiveName.empty())
    {
        LOG("ERROR: Primitive name cannot be empty");
        return false;
    }

    // --------------------------------------------------------
    // PREPARAR DIRECTORIO DE PRIMITIVAS
    // --------------------------------------------------------

    const fs::path primitivesDirectory =
        assetsRoot / "Generated" / "Primitives";

    std::error_code error;

    fs::create_directories(primitivesDirectory, error);

    if (error)
    {
        LOG("ERROR: Could not create primitives directory: %s",
            error.message().c_str());
        return false;
    }

    // --------------------------------------------------------
    // CREAR ARCHIVO FUENTE
    // --------------------------------------------------------

    // El GUID se recuperará posteriormente desde su .meta.
    // Utilizamos un nombre temporal para crear primero el meta.

    const std::string primitiveGUID = GenerateGUID();

    const fs::path temporaryPath =
        primitivesDirectory / (primitiveGUID + ".primitive");

    {
        std::ofstream sourceFile(
            temporaryPath,
            std::ios::binary | std::ios::out
        );

        if (!sourceFile.is_open())
        {
            LOG("ERROR: Could not create primitive source file");
            return false;
        }
    }

    // --------------------------------------------------------
    // CREAR META
    // --------------------------------------------------------

    // Crear el meta con el mismo GUID que el nombre del archivo.
    fs::path metaPath = temporaryPath;
    metaPath += ".meta";

    {
        std::ofstream metaFile(metaPath);

        if (!metaFile.is_open())
        {
            LOG("ERROR: Could not create primitive meta file");
            fs::remove(temporaryPath, error);
            return false;
        }

        metaFile << "guid=" << primitiveGUID << "\n";
    }

    const std::map<std::string, std::string> importOptions;

    if (!EnsureMetaFile(
        temporaryPath.string(),
        "primitive",
        "Primitive",
        importOptions))
    {
        LOG("ERROR: Could not create primitive meta");

        fs::remove(temporaryPath, error);
        return false;
    }

    // --------------------------------------------------------
    // REGISTRAR EN ASSET DATABASE
    // --------------------------------------------------------

    if (!assetDatabase.Refresh(assetsRoot.string()))
    {
        LOG("ERROR: Could not refresh AssetDatabase");

        fs::remove(temporaryPath, error);

        fs::path metaPath = temporaryPath;
        metaPath += ".meta";
        fs::remove(metaPath, error);

        return false;
    }

    const AssetInfo* asset =
        assetDatabase.FindByPath(temporaryPath.string());

    if (asset == nullptr || asset->assetType != "primitive")
    {
        LOG("ERROR: Primitive was not registered correctly");

        fs::remove(temporaryPath, error);

        fs::path metaPath = temporaryPath;
        metaPath += ".meta";
        fs::remove(metaPath, error);

        return false;
    }

    // --------------------------------------------------------
    // PREPARAR MESH
    // --------------------------------------------------------

    mesh.name = primitiveName;

    const std::size_t meshIndex = meshes.size();

    meshes.push_back(std::move(mesh));

    // --------------------------------------------------------
    // SERIALIZAR EN LIBRARY
    // --------------------------------------------------------

    std::string binaryPath;

    if (!MeshSerializer::SaveModel(
        meshes,
        meshIndex,
        primitiveGUID,
        binaryPath))
    {
        LOG("ERROR: Could not serialize primitive: %s",
            primitiveName.c_str());

        meshes.pop_back();

        fs::path metaPath = temporaryPath;
        metaPath += ".meta";

        fs::remove(temporaryPath, error);
        fs::remove(metaPath, error);

        assetDatabase.Refresh(assetsRoot.string());

        return false;
    }

    LOG("Current working directory: %s",
        std::filesystem::current_path().string().c_str());

    LOG("Primitive binary output path: %s",
        binaryPath.c_str());

    // --------------------------------------------------------
    // COPIAR BINARIO A ASSETS
    // --------------------------------------------------------

    fs::copy_file(
        binaryPath,
        temporaryPath,
        fs::copy_options::overwrite_existing,
        error
    );

    if (error)
    {
        LOG("ERROR: Could not copy primitive source file: %s",
            error.message().c_str());

        meshes.pop_back();

        fs::remove(temporaryPath, error);

        fs::path metaPath = temporaryPath;
        metaPath += ".meta";
        fs::remove(metaPath, error);

        assetDatabase.Refresh(assetsRoot.string());

        return false;
    }

    LOG("Primitive source copied to: %s",
        temporaryPath.string().c_str());
    // --------------------------------------------------------
    // REGISTRAR REFERENCIA DE MALLA
    // --------------------------------------------------------

    if (!RegisterMesh(primitiveGUID, 0, meshIndex))
    {
        LOG("ERROR: Could not register primitive mesh");

        meshes.pop_back();

        fs::remove(temporaryPath, error);

        fs::path metaPath = temporaryPath;
        metaPath += ".meta";
        fs::remove(metaPath, error);

        assetDatabase.Refresh(assetsRoot.string());

        return false;
    }

    outputGUID = primitiveGUID;
    outputMeshIndex = meshIndex;

    LOG(
        "Primitive registered: %s | GUID: %s | Mesh index: %zu",
        primitiveName.c_str(),
        primitiveGUID.c_str(),
        meshIndex
    );

    return true;
}
