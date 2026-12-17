
#include "MeshSerializer.h"

#include <filesystem>
#include <fstream>
#include <cstdint>
#include <limits>
#include <system_error>
#include <vector>
#include <cstring>

namespace fs = std::filesystem;

namespace
{
    constexpr char MESH_MAGIC[8] =
    {
        'S', 'M', 'E', 'S', 'H', '0', '0', '1'
    };

    // Version 2 adds normals.
    constexpr uint32_t MESH_FORMAT_VERSION = 2;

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

    bool BuildNormals(
        const Mesh& mesh,
        std::vector<float>& output)
    {
        output.clear();

        if (mesh.normals != nullptr)
        {
            output.assign(
                mesh.normals,
                mesh.normals +
                static_cast<size_t>(mesh.num_vertices) * 3
            );

            return true;
        }

        if (mesh.num_vertices == 0 || mesh.vertices == nullptr)
            return false;

        std::vector<glm::vec3> accumulated(
            mesh.num_vertices,
            glm::vec3(0.0f)
        );

        for (GLuint i = 0; i + 2 < mesh.num_indices; i += 3)
        {
            const GLuint i0 = mesh.indices[i];
            const GLuint i1 = mesh.indices[i + 1];
            const GLuint i2 = mesh.indices[i + 2];

            if (i0 >= mesh.num_vertices ||
                i1 >= mesh.num_vertices ||
                i2 >= mesh.num_vertices)
            {
                continue;
            }

            const glm::vec3 p0(
                mesh.vertices[i0 * 5],
                mesh.vertices[i0 * 5 + 1],
                mesh.vertices[i0 * 5 + 2]
            );

            const glm::vec3 p1(
                mesh.vertices[i1 * 5],
                mesh.vertices[i1 * 5 + 1],
                mesh.vertices[i1 * 5 + 2]
            );

            const glm::vec3 p2(
                mesh.vertices[i2 * 5],
                mesh.vertices[i2 * 5 + 1],
                mesh.vertices[i2 * 5 + 2]
            );

            const glm::vec3 normal =
                glm::cross(p1 - p0, p2 - p0);

            accumulated[i0] += normal;
            accumulated[i1] += normal;
            accumulated[i2] += normal;
        }

        output.reserve(
            static_cast<size_t>(mesh.num_vertices) * 3
        );

        for (glm::vec3 normal : accumulated)
        {
            if (glm::dot(normal, normal) < 0.000001f)
                normal = glm::vec3(0.0f, 1.0f, 0.0f);
            else
                normal = glm::normalize(normal);

            output.push_back(normal.x);
            output.push_back(normal.y);
            output.push_back(normal.z);
        }

        return true;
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

    outputPath.clear();

    if (modelGUID.size() != 36)
        return false;

    if (firstMeshIndex >= meshes.size())
        return false;

    const size_t meshCount =
        meshes.size() - firstMeshIndex;

    if (meshCount > std::numeric_limits<uint32_t>::max())
        return false;

    const fs::path directory =
        fs::path("Library") /
        "Meshes" /
        modelGUID.substr(0, 2);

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
        std::ios::binary |
        std::ios::out |
        std::ios::trunc
    );

    if (!file.is_open())
        return false;

    const uint32_t serializedMeshCount =
        static_cast<uint32_t>(meshCount);

    bool success = true;

    success &= WriteBytes(
        file,
        MESH_MAGIC,
        sizeof(MESH_MAGIC)
    );

    success &= WriteValue(
        file,
        MESH_FORMAT_VERSION
    );

    success &= WriteValue(
        file,
        serializedMeshCount
    );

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

        if (mesh.num_vertices >
            std::numeric_limits<uint32_t>::max() ||
            mesh.num_indices >
            std::numeric_limits<uint32_t>::max())
        {
            success = false;
            break;
        }

        std::vector<float> generatedNormals;

        if (!BuildNormals(mesh, generatedNormals))
        {
            success = false;
            break;
        }

        success &= WriteString(file, mesh.name);

        const uint32_t vertexCount =
            static_cast<uint32_t>(mesh.num_vertices);

        const uint32_t indexCount =
            static_cast<uint32_t>(mesh.num_indices);

        success &= WriteValue(file, vertexCount);
        success &= WriteValue(file, indexCount);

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

        success &= WriteString(
            file,
            mesh.diffuseTexture
        );

        // Position + UV: 5 floats per vertex.
        const size_t vertexDataSize =
            static_cast<size_t>(mesh.num_vertices) *
            5 * sizeof(float);

        success &= WriteBytes(
            file,
            mesh.vertices,
            vertexDataSize
        );

        // Normals: 3 floats per vertex.
        const size_t normalDataSize =
            static_cast<size_t>(mesh.num_vertices) *
            3 * sizeof(float);

        success &= WriteBytes(
            file,
            generatedNormals.data(),
            normalDataSize
        );

        // Indices.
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

    fs::remove(finalPath, error);
    error.clear();

    fs::rename(
        temporaryPath,
        finalPath,
        error
    );

    if (error)
    {
        fs::remove(temporaryPath, error);
        return false;
    }

    outputPath = finalPath.generic_string();

    return true;
}
