
#include "AssetDatabase.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <random>
#include <array>
#include <cstdint>
#include <cctype>
#include <iostream>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
    // ------------------------------------------------------------
    // Determinar el tipo de asset según su extensión.
    // ------------------------------------------------------------

    std::string GetAssetType(const std::string& extension)
    {
        std::string ext = extension;

        for (char& c : ext)
            c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(c))
                );

        if (ext == ".fbx" || ext == ".obj" ||
            ext == ".gltf" || ext == ".glb" ||
            ext == ".dae" || ext == ".3ds")
        {
            return "model";
        }

        if (ext == ".png" || ext == ".jpg" ||
            ext == ".jpeg" || ext == ".tga" ||
            ext == ".bmp" || ext == ".tif" ||
            ext == ".tiff")
        {
            return "texture";
        }

        if (ext == ".primitive")
            return "primitive";

        return "other";
    }

    // ------------------------------------------------------------
    // Determinar el importer según el tipo de asset.
    // ------------------------------------------------------------

    std::string GetImporter(const std::string& assetType)
    {
        if (assetType == "model")
            return "Assimp";

        if (assetType == "texture")
            return "DevIL";

        if (assetType == "primitive")
            return "Primitive";

        return "None";
    }

    // ------------------------------------------------------------
    // Opciones de importación por defecto.
    // ------------------------------------------------------------

    std::map<std::string, std::string> GetDefaultOptions(
        const std::string& assetType)
    {
        if (assetType == "model")
        {
            return
            {
                { "option.triangulate", "true" },
                { "option.assimp_preset", "TargetRealtime_MaxQuality" },
                { "option.global_scale", "1.0" },
                { "option.up_axis", "Y" },
                { "option.forward_axis", "-Z" },
                { "option.ignore_cameras", "true" },
                { "option.ignore_lights", "true" }
            };
        }

        if (assetType == "texture")
        {
            return
            {
                { "option.output_format", "RGBA8" },
                { "option.flip_vertical", "true" },
                { "option.flip_horizontal", "false" },
                { "option.filtering", "trilinear" },
                { "option.wrapping", "repeat" }
            };
        }

        return {};
    }
}


// ================================================================
// REFRESH
// Escanear todos los assets.
// ================================================================

bool AssetDatabase::Refresh(const std::string& assetsRoot)
{
    assets.clear();
    assetsByGUID.clear();
    assetsByPath.clear();

    std::error_code error;

    if (!fs::exists(assetsRoot, error) ||
        !fs::is_directory(assetsRoot, error))
    {
        std::cout << "[AssetDatabase] Assets directory not found: "
            << assetsRoot << std::endl;

        return false;
    }

    std::cout << "[AssetDatabase] Scanning " << assetsRoot << "..."
        << std::endl;

    fs::recursive_directory_iterator iterator(
        assetsRoot,
        fs::directory_options::skip_permission_denied,
        error
    );

    fs::recursive_directory_iterator end;

    while (iterator != end)
    {
        if (error)
        {
            std::cout << "[AssetDatabase] Directory scan warning: "
                << error.message() << std::endl;

            error.clear();
            iterator.increment(error);
            continue;
        }

        const fs::directory_entry& entry = *iterator;

        if (entry.is_regular_file(error))
        {
            const fs::path filePath = entry.path();

            // Los .meta son metadatos, no assets independientes.
            if (filePath.extension() != ".meta")
            {
                ProcessAsset(filePath.generic_string());
            }
        }

        iterator.increment(error);
    }

    std::cout << "[AssetDatabase] Scan completed. Registered assets: "
        << assets.size() << std::endl;

    return true;
}


// ================================================================
// PROCESS ASSET
// Leer o crear el .meta y registrar el asset.
// ================================================================

bool AssetDatabase::ProcessAsset(const std::string& assetPath)
{
    fs::path metaPath = assetPath;
    metaPath += ".meta";

    std::map<std::string, std::string> metadata;

    if (fs::exists(metaPath))
    {
        if (!ReadMetaFile(metaPath.generic_string(), metadata))
        {
            std::cout << "[AssetDatabase] Could not read meta: "
                << metaPath.generic_string() << std::endl;

            return false;
        }
    }

    bool changed = false;

    // ------------------------------------------------------------
    // GUID
    // ------------------------------------------------------------

    auto guidIt = metadata.find("guid");

    if (guidIt == metadata.end() || !IsValidGUID(guidIt->second))
    {
        metadata["guid"] = GenerateGUID();
        changed = true;
    }

    // ------------------------------------------------------------
    // Tipo e importer
    // ------------------------------------------------------------

    const std::string assetType =
        GetAssetType(fs::path(assetPath).extension().string());

    const std::string importer = GetImporter(assetType);

    auto SetIfMissing =
        [&](const std::string& key, const std::string& value)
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

    // ------------------------------------------------------------
    // Opciones de importación
    // ------------------------------------------------------------

    const auto defaultOptions = GetDefaultOptions(assetType);

    for (const auto& option : defaultOptions)
    {
        SetIfMissing(option.first, option.second);
    }

    // ------------------------------------------------------------
    // Guardar si se han creado o añadido datos.
    // ------------------------------------------------------------

    if (changed)
    {
        if (!WriteMetaFile(metaPath.generic_string(), metadata))
        {
            std::cout << "[AssetDatabase] Could not write meta: "
                << metaPath.generic_string() << std::endl;

            return false;
        }
    }

    // ------------------------------------------------------------
    // Crear AssetInfo
    // ------------------------------------------------------------

    AssetInfo asset;

    asset.path = NormalizePath(assetPath);
    asset.metaPath = NormalizePath(metaPath.generic_string());

    asset.guid = metadata["guid"];
    asset.assetType = metadata["asset_type"];
    asset.importer = metadata["importer"];

    for (const auto& entry : metadata)
    {
        if (entry.first.rfind("option.", 0) == 0)
        {
            asset.importOptions[entry.first] = entry.second;
        }
    }

    // ------------------------------------------------------------
    // Comprobar GUID duplicados.
    // ------------------------------------------------------------

    if (assetsByGUID.find(asset.guid) != assetsByGUID.end())
    {
        std::cout << "[AssetDatabase] ERROR: Duplicate GUID detected: "
            << asset.guid << std::endl;

        std::cout << "  Asset: " << asset.path << std::endl;

        return false;
    }

    RegisterAsset(asset);

    return true;
}


