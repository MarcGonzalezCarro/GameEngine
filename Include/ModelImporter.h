#pragma once

#include "Mesh.h"
#include "AssetDatabase.h"

#include <string>
#include <vector>

class ModelImporter
{
public:
    static bool ImportModel(
        const std::string& modelPath,
        const std::string& modelGUID,
        const AssetDatabase& assetDatabase,
        std::vector<Mesh>& importedMeshes,
        std::string& outputBinaryPath
    );

private:
    static bool ResolveTexturePath(
        const std::string& originalPath,
        const std::string& modelDirectory,
        std::string& resolvedPath
    );
};