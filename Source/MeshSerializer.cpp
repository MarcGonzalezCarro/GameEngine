
#include "MeshSerializer.h"

#include <filesystem>
#include <fstream>
#include <cstdint>
#include <limits>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
    constexpr char MESH_MAGIC[8] =
    {
        'S', 'M', 'E', 'S', 'H', '0', '0', '1'
    };

    constexpr uint32_t MESH_FORMAT_VERSION = 1;

    bool WriteBytes(
        std::ofstream& file,
        const void* data,
        size_t size)
    {
        if (size == 0)
            return true;

        if (size > static_cast<size_t>(
            std::numeric_limits<std::streamsize>::max()))
        {
            return false;
        }

        file.write(
            static_cast<const char*>(data),
            static_cast<std::streamsize>(size)
        );

        return file.good();
    }

    template<typename T>
    bool WriteValue(std::ofstream& file, const T& value)
    {
        return WriteBytes(file, &value, sizeof(T));
    }

    bool WriteString(
        std::ofstream& file,
        const std::string& value)
    {
        if (value.size() > std::numeric_limits<uint32_t>::max())
            return false;

        const uint32_t length =
            static_cast<uint32_t>(value.size());

        if (!WriteValue(file, length))
            return false;

        return WriteBytes(file, value.data(), length);
    }
}


// ================================================================
// SAVE MODEL
// ================================================================

bool MeshSerializer::SaveModel(
    const std::vector<Mesh>& meshes,
    size_t firstMeshIndex,
    const std::string& modelGUID,
    std::string& outputPath)
{
    static_assert(
        sizeof(GLuint) == sizeof(uint32_t),
        "Mesh format requires 32-bit indices"
        );

    if (modelGUID.size() != 36)
        return false;

    if (firstMeshIndex >= meshes.size())
        return false;

    const size_t meshCount = meshes.size() - firstMeshIndex;

    if (meshCount > std::numeric_limits<uint32_t>::max())
        return false;

    // ------------------------------------------------------------
    // Crear carpeta Library/Meshes/{primeros dos caracteres GUID}
    // ------------------------------------------------------------

    const std::string folderName = modelGUID.substr(0, 2);

    const fs::path directory =
        fs::path("Library") / "Meshes" / folderName;

    std::error_code error;

    fs::create_directories(directory, error);

    if (error)
        return false;

    const fs::path finalPath =
        directory / (modelGUID + ".meshbin");

    const fs::path temporaryPath =
        finalPath.string() + ".tmp";

    std::ofstream file(
        temporaryPath,
        std::ios::binary | std::ios::out | std::ios::trunc
    );

    if (!file.is_open())
        return false;

    // ------------------------------------------------------------
    // HEADER
    // ------------------------------------------------------------

    const uint32_t serializedMeshCount =
        static_cast<uint32_t>(meshCount);

    bool success = true;

    success &= WriteBytes(file, MESH_MAGIC, sizeof(MESH_MAGIC));
    success &= WriteValue(file, MESH_FORMAT_VERSION);
    success &= WriteValue(file, serializedMeshCount);

    // ------------------------------------------------------------
    // MESHES
    // ------------------------------------------------------------

    for (size_t i = firstMeshIndex;
        success && i < meshes.size();
        ++i)
    {
        const Mesh& mesh = meshes[i];

        if ((mesh.num_vertices > 0 && mesh.vertices == nullptr) ||
            (mesh.num_indices > 0 && mesh.indices == nullptr))
        {
            success = false;
            break;
        }

        // Nombre del mesh.
        success &= WriteString(file, mesh.name);

        // Cantidades.
        const uint32_t vertexCount =
            static_cast<uint32_t>(mesh.num_vertices);

        const uint32_t indexCount =
            static_cast<uint32_t>(mesh.num_indices);

        success &= WriteValue(file, vertexCount);
        success &= WriteValue(file, indexCount);

        // Color difuso RGBA.
        const float diffuseColor[4] =
        {
            mesh.diffuseColor.r,
            mesh.diffuseColor.g,
            mesh.diffuseColor.b,
            mesh.diffuseColor.a
        };

        success &= WriteBytes(
            file,
            diffuseColor,
            sizeof(diffuseColor)
        );

        // Ruta de textura.
        success &= WriteString(file, mesh.diffuseTexture);

        // Vértices: XYZ + UV = 5 floats por vértice.
        const size_t vertexDataSize =
            static_cast<size_t>(mesh.num_vertices) *
            5 * sizeof(float);

        success &= WriteBytes(
            file,
            mesh.vertices,
            vertexDataSize
        );

        // Índices de triángulos.
        const size_t indexDataSize =
            static_cast<size_t>(mesh.num_indices) *
            sizeof(GLuint);

        success &= WriteBytes(
            file,
            mesh.indices,
            indexDataSize
        );
    }

    file.flush();

    if (!file.good())
        success = false;

    file.close();

    if (!success)
    {
        fs::remove(temporaryPath, error);
        return false;
    }

    // ------------------------------------------------------------
    // Sustituir el archivo anterior.
    // ------------------------------------------------------------

    fs::remove(finalPath, error);
    error.clear();

    fs::rename(temporaryPath, finalPath, error);

    if (error)
    {
        fs::remove(temporaryPath, error);
        return false;
    }

    outputPath = finalPath.generic_string();

    return true;
}
