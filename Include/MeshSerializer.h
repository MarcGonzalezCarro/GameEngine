
#pragma once

#include "ResourceManager.h"

#include <string>
#include <vector>
#include <cstddef>

class MeshSerializer
{
public:
    // Guarda los meshes de un modelo en un único archivo binario.
    static bool SaveModel(
        const std::vector<Mesh>& meshes,
        size_t firstMeshIndex,
        const std::string& modelGUID,
        std::string& outputPath
    );
};
