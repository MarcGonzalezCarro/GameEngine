
#pragma once

#include "Mesh.h"

#include <string>
#include <vector>

class ModelImporter
{
public:
    // Importa un modelo mediante Assimp, convierte sus meshes
    // a nuestro formato interno y los guarda en Library.
    static bool ImportModel(
        const std::string& modelPath,
        const std::string& modelGUID,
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
