
#pragma once

#include <glm/glm.hpp>
#include <array>
#include <limits>

struct AABB
{
    glm::vec3 min;
    glm::vec3 max;
    bool valid = false;

    AABB()
        : min(0.0f), max(0.0f), valid(false)
    {
    }

    void Clear()
    {
        const float infinity = std::numeric_limits<float>::max();

        min = glm::vec3(infinity);
        max = glm::vec3(-infinity);
        valid = false;
    }

    void Encapsulate(const glm::vec3& point)
    {
        if (!valid)
        {
            min = point;
            max = point;
            valid = true;
            return;
        }

        min = glm::min(min, point);
        max = glm::max(max, point);
    }

    void Encapsulate(const AABB& other)
    {
        if (!other.valid)
            return;

        Encapsulate(other.min);
        Encapsulate(other.max);
    }

    std::array<glm::vec3, 8> GetCorners() const
    {
        return
        {
            glm::vec3(min.x, min.y, min.z),
            glm::vec3(max.x, min.y, min.z),
            glm::vec3(min.x, max.y, min.z),
            glm::vec3(max.x, max.y, min.z),

            glm::vec3(min.x, min.y, max.z),
            glm::vec3(max.x, min.y, max.z),
            glm::vec3(min.x, max.y, max.z),
            glm::vec3(max.x, max.y, max.z)
        };
    }

    AABB Transformed(const glm::mat4& matrix) const
    {
        AABB result;

        if (!valid)
            return result;

        const auto corners = GetCorners();

        for (const glm::vec3& corner : corners)
        {
            const glm::vec4 transformed =
                matrix * glm::vec4(corner, 1.0f);

            result.Encapsulate(glm::vec3(transformed));
        }

        return result;
    }

    glm::vec3 GetCenter() const
    {
        return valid ? (min + max) * 0.5f : glm::vec3(0.0f);
    }

    glm::vec3 GetSize() const
    {
        return valid ? max - min : glm::vec3(0.0f);
    }
};
