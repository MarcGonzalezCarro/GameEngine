
#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include <string>
#include <utility>

struct Mesh
{
    GLuint num_vertices = 0;
    float* vertices = nullptr;

    GLuint num_indices = 0;
    GLuint* indices = nullptr;

    std::string name;
    std::string diffuseTexture;

    glm::vec4 diffuseColor = glm::vec4(1.0f);

    Mesh() = default;

    ~Mesh()
    {
        delete[] vertices;
        delete[] indices;

        vertices = nullptr;
        indices = nullptr;
    }

    // Mesh es propietario de sus arrays: no se puede copiar.
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    // Transferencia de propiedad.
    Mesh(Mesh&& other) noexcept
    {
        num_vertices = other.num_vertices;
        vertices = other.vertices;

        num_indices = other.num_indices;
        indices = other.indices;

        name = std::move(other.name);
        diffuseTexture = std::move(other.diffuseTexture);
        diffuseColor = other.diffuseColor;

        other.num_vertices = 0;
        other.vertices = nullptr;

        other.num_indices = 0;
        other.indices = nullptr;
    }

    Mesh& operator=(Mesh&& other) noexcept
    {
        if (this != &other)
        {
            delete[] vertices;
            delete[] indices;

            num_vertices = other.num_vertices;
            vertices = other.vertices;

            num_indices = other.num_indices;
            indices = other.indices;

            name = std::move(other.name);
            diffuseTexture = std::move(other.diffuseTexture);
            diffuseColor = other.diffuseColor;

            other.num_vertices = 0;
            other.vertices = nullptr;

            other.num_indices = 0;
            other.indices = nullptr;
        }

        return *this;
    }
};
