// ============================================================
// INCLUDES
// ============================================================

#include "ResourceManager.h"
#include "Render.h"
#include "ModelImporter.h"
#include "TextureSerializer.h"
#include "Components/TextureComponent.h"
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
#include <functional>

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

    constexpr uint32_t MESH_FORMAT_VERSION = 2;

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

    void FlipTexturePixels(
        Texture& texture,
        bool flipX,
        bool flipY)
    {
        if (texture.pixels.empty() ||
            texture.width <= 0 ||
            texture.height <= 0 ||
            texture.channels <= 0)
        {
            return;
        }

        const size_t width =
            static_cast<size_t>(texture.width);

        const size_t height =
            static_cast<size_t>(texture.height);

        const size_t channels =
            static_cast<size_t>(texture.channels);

        const size_t rowSize = width * channels;

        if (flipX)
        {
            for (size_t y = 0; y < height; ++y)
            {
                for (size_t x = 0; x < width / 2; ++x)
                {
                    const size_t left = y * rowSize + x * channels;
                    const size_t right =
                        y * rowSize + (width - 1 - x) * channels;

                    for (size_t c = 0; c < channels; ++c)
                    {
                        std::swap(
                            texture.pixels[left + c],
                            texture.pixels[right + c]
                        );
                    }
                }
            }
        }

        if (flipY)
        {
            for (size_t y = 0; y < height / 2; ++y)
            {
                const size_t opposite = height - 1 - y;

                for (size_t x = 0; x < rowSize; ++x)
                {
                    std::swap(
                        texture.pixels[y * rowSize + x],
                        texture.pixels[opposite * rowSize + x]
                    );
                }
            }
        }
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
    namespace fs = std::filesystem;

    // --------------------------------------------------------
    // 1. VALIDAR RUTA
    // --------------------------------------------------------

    if (file_path == nullptr || file_path[0] == '\0')
    {
        LOG("ERROR: LoadModel received an empty path");
        return false;
    }

    const fs::path modelFile(file_path);

    std::error_code error;

    if (!fs::exists(modelFile, error) ||
        !fs::is_regular_file(modelFile, error))
    {
        LOG("ERROR: Model file does not exist: %s", file_path);
        return false;
    }

    const std::string modelPath = modelFile.string();
    const std::string modelName = modelFile.stem().string();

    if (modelName.empty())
    {
        LOG("ERROR: Could not determine model name: %s",
            file_path);
        return false;
    }

    LOG("Loading model: %s", modelPath.c_str());

    // --------------------------------------------------------
    // 2. VALIDAR ESCENA
    // --------------------------------------------------------

    auto engineScene = Engine::GetInstance().scene;

    if (!engineScene)
    {
        LOG("ERROR: No active scene available");
        return false;
    }

    // --------------------------------------------------------
    // 3. EL MODELO DEBE ESTAR DENTRO DE ASSETS
    // --------------------------------------------------------

    if (!IsInsideAssetsDirectory(modelPath, assetsRoot))
    {
        LOG(
            "ERROR: Model must be inside Assets to be registered "
            "and serialized in Library: %s",
            modelPath.c_str()
        );

        return false;
    }

    // --------------------------------------------------------
    // 4. ASEGURAR META
    // --------------------------------------------------------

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
        LOG("ERROR: Could not create model meta: %s",
            modelPath.c_str());

        return false;
    }

    // --------------------------------------------------------
    // 5. OBTENER GUID DEL MODELO
    // --------------------------------------------------------

    const AssetInfo* assetInfo =
        assetDatabase.FindByPath(modelPath);

    if (assetInfo == nullptr)
    {
        LOG("Asset not found. Refreshing AssetDatabase...");

        if (!assetDatabase.Refresh(assetsRoot.string()))
        {
            LOG("ERROR: AssetDatabase refresh failed");
            return false;
        }

        assetInfo = assetDatabase.FindByPath(modelPath);
    }

    if (assetInfo == nullptr)
    {
        LOG("ERROR: Model is not registered: %s",
            modelPath.c_str());

        return false;
    }

    if (assetInfo->assetType != "model" &&
        assetInfo->assetType != "mesh")
    {
        LOG("ERROR: Asset is not a supported model: %s | Type: %s",
            modelPath.c_str(),
            assetInfo->assetType.c_str());

        return false;
    }

    const std::string modelGUID = assetInfo->guid;

    if (!IsValidGUID(modelGUID))
    {
        LOG("ERROR: Invalid model GUID: %s",
            modelGUID.c_str());

        return false;
    }

    // --------------------------------------------------------
    // 6. IMPORTAR CON MODEL IMPORTER
    // --------------------------------------------------------

    std::vector<Mesh> importedMeshes;
    std::string binaryPath;

    LOG("Importing model through ModelImporter...");

    if (!ModelImporter::ImportModel(
        modelPath,
        modelGUID,
        assetDatabase,
        importedMeshes,
        binaryPath))
    {
        LOG("ERROR: ModelImporter failed: %s",
            modelPath.c_str());

        return false;
    }

    if (importedMeshes.empty())
    {
        LOG("ERROR: Model contains no valid meshes: %s",
            modelPath.c_str());

        return false;
    }

    LOG("Imported meshes: %d",
        static_cast<int>(importedMeshes.size()));

    // --------------------------------------------------------
    // 7. AÑADIR MESHES AL RESOURCE MANAGER
    // --------------------------------------------------------

    const std::size_t firstMeshIndex = meshes.size();

    meshes.reserve(firstMeshIndex + importedMeshes.size());

    for (Mesh& mesh : importedMeshes)
    {
        if (mesh.vertices == nullptr ||
            mesh.num_vertices == 0)
        {
            LOG("ERROR: Invalid mesh without vertices: %s",
                mesh.name.c_str());

            meshes.resize(firstMeshIndex);
            meshRegistry.erase(modelGUID);
            return false;
        }

        if (mesh.indices == nullptr ||
            mesh.num_indices == 0)
        {
            LOG("ERROR: Invalid mesh without indices: %s",
                mesh.name.c_str());

            meshes.resize(firstMeshIndex);
            meshRegistry.erase(modelGUID);
            return false;
        }

        const std::size_t meshIndex = meshes.size();

        meshes.push_back(std::move(mesh));

        if (!RegisterMesh(
            modelGUID,
            meshIndex - firstMeshIndex,
            meshIndex))
        {
            LOG("ERROR: Could not register mesh: %s",
                meshes.back().name.c_str());

            meshes.resize(firstMeshIndex);
            meshRegistry.erase(modelGUID);
            return false;
        }
    }

    // --------------------------------------------------------
    // 8. CREAR GAMEOBJECT RAÍZ
    // --------------------------------------------------------

    GameObject& modelObject =
        engineScene->CreateGameObject(modelName);

    LOG("Created model GameObject: %s | GUID: %s",
        modelName.c_str(),
        modelGUID.c_str());

    // --------------------------------------------------------
    // 9. CREAR UN HIJO POR CADA SUBMESH
    // --------------------------------------------------------

    for (std::size_t i = 0;
        i < importedMeshes.size();
        ++i)
    {
        const std::size_t meshIndex =
            firstMeshIndex + i;

        const Mesh& mesh = meshes[meshIndex];

        GameObject& meshObject =
            modelObject.CreateChild(mesh.name);

        Component& component =
            meshObject.CreateComponent(
                ComponentType::MeshRenderer
            );

        auto* meshRenderer =
            static_cast<MeshRenderer*>(&component);

        meshRenderer->SetModelReference(modelGUID, i);
        meshRenderer->SetMeshIndex(meshIndex);

        // ----------------------------------------------------
        // CALCULAR BOUNDS LOCALES
        // ----------------------------------------------------

        AABB localBounds;
        localBounds.Clear();

        for (GLuint vertex = 0;
            vertex < mesh.num_vertices;
            ++vertex)
        {
            const std::size_t offset =
                static_cast<std::size_t>(vertex) * 5;

            const glm::vec3 position(
                mesh.vertices[offset + 0],
                mesh.vertices[offset + 1],
                mesh.vertices[offset + 2]
            );

            localBounds.Encapsulate(position);
        }

        meshRenderer->SetLocalBounds(localBounds);
        meshObject.UpdateWorldAABB();

        const AABB& worldBounds = meshObject.GetOwnWorldAABB();

        LOG(
            "[AABB DEBUG] %s | Local: %s | World: %s",
            mesh.name.c_str(),
            localBounds.valid ? "VALID" : "INVALID",
            worldBounds.valid ? "VALID" : "INVALID"
        );
        LOG(
            "Created submesh: %s | Vertices: %u | Indices: %u | Texture: %s",
            mesh.name.c_str(),
            mesh.num_vertices,
            mesh.num_indices,
            mesh.diffuseTexture.empty()
            ? "NONE"
            : mesh.diffuseTexture.c_str()
        );
    }

    // --------------------------------------------------------
    // 10. RESULTADO
    // --------------------------------------------------------

    LOG("========================================");
    LOG("MODEL LOADED SUCCESSFULLY");
    LOG("Name: %s", modelName.c_str());
    LOG("GUID: %s", modelGUID.c_str());
    LOG("Meshes: %d",
        static_cast<int>(importedMeshes.size()));
    LOG("Library: %s", binaryPath.c_str());
    LOG("========================================");

    return true;
}


