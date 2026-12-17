
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>
#include <utility>
#include <cmath>

struct Mesh
{
    // ============================================================
    // GEOMETRY
    // ============================================================

    GLuint num_vertices = 0;

    // CPU vertex layout:
    // X, Y, Z, U, V
    float* vertices = nullptr;

    // Three floats per vertex: NX, NY, NZ
    float* normals = nullptr;

    GLuint num_indices = 0;
    GLuint* indices = nullptr;

    // ============================================================
    // MATERIAL
    // ============================================================

    std::string name;
    std::string diffuseTexture;

    glm::vec4 diffuseColor = glm::vec4(1.0f);

    // ============================================================
    // LIFETIME
    // ============================================================

    Mesh() = default;

    ~Mesh()
    {
        delete[] vertices;
        delete[] normals;
        delete[] indices;

        vertices = nullptr;
        normals = nullptr;
        indices = nullptr;
    }

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    Mesh(Mesh&& other) noexcept
    {
        num_vertices = other.num_vertices;
        vertices = other.vertices;
        normals = other.normals;

        num_indices = other.num_indices;
        indices = other.indices;

        name = std::move(other.name);
        diffuseTexture = std::move(other.diffuseTexture);
        diffuseColor = other.diffuseColor;

        other.num_vertices = 0;
        other.vertices = nullptr;
        other.normals = nullptr;

        other.num_indices = 0;
        other.indices = nullptr;
    }

    Mesh& operator=(Mesh&& other) noexcept
    {
        if (this == &other)
            return *this;

        delete[] vertices;
        delete[] normals;
        delete[] indices;

        num_vertices = other.num_vertices;
        vertices = other.vertices;
        normals = other.normals;

        num_indices = other.num_indices;
        indices = other.indices;

        name = std::move(other.name);
        diffuseTexture = std::move(other.diffuseTexture);
        diffuseColor = other.diffuseColor;

        other.num_vertices = 0;
        other.vertices = nullptr;
        other.normals = nullptr;

        other.num_indices = 0;
        other.indices = nullptr;

        return *this;
    }

    // ============================================================
    // GENERATE NORMALS
    // ============================================================

    bool GenerateNormals()
    {
        if (num_vertices == 0 || vertices == nullptr)
            return false;

        delete[] normals;
        normals = new float[
            static_cast<size_t>(num_vertices) * 3
        ] {};

            if (indices == nullptr || num_indices < 3)
            {
                for (GLuint i = 0; i < num_vertices; ++i)
                {
                    normals[i * 3 + 0] = 0.0f;
                    normals[i * 3 + 1] = 1.0f;
                    normals[i * 3 + 2] = 0.0f;
                }

                return true;
            }

            std::vector<glm::vec3> accumulated(
                num_vertices,
                glm::vec3(0.0f)
            );

            for (GLuint i = 0; i + 2 < num_indices; i += 3)
            {
                const GLuint i0 = indices[i];
                const GLuint i1 = indices[i + 1];
                const GLuint i2 = indices[i + 2];

                if (i0 >= num_vertices ||
                    i1 >= num_vertices ||
                    i2 >= num_vertices)
                {
                    continue;
                }

                const glm::vec3 p0(
                    vertices[i0 * 5 + 0],
                    vertices[i0 * 5 + 1],
                    vertices[i0 * 5 + 2]
                );

                const glm::vec3 p1(
                    vertices[i1 * 5 + 0],
                    vertices[i1 * 5 + 1],
                    vertices[i1 * 5 + 2]
                );

                const glm::vec3 p2(
                    vertices[i2 * 5 + 0],
                    vertices[i2 * 5 + 1],
                    vertices[i2 * 5 + 2]
                );

                const glm::vec3 faceNormal =
                    glm::cross(p1 - p0, p2 - p0);

                if (glm::dot(faceNormal, faceNormal) < 0.000001f)
                    continue;

                accumulated[i0] += faceNormal;
                accumulated[i1] += faceNormal;
                accumulated[i2] += faceNormal;
            }

            for (GLuint i = 0; i < num_vertices; ++i)
            {
                glm::vec3 normal = accumulated[i];

                if (glm::dot(normal, normal) < 0.000001f)
                    normal = glm::vec3(0.0f, 1.0f, 0.0f);
                else
                    normal = glm::normalize(normal);

                normals[i * 3 + 0] = normal.x;
                normals[i * 3 + 1] = normal.y;
                normals[i * 3 + 2] = normal.z;
            }

            return true;
    }
};
