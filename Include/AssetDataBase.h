
#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <map>

struct AssetInfo
{
    std::string path;
    std::string metaPath;

    std::string guid;
    std::string assetType;
    std::string importer;

    std::map<std::string, std::string> importOptions;
};

class AssetDatabase
{
public:
    AssetDatabase() = default;
    ~AssetDatabase() = default;

    // Escanea Assets, crea los .meta que falten y registra los recursos.
    bool Refresh(const std::string& assetsRoot = "Assets");

    // Consulta de recursos.
    const AssetInfo* FindByGUID(const std::string& guid) const;
    const AssetInfo* FindByPath(const std::string& path) const;

    // Acceso a todos los recursos registrados.
    const std::vector<AssetInfo>& GetAssets() const;

    // Número de recursos registrados.
    size_t GetAssetCount() const;

    bool UpdateImportOptions(
        const std::string& assetPath,
        const std::map<std::string, std::string>& options
    );

private:
    bool ProcessAsset(const std::string& assetPath);

    bool ReadMetaFile(
        const std::string& metaPath,
        std::map<std::string, std::string>& metadata
    ) const;

    bool WriteMetaFile(
        const std::string& metaPath,
        const std::map<std::string, std::string>& metadata
    ) const;

    std::string GenerateGUID() const;
    bool IsValidGUID(const std::string& guid) const;

    std::string NormalizePath(const std::string& path) const;

    void RegisterAsset(const AssetInfo& asset);

private:
    std::vector<AssetInfo> assets;

    // GUID -> índice dentro de assets.
    std::unordered_map<std::string, size_t> assetsByGUID;

    // Ruta -> índice dentro de assets.
    std::unordered_map<std::string, size_t> assetsByPath;
};