// ================================================================
// READ META FILE
// ================================================================

bool AssetDatabase::ReadMetaFile(
    const std::string& metaPath,
    std::map<std::string, std::string>& metadata) const
{
    std::ifstream input(metaPath);

    if (!input.is_open())
        return false;

    std::string line;

    while (std::getline(input, line))
    {
        const size_t separator = line.find('=');

        if (separator == std::string::npos)
            continue;

        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);

        if (!key.empty())
            metadata[key] = value;
    }

    return !input.bad();
}


// ================================================================
// WRITE META FILE
// ================================================================

bool AssetDatabase::WriteMetaFile(
    const std::string& metaPath,
    const std::map<std::string, std::string>& metadata) const
{
    std::ofstream output(
        metaPath,
        std::ios::out | std::ios::trunc
    );

    if (!output.is_open())
        return false;

    for (const auto& entry : metadata)
    {
        output << entry.first << "="
            << entry.second << "\n";
    }

    output.close();

    return output.good();
}


// ================================================================
// GENERATE GUID
// ================================================================

std::string AssetDatabase::GenerateGUID() const
{
    std::array<uint8_t, 16> bytes{};

    std::random_device randomDevice;
    std::mt19937_64 generator(randomDevice());

    for (uint8_t& byte : bytes)
    {
        byte = static_cast<uint8_t>(generator() & 0xFF);
    }

    // UUID version 4.
    bytes[6] = (bytes[6] & 0x0F) | 0x40;

    // UUID variant.
    bytes[8] = (bytes[8] & 0x3F) | 0x80;

    std::ostringstream result;

    result << std::hex << std::setfill('0');

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            result << '-';

        result << std::setw(2) << static_cast<int>(bytes[i]);
    }

    return result.str();
}


// ================================================================
// VALIDATE GUID
// ================================================================

bool AssetDatabase::IsValidGUID(const std::string& guid) const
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


// ================================================================
// NORMALIZE PATH
// ================================================================

std::string AssetDatabase::NormalizePath(const std::string& path) const
{
    std::error_code error;

    // Convertir siempre a ruta absoluta.
    fs::path absolutePath = fs::absolute(path, error);

    if (error)
    {
        absolutePath = fs::path(path);
    }

    // Normalizar separadores y componentes . y ..
    std::string normalized =
        absolutePath.lexically_normal().generic_string();

#ifdef _WIN32
    // Windows no distingue mayúsculas y minúsculas
    // en las rutas habituales del sistema de archivos.
    for (char& c : normalized)
    {
        c = static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))
            );
    }
#endif

    return normalized;
}


// ================================================================
// REGISTER ASSET
// ================================================================

void AssetDatabase::RegisterAsset(const AssetInfo& asset)
{
    const size_t index = assets.size();

    assets.push_back(asset);

    assetsByGUID[asset.guid] = index;
    assetsByPath[asset.path] = index;
}


// ================================================================
// FIND BY GUID
// ================================================================

const AssetInfo* AssetDatabase::FindByGUID(
    const std::string& guid) const
{
    auto it = assetsByGUID.find(guid);

    if (it == assetsByGUID.end())
        return nullptr;

    return &assets[it->second];
}


// ================================================================
// FIND BY PATH
// ================================================================

const AssetInfo* AssetDatabase::FindByPath(
    const std::string& path) const
{
    const std::string normalizedPath = NormalizePath(path);

    auto it = assetsByPath.find(normalizedPath);

    if (it == assetsByPath.end())
        return nullptr;

    return &assets[it->second];
}


// ================================================================
// GET ASSETS
// ================================================================

const std::vector<AssetInfo>& AssetDatabase::GetAssets() const
{
    return assets;
}


// ================================================================
// GET ASSET COUNT
// ================================================================

size_t AssetDatabase::GetAssetCount() const
{
    return assets.size();
}

bool AssetDatabase::UpdateImportOptions(
    const std::string& assetPath,
    const std::map<std::string, std::string>& options)
{
    const std::string normalizedPath = NormalizePath(assetPath);

    auto pathIt = assetsByPath.find(normalizedPath);

    if (pathIt == assetsByPath.end())
        return false;

    AssetInfo& asset = assets[pathIt->second];

    std::map<std::string, std::string> metadata;

    if (!ReadMetaFile(asset.metaPath, metadata))
        return false;

    for (const auto& option : options)
    {
        if (option.first.rfind("option.", 0) != 0)
            continue;

        metadata[option.first] = option.second;
    }

    if (!WriteMetaFile(asset.metaPath, metadata))
        return false;

    asset.importOptions.clear();

    for (const auto& entry : metadata)
    {
        if (entry.first.rfind("option.", 0) == 0)
            asset.importOptions[entry.first] = entry.second;
    }

    return true;
}