// ============================================================
// LOAD MODEL FROM LIBRARY
// Carga un modelo desde nuestro formato binario.
// No utiliza Assimp.
// ============================================================


bool ResourceManager::LoadModelFromLibrary(
    const std::string& modelGUID,
    const std::string& modelName,
    bool createSceneInstance)
{
    LOG("WARNING: LoadModelFromLibrary CALLED | GUID: %s | Name: '%s'",
        modelGUID.c_str(),
        modelName.c_str());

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

    if (createSceneInstance && !engineScene)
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
            LOG("WARNING: Creating model GameObject | Name: '%s'",
                modelName.c_str());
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
                meshObject.UpdateWorldAABB();

                const AABB& worldBounds = meshObject.GetOwnWorldAABB();

                LOG(
                    "[AABB DEBUG] %s | Local: %s | World: %s",
                    mesh.name.c_str(),
                    localBounds.valid ? "VALID" : "INVALID",
                    worldBounds.valid ? "VALID" : "INVALID"
                );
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

            if (!createSceneInstance)
                return true;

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

    if (version != 1 && version != 2)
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


        // --------------------------------------------------------
        // NORMALS
        // Version 2 stores three floats per vertex.
        // Version 1 generates them after reading the indices.
        // --------------------------------------------------------

        if (version >= 2)
        {
            const size_t normalDataSize =
                static_cast<size_t>(vertexCount) *
                3 *
                sizeof(float);

            if (normalDataSize > remaining)
            {
                LOG("ERROR: Invalid normal data size: %u", i);
                return false;
            }

            if (vertexCount > 0)
            {
                mesh.normals = new float[
                    static_cast<size_t>(vertexCount) * 3
                ];

                if (!ReadBytes(
                    file,
                    mesh.normals,
                    normalDataSize,
                    remaining))
                {
                    LOG("ERROR: Could not read normals: %u", i);
                    return false;
                }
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

        // --------------------------------------------------------
        // GENERATE NORMALS FOR LEGACY VERSION 1
        // --------------------------------------------------------

        if (version == 1)
        {
            if (!mesh.GenerateNormals())
            {
                LOG(
                    "ERROR: Could not generate normals for mesh %u",
                    i
                );

                return false;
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

    // Crear una instancia únicamente cuando se solicite.
    if (createSceneInstance)
        return InstantiateModel();

    return true;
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
    Texture& texture,
    const std::map<std::string, std::string>* optionsOverride)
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
    
    texture.width = ilGetInteger(IL_IMAGE_WIDTH);
    texture.height = ilGetInteger(IL_IMAGE_HEIGHT);
    texture.channels = 4;

    const size_t size =
        static_cast<size_t>(texture.width) *
        static_cast<size_t>(texture.height) * 4;

    texture.pixels.resize(size);

    memcpy(texture.pixels.data(), ilGetData(), size);

    bool flipX = false;
    bool flipY = true;

    // Primero utilizamos las opciones temporales del preview.
    if (optionsOverride != nullptr)
    {
        auto xIt = optionsOverride->find(
            "option.flip_horizontal"
        );

        if (xIt != optionsOverride->end())
            flipX = xIt->second == "true";

        auto yIt = optionsOverride->find(
            "option.flip_vertical"
        );

        if (yIt != optionsOverride->end())
            flipY = yIt->second == "true";
    }
    else if (IsInsideAssetsDirectory(file_path, assetsRoot))
    {
        // Si no hay override, mantenemos el comportamiento habitual.
        const AssetInfo* asset =
            assetDatabase.FindByPath(file_path);

        if (asset != nullptr)
        {
            auto xIt = asset->importOptions.find(
                "option.flip_horizontal"
            );

            if (xIt != asset->importOptions.end())
                flipX = xIt->second == "true";

            auto yIt = asset->importOptions.find(
                "option.flip_vertical"
            );

            if (yIt != asset->importOptions.end())
                flipY = yIt->second == "true";
        }
    }

    FlipTexturePixels(texture, flipX, flipY);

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
        if (!LoadModelFromLibrary(meshGUID, "", false))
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

bool ResourceManager::ReimportAsset(
    const std::string& assetPath)
{
    const AssetInfo* foundAsset =
        assetDatabase.FindByPath(assetPath);

    if (foundAsset == nullptr)
    {
        LOG("ERROR: Asset not found: %s", assetPath.c_str());
        return false;
    }

    // Copiar la información porque la base de datos puede actualizarse.
    const AssetInfo asset = *foundAsset;

    namespace fs = std::filesystem;

    const std::string folderName = asset.guid.substr(0, 2);

    fs::path binaryPath;

    if (asset.assetType == "model")
    {
        binaryPath =
            libraryRoot / "Meshes" / folderName /
            (asset.guid + ".meshbin");
    }
    else if (asset.assetType == "texture")
    {
        binaryPath =
            libraryRoot / "Textures" / folderName /
            (asset.guid + ".texturebin");

    }
    else
    {
        LOG("ERROR: Unsupported asset type for reimport");
        return false;
    }

    if (Engine::GetInstance().render != nullptr)
    {
        Engine::GetInstance().render->InvalidateTexture(asset.guid);
    }
    std::error_code error;

    fs::remove(binaryPath, error);

    if (error)
    {
        LOG("ERROR: Could not remove old Library binary: %s",
            error.message().c_str());

        return false;
    }

    if (asset.assetType == "model")
    {
        std::vector<Mesh> importedMeshes;
        std::string outputPath;

        if (!ModelImporter::ImportModel(
            asset.path,
            asset.guid,
            assetDatabase,
            importedMeshes,
            outputPath))
        {
            LOG("ERROR: Model reimport failed: %s",
                asset.path.c_str());

            return false;
        }

        if (importedMeshes.empty())
        {
            LOG("ERROR: Reimported model contains no meshes");
            return false;
        }

        // -----------------------------------------------
        // ACTUALIZAR LOS MESHES EN MEMORIA
        // -----------------------------------------------

        const std::size_t firstMeshIndex = meshes.size();
        const std::size_t importedMeshCount = importedMeshes.size();

        // Sustituir el registro GUID -> submeshes.
        meshRegistry.erase(asset.guid);

        for (std::size_t i = 0; i < importedMeshCount; ++i)
        {
            meshes.push_back(std::move(importedMeshes[i]));

            const std::size_t newMeshIndex = meshes.size() - 1;

            if (!RegisterMesh(
                asset.guid,
                i,
                newMeshIndex))
            {
                LOG("ERROR: Could not register reimported mesh");
                return false;
            }
        }

        LOG(
            "Model meshes updated in memory: %zu -> %zu",
            firstMeshIndex,
            meshes.size()
        );

        // -----------------------------------------------
        // ACTUALIZAR LOS GAMEOBJECTS QUE USAN EL MODELO
        // -----------------------------------------------

        auto scene = Engine::GetInstance().scene;

        if (scene != nullptr)
        {
            std::function<void(GameObject&)> updateObject;

            updateObject = [&](GameObject& object)
                {
                    Component* component =
                        object.GetComponent(ComponentType::MeshRenderer);

                    if (component != nullptr)
                    {
                        auto* renderer =
                            static_cast<MeshRenderer*>(component);

                        if (renderer->GetModelGUID() == asset.guid)
                        {
                            const std::size_t subMeshIndex =
                                renderer->GetSubMeshIndex();

                            if (subMeshIndex < importedMeshCount)
                            {
                                const std::size_t newMeshIndex =
                                    meshRegistry[asset.guid][subMeshIndex];

                                renderer->SetMeshIndex(newMeshIndex);

                                // Recalcular los bounds locales.
                                const Mesh& mesh = meshes[newMeshIndex];

                                AABB localBounds;
                                localBounds.Clear();

                                if (mesh.vertices != nullptr &&
                                    mesh.num_vertices > 0)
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

                                renderer->SetLocalBounds(localBounds);
                            }
                            else
                            {
                                LOG(
                                    "WARNING: Reimport changed submesh count. "
                                    "Object '%s' references a missing submesh.",
                                    object.GetName().c_str()
                                );
                            }
                        }
                    }

                    // Actualizar primero los hijos.
                    for (const auto& child : object.GetChildren())
                    {
                        if (child)
                            updateObject(*child);
                    }

                    object.UpdateWorldAABB();
                };

            for (const auto& root : scene->GetRootObjects())
            {
                if (root)
                    updateObject(*root);
            }

            // Los bounds han cambiado: reconstruir el Octree.
            scene->RebuildOctree();
        }
    }
    else
    {
        Texture importedTexture;

        if (!LoadTexture(
            asset.path.c_str(),
            importedTexture))
        {
            LOG("ERROR: Texture reimport failed: %s",
                asset.path.c_str());

            return false;
        }

        std::string outputPath;

        if (!TextureSerializer::SaveTexture(
            importedTexture,
            asset.guid,
            outputPath))
        {
            LOG("ERROR: Could not save reimported texture");
            return false;
        }
    }

    LOG("Asset reimported successfully: %s", asset.path.c_str());

    return true;
}


bool ResourceManager::DeleteAsset(
    const std::string& assetPath)
{
    namespace fs = std::filesystem;

    // --------------------------------------------------------
    // VALIDAR RUTA DEL ASSET
    // --------------------------------------------------------

    std::error_code error;

    const fs::path absolutePath =
        fs::absolute(assetPath, error).lexically_normal();

    if (error || !IsInsideAssetsDirectory(
        absolutePath.string(),
        assetsRoot))
    {
        LOG("ERROR: Cannot delete asset outside Assets: %s",
            assetPath.c_str());

        return false;
    }

    // --------------------------------------------------------
    // BUSCAR ASSET EN DATABASE
    // --------------------------------------------------------

    const AssetInfo* foundAsset =
        assetDatabase.FindByPath(absolutePath.string());

    if (foundAsset == nullptr)
    {
        LOG("ERROR: Asset not registered: %s",
            absolutePath.string().c_str());

        return false;
    }

    // Copiar los datos antes de modificar AssetDatabase.
    const AssetInfo asset = *foundAsset;

    if (asset.guid.empty() || asset.guid.size() < 2)
    {
        LOG("ERROR: Invalid asset GUID");

        return false;
    }

    LOG("Deleting asset: %s | GUID: %s",
        asset.path.c_str(),
        asset.guid.c_str());

    // --------------------------------------------------------
    // DETERMINAR ARCHIVO BINARIO DE LIBRARY
    // --------------------------------------------------------

    const std::string folderName =
        asset.guid.substr(0, 2);

    fs::path libraryBinaryPath;

    if (asset.assetType == "model" ||
        asset.assetType == "primitive")
    {
        libraryBinaryPath =
            libraryRoot / "Meshes" / folderName /
            (asset.guid + ".meshbin");
    }
    else if (asset.assetType == "texture")
    {
        libraryBinaryPath =
            libraryRoot / "Textures" / folderName /
            (asset.guid + ".texturebin");
    }

    // --------------------------------------------------------
    // ELIMINAR ARCHIVO ORIGINAL
    // --------------------------------------------------------

    error.clear();

    const bool sourceRemoved =
        fs::remove(absolutePath, error);

    if (error || !sourceRemoved)
    {
        LOG("ERROR: Could not delete asset source: %s",
            absolutePath.string().c_str());

        return false;
    }

    // --------------------------------------------------------
    // ELIMINAR META
    // --------------------------------------------------------

    fs::path metaPath = absolutePath;
    metaPath += ".meta";

    error.clear();

    fs::remove(metaPath, error);

    if (error)
    {
        LOG("WARNING: Could not delete asset meta: %s",
            error.message().c_str());
    }

    // --------------------------------------------------------
    // ELIMINAR BINARIO DE LIBRARY
    // --------------------------------------------------------

    if (!libraryBinaryPath.empty())
    {
        error.clear();

        fs::remove(libraryBinaryPath, error);

        if (error)
        {
            LOG("WARNING: Could not delete Library binary: %s",
                error.message().c_str());
        }
        else
        {
            LOG("Library binary deleted: %s",
                libraryBinaryPath.string().c_str());
        }
    }

    // --------------------------------------------------------
    // LIMPIAR REGISTRO DE MALLAS
    // --------------------------------------------------------

    if (asset.assetType == "model" ||
        asset.assetType == "primitive")
    {
        meshRegistry.erase(asset.guid);
    }

    // --------------------------------------------------------
    // LIMPIAR CACHES DE RENDER
    // --------------------------------------------------------

    if (Engine::GetInstance().render != nullptr)
    {
        Engine::GetInstance().render->InvalidateAssetPreview(
            absolutePath.string(),
            asset.guid
        );
    }

    // --------------------------------------------------------
    // ACTUALIZAR ASSET DATABASE
    // --------------------------------------------------------

    if (!assetDatabase.Refresh(assetsRoot.string()))
    {
        LOG("ERROR: Could not refresh AssetDatabase after deletion");
        return false;
    }

    LOG("Asset deleted successfully: %s",
        asset.path.c_str());

    return true;
}

void ResourceManager::RegisterResourceUser(
    const std::string& guid,
    const std::string& resourceName,
    const std::string& resourceType,
    const std::string& gameObjectUID)
{
    if (guid.empty() || gameObjectUID.empty())
        return;

    ResourceReference& reference = resourceReferences[guid];

    reference.guid = guid;
    reference.resourceName = resourceName;
    reference.resourceType = resourceType;

    // unordered_set evita contar dos veces
    // al mismo GameObject para el mismo recurso.
    reference.users.insert(gameObjectUID);
}


void ResourceManager::UnregisterResourceUser(
    const std::string& guid,
    const std::string& gameObjectUID)
{
    auto it = resourceReferences.find(guid);

    if (it == resourceReferences.end())
        return;

    it->second.users.erase(gameObjectUID);

    if (it->second.users.empty())
        resourceReferences.erase(it);
}


void ResourceManager::ClearResourceUsers()
{
    resourceReferences.clear();
}


const std::unordered_map<std::string, ResourceReference>&
ResourceManager::GetResourceReferences() const
{
    return resourceReferences;
}


void ResourceManager::RebuildResourceReferences(const Scene& scene)
{
    ClearResourceUsers();

    std::function<void(const GameObject&)> collectReferences;

    collectReferences = [&](const GameObject& object)
    {
        const std::string& objectUID = object.GetUID();

        for (const auto& component : object.GetComponents())
        {
            if (!component)
                continue;

            // ----------------------------------------
            // MESH / MODEL
            // ----------------------------------------

            if (component->GetType() == ComponentType::MeshRenderer)
            {
                const auto* meshRenderer =
                    static_cast<const MeshRenderer*>(component.get());

                const std::string& guid =
                    meshRenderer->GetModelGUID();

                if (!guid.empty())
                {
                    std::string resourceName = guid;
                    const AssetInfo* asset =
                        assetDatabase.FindByGUID(guid);

                    if (asset != nullptr)
                    {
                        resourceName =
                            std::filesystem::path(asset->path)
                            .stem().string();
                    }

                    RegisterResourceUser(
                        guid,
                        resourceName,
                        "Model",
                        objectUID
                    );
                }
            }

            // ----------------------------------------
            // TEXTURE
            // ----------------------------------------

            else if (component->GetType() == ComponentType::Texture)
            {
                const auto* textureComponent =
                    static_cast<const TextureComponent*>(component.get());

                const std::string& guid =
                    textureComponent->GetTextureGUID();

                if (!guid.empty())
                {
                    std::string resourceName = guid;
                    const AssetInfo* asset =
                        assetDatabase.FindByGUID(guid);

                    if (asset != nullptr)
                    {
                        resourceName =
                            std::filesystem::path(asset->path)
                            .stem().string();
                    }

                    RegisterResourceUser(
                        guid,
                        resourceName,
                        "Texture",
                        objectUID
                    );
                }
            }
        }

        // Recorrer también los hijos.
        for (const auto& child : object.GetChildren())
        {
            if (child)
                collectReferences(*child);
        }
    };

    for (const auto& root : scene.GetRootObjects())
    {
        if (root)
            collectReferences(*root);
    }
}