#include "Editor.h"
#include "Components/CameraComponent.h"
#include "Engine.h"
#include "ModelImporter.h"
#include "Scene/Scene.h"
#include "Scene/GameObject.h"
#include "Scene/Component.h"
#include "Scene/Octree.h"
#include "Components/Transform.h"
#include "Components/MeshRenderer.h"
#include "Components/TextureComponent.h"
#include "Log.h"
#include "Window.h"
#include "Render.h"
#include <imgui.h>
#include <SDL3/SDL.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Mesh.h"
#include "Scene/AABB.h"
#include <glm/gtc/matrix_inverse.hpp>

#include "ResourceManager.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>


#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

namespace
{
    constexpr float PI = 3.14159265359f;

    // ============================================================
    // CREAR MESH A PARTIR DE VECTORES
    // ============================================================

    Mesh BuildMesh(
        const std::vector<float>& vertices,
        const std::vector<GLuint>& indices)
    {
        Mesh mesh;

        mesh.num_vertices =
            static_cast<GLuint>(vertices.size() / 5);

        mesh.num_indices =
            static_cast<GLuint>(indices.size());

        mesh.vertices = new float[vertices.size()];
        mesh.indices = new GLuint[indices.size()];

        std::copy(
            vertices.begin(),
            vertices.end(),
            mesh.vertices
        );

        std::copy(
            indices.begin(),
            indices.end(),
            mesh.indices
        );

        mesh.diffuseColor = glm::vec4(0.8f, 0.8f, 0.8f, 1.0f);

        return mesh;
    }


    // ============================================================
    // AÑADIR VÉRTICE
    // ============================================================

    void AddVertex(
        std::vector<float>& vertices,
        float x,
        float y,
        float z,
        float u,
        float v)
    {
        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(z);
        vertices.push_back(u);
        vertices.push_back(v);
    }


    // ============================================================
    // CUBE
    // Tamaño: 1 x 1 x 1
    // ============================================================

    Mesh CreateCubeMesh()
    {
        std::vector<float> vertices;
        std::vector<GLuint> indices;

        const float h = 0.5f;

        struct Face
        {
            glm::vec3 p0;
            glm::vec3 p1;
            glm::vec3 p2;
            glm::vec3 p3;
        };

        const Face faces[] =
        {
            // Front (+Z)
            {
                {-h, -h, h},
                { h, -h, h},
                { h,  h, h},
                {-h,  h, h}
            },

            // Back (-Z)
            {
                { h, -h, -h},
                {-h, -h, -h},
                {-h,  h, -h},
                { h,  h, -h}
            },

            // Right (+X)
            {
                {h, -h,  h},
                {h, -h, -h},
                {h,  h, -h},
                {h,  h,  h}
            },

            // Left (-X)
            {
                {-h, -h, -h},
                {-h, -h,  h},
                {-h,  h,  h},
                {-h,  h, -h}
            },

            // Top (+Y)
            {
                {-h, h,  h},
                { h, h,  h},
                { h, h, -h},
                {-h, h, -h}
            },

            // Bottom (-Y)
            {
                {-h, -h, -h},
                { h, -h, -h},
                { h, -h,  h},
                {-h, -h,  h}
            }
        };

        for (GLuint face = 0; face < 6; ++face)
        {
            const GLuint base = face * 4;

            const Face& f = faces[face];

            AddVertex(vertices, f.p0.x, f.p0.y, f.p0.z, 0.0f, 0.0f);
            AddVertex(vertices, f.p1.x, f.p1.y, f.p1.z, 1.0f, 0.0f);
            AddVertex(vertices, f.p2.x, f.p2.y, f.p2.z, 1.0f, 1.0f);
            AddVertex(vertices, f.p3.x, f.p3.y, f.p3.z, 0.0f, 1.0f);

            indices.insert(indices.end(),
                {
                    base, base + 1, base + 2,
                    base, base + 2, base + 3
                });
        }

        return BuildMesh(vertices, indices);
    }


    // ============================================================
    // PLANE
    // Tamaño: 1 x 1
    // Situado en Y = 0
    // ============================================================

    Mesh CreatePlaneMesh()
    {
        std::vector<float> vertices =
        {
            // Position          // UV

            -0.5f, 0.0f, -0.5f, 0.0f, 0.0f,
            -0.5f, 0.0f,  0.5f, 0.0f, 1.0f,
             0.5f, 0.0f,  0.5f, 1.0f, 1.0f,
             0.5f, 0.0f, -0.5f, 1.0f, 0.0f
        };

        std::vector<GLuint> indices =
        {
            0, 1, 2,
            0, 2, 3
        };

        return BuildMesh(vertices, indices);
    }


    // ============================================================
    // SPHERE
    // Diámetro: 1
    // ============================================================

    Mesh CreateSphereMesh()
    {
        std::vector<float> vertices;
        std::vector<GLuint> indices;

        constexpr GLuint sectors = 32;
        constexpr GLuint stacks = 16;

        const float radius = 0.5f;

        for (GLuint i = 0; i <= stacks; ++i)
        {
            const float phi =
                PI * static_cast<float>(i) /
                static_cast<float>(stacks);

            for (GLuint j = 0; j <= sectors; ++j)
            {
                const float theta =
                    2.0f * PI * static_cast<float>(j) /
                    static_cast<float>(sectors);

                const float x =
                    radius * sin(phi) * cos(theta);

                const float y =
                    radius * cos(phi);

                const float z =
                    radius * sin(phi) * sin(theta);

                const float u =
                    static_cast<float>(j) / sectors;

                const float v =
                    1.0f - static_cast<float>(i) / stacks;

                AddVertex(vertices, x, y, z, u, v);
            }
        }

        for (GLuint i = 0; i < stacks; ++i)
        {
            for (GLuint j = 0; j < sectors; ++j)
            {
                const GLuint a =
                    i * (sectors + 1) + j;

                const GLuint b =
                    (i + 1) * (sectors + 1) + j;

                const GLuint c = a + 1;
                const GLuint d = b + 1;

                indices.insert(indices.end(),
                    {
                        a, c, b,
                        c, d, b
                    });
            }
        }

        return BuildMesh(vertices, indices);
    }


    // ============================================================
    // CYLINDER
    // Diámetro: 1
    // Altura: 1
    // Eje: Y
    // ============================================================

    Mesh CreateCylinderMesh()
    {
        std::vector<float> vertices;
        std::vector<GLuint> indices;

        constexpr GLuint sectors = 32;

        const float radius = 0.5f;
        const float halfHeight = 0.5f;

        // --------------------------------------------------------
        // LATERAL
        // --------------------------------------------------------

        for (GLuint i = 0; i <= sectors; ++i)
        {
            const float angle =
                2.0f * PI * static_cast<float>(i) /
                static_cast<float>(sectors);

            const float x = radius * cos(angle);
            const float z = radius * sin(angle);

            const float u =
                static_cast<float>(i) / sectors;

            // Bottom
            AddVertex(
                vertices,
                x, -halfHeight, z,
                u, 0.0f
            );

            // Top
            AddVertex(
                vertices,
                x, halfHeight, z,
                u, 1.0f
            );
        }

        for (GLuint i = 0; i < sectors; ++i)
        {
            const GLuint base = i * 2;

            const GLuint bottom = base;
            const GLuint top = base + 1;

            const GLuint nextBottom = base + 2;
            const GLuint nextTop = base + 3;

            indices.insert(indices.end(),
                {
                    bottom, top, nextTop,
                    bottom, nextTop, nextBottom
                });
        }

        // --------------------------------------------------------
        // TAPAS
        // --------------------------------------------------------

        const GLuint bottomCenter =
            static_cast<GLuint>(vertices.size() / 5);

        AddVertex(
            vertices,
            0.0f, -halfHeight, 0.0f,
            0.5f, 0.5f
        );

        const GLuint topCenter =
            static_cast<GLuint>(vertices.size() / 5);

        AddVertex(
            vertices,
            0.0f, halfHeight, 0.0f,
            0.5f, 0.5f
        );

        const GLuint bottomRing =
            static_cast<GLuint>(vertices.size() / 5);

        // Bottom ring
        for (GLuint i = 0; i <= sectors; ++i)
        {
            const float angle =
                2.0f * PI * static_cast<float>(i) /
                static_cast<float>(sectors);

            const float x = radius * cos(angle);
            const float z = radius * sin(angle);

            AddVertex(
                vertices,
                x, -halfHeight, z,
                0.5f + 0.5f * cos(angle),
                0.5f + 0.5f * sin(angle)
            );
        }

        const GLuint topRing =
            static_cast<GLuint>(vertices.size() / 5);

        // Top ring
        for (GLuint i = 0; i <= sectors; ++i)
        {
            const float angle =
                2.0f * PI * static_cast<float>(i) /
                static_cast<float>(sectors);

            const float x = radius * cos(angle);
            const float z = radius * sin(angle);

            AddVertex(
                vertices,
                x, halfHeight, z,
                0.5f + 0.5f * cos(angle),
                0.5f + 0.5f * sin(angle)
            );
        }

        for (GLuint i = 0; i < sectors; ++i)
        {
            // Bottom cap: outward normal -Y
            indices.insert(indices.end(),
                {
                    bottomCenter,
                    bottomRing + i,
                    bottomRing + i + 1
                });

            // Top cap: outward normal +Y
            indices.insert(indices.end(),
                {
                    topCenter,
                    topRing + i + 1,
                    topRing + i
                });
        }

        return BuildMesh(vertices, indices);
    }



    void ApplyProfessionalTheme()
    {
        ImGuiStyle& style = ImGui::GetStyle();

        // Layout
        style.WindowPadding = ImVec2(10.0f, 10.0f);
        style.FramePadding = ImVec2(8.0f, 5.0f);
        style.CellPadding = ImVec2(7.0f, 5.0f);
        style.ItemSpacing = ImVec2(8.0f, 7.0f);
        style.ItemInnerSpacing = ImVec2(6.0f, 5.0f);
        style.IndentSpacing = 18.0f;
        style.ScrollbarSize = 11.0f;
        style.GrabMinSize = 10.0f;

        // Shape
        style.WindowRounding = 5.0f;
        style.ChildRounding = 4.0f;
        style.FrameRounding = 3.0f;
        style.PopupRounding = 4.0f;
        style.ScrollbarRounding = 5.0f;
        style.GrabRounding = 3.0f;
        style.TabRounding = 3.0f;

        // Borders
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 0.0f;
        style.TabBorderSize = 0.0f;

        style.WindowMenuButtonPosition = ImGuiDir_None;
        style.ColorButtonPosition = ImGuiDir_Right;
        style.AntiAliasedLines = true;
        style.AntiAliasedFill = true;

        ImVec4* c = style.Colors;

        // Main surfaces
        c[ImGuiCol_Text] = ImVec4(0.88f, 0.91f, 0.96f, 1.00f);
        c[ImGuiCol_TextDisabled] = ImVec4(0.42f, 0.48f, 0.58f, 1.00f);
        c[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.070f, 0.095f, 1.00f);
        c[ImGuiCol_ChildBg] = ImVec4(0.075f, 0.090f, 0.120f, 1.00f);
        c[ImGuiCol_PopupBg] = ImVec4(0.085f, 0.105f, 0.140f, 0.98f);

        // Borders
        c[ImGuiCol_Border] = ImVec4(0.19f, 0.24f, 0.32f, 0.75f);
        c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);

        // Frames
        c[ImGuiCol_FrameBg] = ImVec4(0.105f, 0.130f, 0.175f, 1.00f);
        c[ImGuiCol_FrameBgHovered] = ImVec4(0.145f, 0.205f, 0.290f, 1.00f);
        c[ImGuiCol_FrameBgActive] = ImVec4(0.17f, 0.25f, 0.36f, 1.00f);

        // Primary accent: electric blue
        c[ImGuiCol_Button] = ImVec4(0.12f, 0.31f, 0.56f, 1.00f);
        c[ImGuiCol_ButtonHovered] = ImVec4(0.17f, 0.43f, 0.76f, 1.00f);
        c[ImGuiCol_ButtonActive] = ImVec4(0.10f, 0.35f, 0.68f, 1.00f);

        c[ImGuiCol_Header] = ImVec4(0.12f, 0.27f, 0.45f, 0.70f);
        c[ImGuiCol_HeaderHovered] = ImVec4(0.16f, 0.38f, 0.63f, 0.85f);
        c[ImGuiCol_HeaderActive] = ImVec4(0.13f, 0.33f, 0.56f, 1.00f);

        // Tabs
        c[ImGuiCol_Tab] = ImVec4(0.085f, 0.115f, 0.160f, 1.00f);
        c[ImGuiCol_TabHovered] = ImVec4(0.16f, 0.37f, 0.61f, 1.00f);
        c[ImGuiCol_TabActive] = ImVec4(0.13f, 0.20f, 0.30f, 1.00f);
        c[ImGuiCol_TabUnfocused] = ImVec4(0.065f, 0.085f, 0.115f, 1.00f);
        c[ImGuiCol_TabUnfocusedActive] = ImVec4(0.10f, 0.14f, 0.20f, 1.00f);

        // Title bars
        c[ImGuiCol_TitleBg] = ImVec4(0.055f, 0.070f, 0.095f, 1.00f);
        c[ImGuiCol_TitleBgActive] = ImVec4(0.085f, 0.12f, 0.18f, 1.00f);
        c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.055f, 0.070f, 0.095f, 1.00f);

        // Menus
        c[ImGuiCol_MenuBarBg] = ImVec4(0.075f, 0.095f, 0.130f, 1.00f);

        // Scrollbars
        c[ImGuiCol_ScrollbarBg] = ImVec4(0.045f, 0.055f, 0.075f, 1.00f);
        c[ImGuiCol_ScrollbarGrab] = ImVec4(0.20f, 0.26f, 0.35f, 1.00f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.29f, 0.38f, 0.51f, 1.00f);
        c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.35f, 0.48f, 0.65f, 1.00f);

        // Teal secondary accent
        c[ImGuiCol_CheckMark] = ImVec4(0.25f, 0.82f, 0.75f, 1.00f);
        c[ImGuiCol_SliderGrab] = ImVec4(0.20f, 0.65f, 0.68f, 1.00f);
        c[ImGuiCol_SliderGrabActive] = ImVec4(0.30f, 0.85f, 0.80f, 1.00f);

        // Separators
        c[ImGuiCol_Separator] = ImVec4(0.18f, 0.23f, 0.31f, 0.80f);
        c[ImGuiCol_SeparatorHovered] = ImVec4(0.20f, 0.58f, 0.75f, 0.90f);
        c[ImGuiCol_SeparatorActive] = ImVec4(0.25f, 0.75f, 0.85f, 1.00f);

        // Resize grips
        c[ImGuiCol_ResizeGrip] = ImVec4(0.12f, 0.31f, 0.56f, 0.25f);
        c[ImGuiCol_ResizeGripHovered] = ImVec4(0.17f, 0.43f, 0.76f, 0.70f);
        c[ImGuiCol_ResizeGripActive] = ImVec4(0.20f, 0.55f, 0.90f, 0.90f);

        // Tables
        c[ImGuiCol_TableHeaderBg] = ImVec4(0.12f, 0.16f, 0.22f, 1.00f);
        c[ImGuiCol_TableBorderStrong] = ImVec4(0.22f, 0.28f, 0.37f, 1.00f);
        c[ImGuiCol_TableBorderLight] = ImVec4(0.15f, 0.19f, 0.26f, 1.00f);
        c[ImGuiCol_TableRowBg] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.025f);

        // Docking
        c[ImGuiCol_DockingPreview] = ImVec4(0.15f, 0.48f, 0.85f, 0.65f);
        c[ImGuiCol_DockingEmptyBg] = ImVec4(0.045f, 0.055f, 0.075f, 1.00f);

        // Text selection and navigation
        c[ImGuiCol_TextSelectedBg] = ImVec4(0.15f, 0.42f, 0.72f, 0.45f);
        c[ImGuiCol_NavHighlight] = ImVec4(0.25f, 0.65f, 0.95f, 1.00f);
    }


    struct PickingRay
    {
        glm::vec3 origin;
        glm::vec3 direction;
    };

    struct PickingCandidate
    {
        GameObject* object = nullptr;
        float distance = 0.0f;
    };

    // ------------------------------------------------------------
    // RAY vs AABB (SLAB METHOD)
    // ------------------------------------------------------------

    bool IntersectRayAABB(
        const PickingRay& ray,
        const AABB& bounds,
        float& distance)
    {
        if (!bounds.valid)
            return false;

        float tMin = 0.0f;
        float tMax = std::numeric_limits<float>::max();

        for (int axis = 0; axis < 3; ++axis)
        {
            const float origin = ray.origin[axis];
            const float direction = ray.direction[axis];

            const float minValue = bounds.min[axis];
            const float maxValue = bounds.max[axis];

            if (std::abs(direction) < 0.000001f)
            {
                if (origin < minValue || origin > maxValue)
                    return false;

                continue;
            }

            const float inverseDirection = 1.0f / direction;

            float t1 = (minValue - origin) * inverseDirection;
            float t2 = (maxValue - origin) * inverseDirection;

            if (t1 > t2)
                std::swap(t1, t2);

            tMin = (std::max)(tMin, t1);
            tMax = (std::min)(tMax, t2);

            if (tMin > tMax)
                return false;
        }

        distance = tMin;
        return true;
    }

    // ------------------------------------------------------------
    // RAY vs TRIANGLE (MÖLLER–TRUMBORE)
    // ------------------------------------------------------------

    bool IntersectRayTriangle(
        const PickingRay& ray,
        const glm::vec3& v0,
        const glm::vec3& v1,
        const glm::vec3& v2,
        float& distance)
    {
        const glm::vec3 edge1 = v1 - v0;
        const glm::vec3 edge2 = v2 - v0;

        const glm::vec3 p = glm::cross(ray.direction, edge2);

        const float determinant = glm::dot(edge1, p);

        if (std::abs(determinant) < 0.000001f)
            return false;

        const float inverseDeterminant = 1.0f / determinant;

        const glm::vec3 t = ray.origin - v0;

        const float u = glm::dot(t, p) * inverseDeterminant;

        if (u < 0.0f || u > 1.0f)
            return false;

        const glm::vec3 q = glm::cross(t, edge1);

        const float v = glm::dot(ray.direction, q) * inverseDeterminant;

        if (v < 0.0f || u + v > 1.0f)
            return false;

        distance = glm::dot(edge2, q) * inverseDeterminant;

        return distance >= 0.0f;
    }

    // ------------------------------------------------------------
    // GENERAR RAYO DESDE NDC
    // ------------------------------------------------------------

    bool CreatePickingRay(
        float ndcX,
        float ndcY,
        const glm::vec3& cameraPosition,
        const glm::mat4& view,
        const glm::mat4& projection,
        PickingRay& ray)
    {
        const glm::mat4 inverseVP =
            glm::inverse(projection * view);

        glm::vec4 nearPoint =
            inverseVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);

        glm::vec4 farPoint =
            inverseVP * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);

        if (std::abs(nearPoint.w) < 0.000001f ||
            std::abs(farPoint.w) < 0.000001f)
        {
            return false;
        }

        nearPoint /= nearPoint.w;
        farPoint /= farPoint.w;

        ray.origin = cameraPosition;

        ray.direction = glm::normalize(
            glm::vec3(farPoint) - cameraPosition
        );

        return glm::length(ray.direction) > 0.000001f;
    }

    // ------------------------------------------------------------
    // OBTENER RAÍZ DEL MODELO
    // ------------------------------------------------------------

    GameObject* GetModelRoot(
        GameObject* object,
        GameObject* sceneRoot)
    {
        if (object == nullptr)
            return nullptr;

        GameObject* current = object;

        while (current->GetParent() != nullptr &&
            current->GetParent() != sceneRoot)
        {
            current = current->GetParent();
        }

        return current;
    }

    // ------------------------------------------------------------
    // RAYCAST CONTRA TODA LA ESCENA
    // ------------------------------------------------------------

    GameObject* RaycastScene(
        GameObject* sceneRoot,
        ResourceManager& resourceManager,
        const Octree& octree,
        const PickingRay& ray)
    {
        if (sceneRoot == nullptr)
            return nullptr;

        const std::vector<Mesh>& meshes =
            resourceManager.GetMeshes();

        std::vector<PickingCandidate> candidates;

        LOG("========== RAYCAST DEBUG ==========");
        LOG("Octree created: %s", octree.IsCreated() ? "YES" : "NO");
        LOG("Mesh count: %zu", meshes.size());

        LOG("Ray origin: %.3f %.3f %.3f",
            ray.origin.x, ray.origin.y, ray.origin.z);

        LOG("Ray direction: %.3f %.3f %.3f",
            ray.direction.x, ray.direction.y, ray.direction.z);

        const bool useOctree = false; // DEBUG: desactivar Octree temporalmente
        // Añade un objeto como candidato si su AABB propio
        // intersecta el rayo.
        auto addCandidate = [&](GameObject* object)
            {
                if (object == nullptr)
                    return;

                LOG("[PICKING] Object pointer: %p", object);

                if (!object->IsActive())
                {
                    LOG("[PICKING] REJECTED: object inactive");
                    return;
                }

                auto* renderer = static_cast<MeshRenderer*>(
                    object->GetComponent(ComponentType::MeshRenderer)
                    );

                if (renderer == nullptr)
                {
                    LOG("[PICKING] REJECTED: no MeshRenderer");
                    return;
                }

                if (!renderer->IsActive())
                {
                    LOG("[PICKING] REJECTED: MeshRenderer inactive");
                    return;
                }

                if (!renderer->HasMesh())
                {
                    LOG("[PICKING] REJECTED: HasMesh = false");
                    return;
                }

                const std::size_t meshIndex = renderer->GetMeshIndex();

                if (meshIndex >= meshes.size())
                {
                    LOG("[PICKING] REJECTED: meshIndex %zu >= mesh count %zu",
                        meshIndex, meshes.size());
                    return;
                }

                const AABB& bounds = object->GetOwnWorldAABB();

                if (!bounds.valid)
                {
                    LOG("[PICKING] REJECTED: AABB INVALID");
                    return;
                }

                LOG("[PICKING] AABB min: %.3f %.3f %.3f",
                    bounds.min.x, bounds.min.y, bounds.min.z);

                LOG("[PICKING] AABB max: %.3f %.3f %.3f",
                    bounds.max.x, bounds.max.y, bounds.max.z);

                float distance = 0.0f;

                if (IntersectRayAABB(ray, bounds, distance))
                {
                    LOG("[PICKING] AABB HIT! Distance: %.3f", distance);

                    candidates.push_back({
                        object,
                        distance
                        });
                }
                else
                {
                    LOG("[PICKING] REJECTED: ray misses AABB");
                }
            };

        // --------------------------------------------------------
        // 1. OBJETOS STATIC: consultar el Octree.
        // --------------------------------------------------------

        if (useOctree)
        {
            std::vector<GameObject*> staticCandidates;

            octree.QueryRay(
                ray.origin,
                ray.direction,
                staticCandidates
            );

            for (GameObject* object : staticCandidates)
                addCandidate(object);
        }

        // --------------------------------------------------------
        // 2. OBJETOS DYNAMIC: recorrer la jerarquía.
        // --------------------------------------------------------

        std::function<void(GameObject&)> collectDynamic;

        collectDynamic = [&](GameObject& object)
            {
                if (!object.IsActive())
                    return;

                if (!object.IsStatic())
                    addCandidate(&object);

                for (const auto& child : object.GetChildren())
                {
                    if (child)
                        collectDynamic(*child);
                }
            };

        if (useOctree)
        {
            // Los estáticos ya vienen del Octree.
            collectDynamic(*sceneRoot);
        }
        else
        {
            // Si todavía no hay Octree, hacemos picking
            // convencional para todos los objetos.
            std::function<void(GameObject&)> collectAll;

            collectAll = [&](GameObject& object)
                {
                    if (!object.IsActive())
                        return;

                    addCandidate(&object);

                    for (const auto& child : object.GetChildren())
                    {
                        if (child)
                            collectAll(*child);
                    }
                };

            collectAll(*sceneRoot);
        }

        // 2. Ordenar candidatos por distancia al AABB.

        std::sort(
            candidates.begin(),
            candidates.end(),
            [](const PickingCandidate& a,
                const PickingCandidate& b)
            {
                return a.distance < b.distance;
            }
        );

        // 3. Comprobar los triángulos de cada candidato.

        float closestDistance =
            std::numeric_limits<float>::max();

        GameObject* closestObject = nullptr;

        for (const PickingCandidate& candidate : candidates)
        {
            if (candidate.distance > closestDistance)
                break;

            GameObject* object = candidate.object;

            auto* renderer = static_cast<MeshRenderer*>(
                object->GetComponent(ComponentType::MeshRenderer)
                );

            auto* transform = static_cast<Transform*>(
                object->GetComponent(ComponentType::Transform)
                );

            if (renderer == nullptr || transform == nullptr)
                continue;

            const std::size_t meshIndex =
                renderer->GetMeshIndex();

            if (meshIndex >= meshes.size())
                continue;

            const Mesh& mesh = meshes[meshIndex];

            if (mesh.vertices == nullptr ||
                mesh.indices == nullptr ||
                mesh.num_indices < 3)
            {
                continue;
            }

            const glm::mat4 worldMatrix =
                transform->GetWorldMatrix();

            const float determinant =
                glm::determinant(worldMatrix);

            if (std::abs(determinant) < 0.000001f)
                continue;

            const glm::mat4 inverseWorld =
                glm::inverse(worldMatrix);

            // Transformar el rayo a espacio local.
            // La dirección NO se normaliza: así se conserva
            // el parámetro de intersección al transformar el punto.

            PickingRay localRay;

            localRay.origin = glm::vec3(
                inverseWorld * glm::vec4(ray.origin, 1.0f)
            );

            localRay.direction = glm::vec3(
                inverseWorld * glm::vec4(ray.direction, 0.0f)
            );

            for (GLuint i = 0; i + 2 < mesh.num_indices; i += 3)
            {
                const GLuint index0 = mesh.indices[i];
                const GLuint index1 = mesh.indices[i + 1];
                const GLuint index2 = mesh.indices[i + 2];

                if (index0 >= mesh.num_vertices ||
                    index1 >= mesh.num_vertices ||
                    index2 >= mesh.num_vertices)
                {
                    continue;
                }

                // Formato del vértice: X, Y, Z, U, V.
                const glm::vec3 v0(
                    mesh.vertices[index0 * 5],
                    mesh.vertices[index0 * 5 + 1],
                    mesh.vertices[index0 * 5 + 2]
                );

                const glm::vec3 v1(
                    mesh.vertices[index1 * 5],
                    mesh.vertices[index1 * 5 + 1],
                    mesh.vertices[index1 * 5 + 2]
                );

                const glm::vec3 v2(
                    mesh.vertices[index2 * 5],
                    mesh.vertices[index2 * 5 + 1],
                    mesh.vertices[index2 * 5 + 2]
                );

                float localDistance = 0.0f;

                if (!IntersectRayTriangle(
                    localRay,
                    v0,
                    v1,
                    v2,
                    localDistance))
                {
                    continue;
                }

                const glm::vec3 localHit =
                    localRay.origin +
                    localRay.direction * localDistance;

                const glm::vec3 worldHit =
                    glm::vec3(
                        worldMatrix * glm::vec4(localHit, 1.0f)
                    );

                // Comparar distancias en espacio global.
                const float worldDistance =
                    glm::dot(
                        worldHit - ray.origin,
                        ray.direction
                    );

                if (worldDistance >= 0.0f &&
                    worldDistance < closestDistance)
                {
                    closestDistance = worldDistance;

                    // Seleccionar el padre que representa
                    // el modelo completo.
                    closestObject = GetModelRoot(
                        object,
                        sceneRoot
                    );
                }
            }
        }
        LOG("Total candidates: %zu", candidates.size());

        LOG("Selected object: %s",
            closestObject ? closestObject->GetName().c_str() : "NONE");

        LOG("========== END RAYCAST DEBUG ==========");
        return closestObject;
    }

}

Editor::Editor() : Module()
{
    name = "editor";
}

Editor::~Editor()
{
}

bool Editor::Awake()
{
    LOG("Editor::Awake");

    auto& engine = Engine::GetInstance();

    if (!engine.window)
    {
        LOG("Editor: Window module is unavailable");
        return false;
    }

    if (!ImGui::GetCurrentContext())
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
    }

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ApplyProfessionalTheme();

    if (!ImGui_ImplSDL3_InitForOpenGL(
        engine.window->GetWindow(),
        engine.window->GetContext()))
    {
        LOG("Editor: ImGui SDL3 initialization failed");
        ImGui::DestroyContext();
        return false;
    }

    if (!ImGui_ImplOpenGL3_Init("#version 460"))
    {
        LOG("Editor: ImGui OpenGL initialization failed");
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    imguiInitialized = true;

    return true;
}
bool Editor::Start()
{
    LOG("Editor::Start");

    auto& engine = Engine::GetInstance();

    if (engine.resourceManager)
    {
        currentProjectFolder =
            engine.resourceManager->GetAssetsRoot();
    }

    return true;
}

bool Editor::PreUpdate()
{
    if (!imguiInitialized)
        return true;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    return true;
}

bool Editor::Update(float dt)
{
    if (!imguiInitialized)
        return true;

    ImGuiIO& io = ImGui::GetIO();

    // Cámara compartida del motor.
    Camera& camera = Engine::GetInstance().editorCamera;

    const bool rightMouse =
        ImGui::IsMouseDown(ImGuiMouseButton_Right);

    const bool leftMouse =
        ImGui::IsMouseDown(ImGuiMouseButton_Left);

    const bool altPressed =
        ImGui::IsKeyDown(ImGuiKey_LeftAlt) ||
        ImGui::IsKeyDown(ImGuiKey_RightAlt);

    const bool shiftPressed =
        ImGui::IsKeyDown(ImGuiKey_LeftShift) ||
        ImGui::IsKeyDown(ImGuiKey_RightShift);

    // ========================================================
    // FOCUS - TECLA F
    // ========================================================

    if (sceneFocused &&
        !io.WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_F))
    {
        if (selectedObject != nullptr)
        {
            Component* component =
                selectedObject->GetComponent(
                    ComponentType::Transform
                );

            if (component != nullptr)
            {
                auto* transform =
                    static_cast<Transform*>(component);

                camera.Focus(
                    transform->GetPosition(),
                    5.0f
                );
            }
        }
    }

    // ========================================================
    // FREE LOOK - RIGHT MOUSE + WASD
    // ========================================================

    if (sceneFocused &&
        sceneHovered &&
        rightMouse)
    {
        camera.ClearOrbitTarget();

        if (sceneFocused &&
            sceneHovered &&
            rightMouse)
        {
            camera.ClearOrbitTarget();

            if (!io.WantTextInput)
            {
                if (ImGui::IsKeyDown(ImGuiKey_W))
                    camera.ProcessKeyboard(CameraMovement::FORWARD, dt, shiftPressed);

                if (ImGui::IsKeyDown(ImGuiKey_S))
                    camera.ProcessKeyboard(CameraMovement::BACKWARD, dt, shiftPressed);

                if (ImGui::IsKeyDown(ImGuiKey_A))
                    camera.ProcessKeyboard(CameraMovement::LEFT, dt, shiftPressed);

                if (ImGui::IsKeyDown(ImGuiKey_D))
                    camera.ProcessKeyboard(CameraMovement::RIGHT, dt, shiftPressed);

                if (ImGui::IsKeyDown(ImGuiKey_E))
                    camera.ProcessKeyboard(CameraMovement::UP, dt, shiftPressed);

                if (ImGui::IsKeyDown(ImGuiKey_Q))
                    camera.ProcessKeyboard(CameraMovement::DOWN, dt, shiftPressed);
            }
        }

        // Rotación con el ratón.
        if (io.MouseDelta.x != 0.0f ||
            io.MouseDelta.y != 0.0f)
        {
            camera.ProcessMouseMovement(
                io.MouseDelta.x,
                -io.MouseDelta.y
            );
        }
    }

    // ========================================================
    // ORBIT - ALT + LEFT MOUSE
    // ========================================================

    else if (sceneFocused &&
        sceneHovered &&
        altPressed &&
        leftMouse)
    {
        if (!camera.IsOrbitEnabled() && selectedObject != nullptr)
        {
            Component* component =
                selectedObject->GetComponent(
                    ComponentType::Transform
                );

            if (component != nullptr)
            {
                auto* transform =
                    static_cast<Transform*>(component);

                camera.Focus(
                    transform->GetPosition(),
                    5.0f
                );
            }
        }

        if (io.MouseDelta.x != 0.0f ||
            io.MouseDelta.y != 0.0f)
        {
            camera.ProcessMouseOrbit(
                io.MouseDelta.x,
                -io.MouseDelta.y
            );
        }
    }

    // ========================================================
    // ZOOM - MOUSE WHEEL
    // ========================================================

    if (sceneHovered && io.MouseWheel != 0.0f)
    {
        camera.ProcessMouseScroll(io.MouseWheel);
    }

    return true;
}

bool Editor::PostUpdate()
{
    if (!imguiInitialized)
        return true;

    DrawDockspace();
    DrawMainMenu();

    if (showScene)
        DrawSceneWindow();

    if (showGame)
        DrawGameWindow();

    if (showHierarchy)
        DrawHierarchy();

    if (showInspector)
        DrawInspector();

    auto& engine = Engine::GetInstance();

    if (engine.resourceManager && engine.scene)
    {
        engine.resourceManager->RebuildResourceReferences(*engine.scene);
    }

    if (showResourceManager)
        DrawResourceManager();

    if (showConsole)
        DrawConsole();

    if (showConfiguration)
        DrawConfiguration();

    if (showAbout)
        DrawAbout();

    if (showProject)
        DrawProjectWindow();

    if (showTime)
        DrawTimeWindow();

    // ----------------------------------------------------
    // ACTUALIZAR SELECTION HIGHLIGHT
    // ----------------------------------------------------

    if (engine.render != nullptr)
    {
        engine.render->SetSelectedObject(selectedObject);
    }

    ImGui::Render();

    ImGui_ImplOpenGL3_RenderDrawData(
        ImGui::GetDrawData()
    );

    return true;
}

void Editor::DrawDockspace()
{
    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoBackground;

    const ImGuiViewport* viewport =
        ImGui::GetMainViewport();

    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGui::Begin("EditorDockspace", nullptr, flags);

    ImGui::DockSpace(
        ImGui::GetID("MainDockspace"),
        ImVec2(0.0f, 0.0f)
    );

    ImGui::End();
}



void Editor::DrawMainMenu()
{
    // ========================================================
    // MAIN MENU BAR
    // ========================================================

    if (ImGui::BeginMainMenuBar())
    {

        ImGui::TextColored(
            ImVec4(0.30f, 0.62f, 1.0f, 1.0f),
            "SUPERENGINE"
        );

        ImGui::SameLine();
        ImGui::TextDisabled("EDITOR");
        ImGui::SameLine();
        ImGui::TextDisabled("|");

        // ====================================================
        // FILE
        // ====================================================

        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Save Scene"))
            {
                sceneDialogMode = 1;
                strcpy_s(sceneFileName, "NewScene");
            }

            if (ImGui::MenuItem("Load Scene"))
            {
                sceneDialogMode = 2;
                sceneFileName[0] = '\0';
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Exit"))
            {
                SDL_Event event{};
                event.type = SDL_EVENT_QUIT;
                SDL_PushEvent(&event);
            }

            ImGui::EndMenu();
        }

        // ========================================================
        // SIMULATION
        // ========================================================

        if (ImGui::BeginMenu("Simulation"))
        {
            auto& engine = Engine::GetInstance();
            TimeManager& time = engine.timeManager;

            const bool playing = time.IsPlaying();
            const bool paused = time.IsPaused();

            if (ImGui::MenuItem(
                "Play",
                nullptr,
                false,
                !playing))
            {
                if (!engine.StartPlay())
                    AddConsoleLog("Could not start Play Mode");
            }

            if (ImGui::MenuItem(
                "Pause",
                nullptr,
                false,
                playing && !paused))
            {
                engine.PausePlay();
            }

            if (ImGui::MenuItem(
                "Resume",
                nullptr,
                false,
                playing && paused))
            {
                engine.ResumePlay();
            }

            if (ImGui::MenuItem(
                "Play One Frame",
                nullptr,
                false,
                !playing))
            {
                if (!engine.StepPlay())
                    AddConsoleLog("Could not execute one frame");
            }

            if (ImGui::MenuItem(
                "Step",
                nullptr,
                false,
                playing))
            {
                if (!engine.StepPlay())
                    AddConsoleLog("Could not execute step");
            }

            if (ImGui::MenuItem(
                "Stop",
                nullptr,
                false,
                playing))
            {
                // La restauración destruye los GameObjects actuales.
                // Limpiar los punteros del editor antes de hacerlo.
                selectedObject = nullptr;
                pendingReparentObject = nullptr;
                pendingReparentParent = nullptr;

                if (!engine.StopPlay())
                    AddConsoleLog("Could not stop Play Mode");
            }

            ImGui::Separator();

            if (ImGui::MenuItem(
                "Slower",
                nullptr,
                false,
                playing))
            {
                time.SetTimeScale(
                    time.GetTimeScale() * 0.5f
                );
            }

            if (ImGui::MenuItem(
                "Faster",
                nullptr,
                false,
                playing))
            {
                time.SetTimeScale(
                    time.GetTimeScale() * 2.0f
                );
            }

            ImGui::Text(
                "Time Scale: %.2fx",
                time.GetTimeScale()
            );

            ImGui::EndMenu();
        }

        // ====================================================
        // VIEW
        // ====================================================

        if (ImGui::BeginMenu("View"))
        {
            ImGui::MenuItem("Scene", nullptr, &showScene);
            ImGui::MenuItem("Game", nullptr, &showGame);
            ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
            ImGui::MenuItem("Inspector", nullptr, &showInspector);
            ImGui::MenuItem("Project", nullptr, &showProject);
            ImGui::MenuItem("Console", nullptr, &showConsole);
            ImGui::MenuItem("Resource Manager", nullptr, &showResourceManager);

            ImGui::Separator();

            ImGui::MenuItem("Configuration", nullptr, &showConfiguration);
            ImGui::MenuItem("Time", nullptr, &showTime);
            ImGui::MenuItem("About", nullptr, &showAbout);

            ImGui::EndMenu();
        }

        // ====================================================
        // GEOMETRY
        // ====================================================

        if (ImGui::BeginMenu("Geometry"))
        {
            if (ImGui::MenuItem("Cube"))
                CreatePrimitive("Cube");

            if (ImGui::MenuItem("Sphere"))
                CreatePrimitive("Sphere");

            if (ImGui::MenuItem("Plane"))
                CreatePrimitive("Plane");

            if (ImGui::MenuItem("Cylinder"))
                CreatePrimitive("Cylinder");

            ImGui::EndMenu();
        }

        // ====================================================
        // HELP
        // ====================================================

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Documentation"))
            {
                SDL_OpenURL(
                    "https://github.com/MarcGonzalezCarro/GameEngine"
                );
            }

            if (ImGui::MenuItem("Report a Bug"))
            {
                SDL_OpenURL(
                    "https://github.com/MarcGonzalezCarro/GameEngine/issues"
                );
            }

            if (ImGui::MenuItem("Download Latest"))
            {
                SDL_OpenURL(
                    "https://github.com/MarcGonzalezCarro/GameEngine/releases"
                );
            }

            ImGui::Separator();

            if (ImGui::MenuItem("About"))
                showAbout = true;

            ImGui::EndMenu();
        }

        // ========================================================
// SIMULATION TOOLBAR
// ========================================================

        auto& engine = Engine::GetInstance();
        TimeManager& time = engine.timeManager;

        const bool playing = time.IsPlaying();
        const bool paused = time.IsPaused();

        // Alinear los controles a la derecha.
        ImGui::SetCursorPosX(
            std::max(0.0f, ImGui::GetWindowWidth() - 330.0f)
        );

        ImGui::TextDisabled(
            playing ? (paused ? "PAUSED" : "PLAYING") : "EDIT MODE"
        );

        ImGui::SameLine();

        if (!playing)
        {
            ImGui::PushStyleColor(
                ImGuiCol_Button,
                ImVec4(0.10f, 0.48f, 0.29f, 1.0f)
            );
            ImGui::PushStyleColor(
                ImGuiCol_ButtonHovered,
                ImVec4(0.15f, 0.62f, 0.38f, 1.0f)
            );

            if (ImGui::Button("PLAY"))
            {
                if (!engine.StartPlay())
                    AddConsoleLog("Could not start Play Mode");
            }

            ImGui::PopStyleColor(2);
        }
        else
        {
            ImGui::PushStyleColor(
                ImGuiCol_Button,
                ImVec4(0.45f, 0.32f, 0.10f, 1.0f)
            );
            ImGui::PushStyleColor(
                ImGuiCol_ButtonHovered,
                ImVec4(0.62f, 0.43f, 0.13f, 1.0f)
            );

            if (ImGui::Button(paused ? "RESUME" : "PAUSE"))
            {
                if (paused)
                    engine.ResumePlay();
                else
                    engine.PausePlay();
            }

            ImGui::PopStyleColor(2);
        }

        ImGui::SameLine();

        ImGui::BeginDisabled(!playing);

        if (ImGui::Button("STEP"))
        {
            if (!engine.StepPlay())
                AddConsoleLog("Could not execute step");
        }

        ImGui::SameLine();

        ImGui::PushStyleColor(
            ImGuiCol_Button,
            ImVec4(0.45f, 0.15f, 0.18f, 1.0f)
        );
        ImGui::PushStyleColor(
            ImGuiCol_ButtonHovered,
            ImVec4(0.65f, 0.20f, 0.23f, 1.0f)
        );

        if (ImGui::Button("STOP"))
        {
            selectedObject = nullptr;
            pendingReparentObject = nullptr;
            pendingReparentParent = nullptr;

            if (!engine.StopPlay())
                AddConsoleLog("Could not stop Play Mode");
        }

        ImGui::PopStyleColor(2);

        ImGui::EndDisabled();

        ImGui::EndMainMenuBar();
    }

    // ========================================================
    // SCENE FILE POPUP
    // ========================================================

    if (sceneDialogMode != 0)
    {
        ImGui::OpenPopup("Scene File");
    }

    if (ImGui::BeginPopupModal(
        "Scene File",
        nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text(
            sceneDialogMode == 1
            ? "Save current scene"
            : "Load scene"
        );

        ImGui::InputText(
            "Scene name",
            sceneFileName,
            IM_ARRAYSIZE(sceneFileName)
        );

        ImGui::Separator();

        // ====================================================
        // SAVE / LOAD BUTTON
        // ====================================================

        if (ImGui::Button(
            sceneDialogMode == 1 ? "Save" : "Load",
            ImVec2(120, 0)))
        {
            std::string fileName(sceneFileName);

            if (!fileName.empty() &&
                fileName.find_first_of("/\\:") == std::string::npos &&
                fileName != "." && fileName != "..")
            {
                if (fileName.size() < 5 ||
                    fileName.substr(fileName.size() - 5) != ".json")
                {
                    fileName += ".json";
                }

                namespace fs = std::filesystem;

                fs::path scenesPath =
                    fs::path(SUPERENGINE_PROJECT_ROOT) /
                    "Assets" / "Scenes";

                fs::path filePath = scenesPath / fileName;

                auto& engine = Engine::GetInstance();

                // ============================================
                // SAVE SCENE
                // ============================================

                if (sceneDialogMode == 1)
                {
                    std::error_code error;
                    fs::create_directories(scenesPath, error);

                    if (error)
                    {
                        LOG("ERROR: Could not create Scenes directory");
                    }
                    else
                    {
                        nlohmann::json sceneData =
                            engine.scene->Serialize();

                        std::ofstream file(filePath);

                        if (file.is_open())
                        {
                            file << sceneData.dump(4);
                            file.close();

                            if (file.good())
                            {
                                LOG("Scene saved: %s",
                                    filePath.string().c_str());
                            }
                            else
                            {
                                LOG("ERROR: Could not write scene file");
                            }
                        }
                        else
                        {
                            LOG("ERROR: Could not open scene file");
                        }
                    }
                }

                // ============================================
                // LOAD SCENE
                // ============================================

                else if (sceneDialogMode == 2)
                {
                    std::ifstream file(filePath);

                    if (file.is_open())
                    {
                        try
                        {
                            nlohmann::json sceneData;
                            file >> sceneData;
                            file.close();

                            if (engine.scene->Deserialize(sceneData))
                            {
                                selectedObject = nullptr;
                                pendingReparentObject = nullptr;
                                pendingReparentParent = nullptr;

                                // ----------------------------------------------------
                                // RESOLVER REFERENCIAS DE MESHES
                                // ----------------------------------------------------

                                if (!engine.scene->ResolveMeshReferences(
                                    *engine.resourceManager))
                                {
                                    LOG(
                                        "WARNING: Scene loaded, but some mesh references could not be resolved"
                                    );
                                }

                                // ----------------------------------------------------
                                // REBUILD OCTREE AFTER LOADING SCENE
                                // ----------------------------------------------------

                                LOG("Rebuilding scene Octree...");

                                engine.scene->RebuildOctree();

                                if (engine.scene->GetOctree().IsCreated())
                                {
                                    LOG("Scene Octree rebuilt successfully");
                                }
                                else
                                {
                                    LOG("WARNING: Scene Octree could not be created");
                                }

                                LOG("Scene loaded: %s",
                                    filePath.string().c_str());
                            }
                            else
                            {
                                LOG("ERROR: Scene deserialization failed");
                            }
                        }
                        catch (const nlohmann::json::exception& e)
                        {
                            LOG("ERROR: Invalid scene JSON: %s", e.what());
                        }
                    }
                    else
                    {
                        LOG("ERROR: Could not open scene file: %s",
                            filePath.string().c_str());
                    }
                }
            }
            else
            {
                LOG("ERROR: Invalid scene filename");
            }

            sceneDialogMode = 0;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        // ====================================================
        // CANCEL BUTTON
        // ====================================================

        if (ImGui::Button("Cancel", ImVec2(120, 0)))
        {
            sceneDialogMode = 0;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}



void Editor::DrawSceneWindow()
{
    ImGui::Begin("Scene");

    sceneHovered = ImGui::IsWindowHovered();
    sceneFocused = ImGui::IsWindowFocused();

    ImVec2 available = ImGui::GetContentRegionAvail();

    int width = std::max(1, static_cast<int>(available.x));
    int height = std::max(1, static_cast<int>(available.y));

    auto& engine = Engine::GetInstance();

    // Update editor camera aspect ratio.
    engine.editorCamera.SetAspectRatio(
        static_cast<float>(width),
        static_cast<float>(height)
    );

    if (engine.render != nullptr)
    {
        engine.render->SetSceneViewportSize(width, height);

        // Render Scene viewport.
        ImGui::Image(
            (ImTextureID)(intptr_t)engine.render->GetSceneTexture(),
            ImVec2(
                static_cast<float>(width),
                static_cast<float>(height)
            ),
            ImVec2(0.0f, 1.0f),
            ImVec2(1.0f, 0.0f)
        );

        const ImVec2 imageMin = ImGui::GetItemRectMin();
        const ImVec2 imageMax = ImGui::GetItemRectMax();
        const bool imageHovered = ImGui::IsItemHovered();

        // ========================================================
        // ASSET DRAG & DROP
        // ========================================================

        if (ImGui::BeginDragDropTarget())
        {
            const ImGuiPayload* payload =
                ImGui::AcceptDragDropPayload("ASSET_MODEL_GUID");

            if (payload != nullptr && payload->IsDelivery())
            {
                const char* guid =
                    static_cast<const char*>(payload->Data);

                if (guid != nullptr &&
                    engine.resourceManager != nullptr &&
                    engine.scene != nullptr)
                {
                    // Find asset using its GUID.
                    const AssetInfo* asset =
                        engine.resourceManager->GetAssetDatabase()
                        .FindByGUID(guid);

                    if (asset != nullptr &&
                        asset->assetType == "model")
                    {
                        const std::string modelName =
                            std::filesystem::path(asset->path)
                            .stem().string();

                        LOG("========== MODEL DROP ==========");
                        LOG("Model: %s", modelName.c_str());
                        LOG("GUID: %s", guid);

                        // The Scene object is the only root object.
                        // Models are created as children of this root.
                        const auto& rootsBefore =
                            engine.scene->GetRootObjects();

                        if (rootsBefore.empty())
                        {
                            LOG("ERROR: Scene has no root object");
                        }
                        else
                        {
                            GameObject* sceneRoot =
                                rootsBefore.front().get();

                            const std::size_t previousCount =
                                sceneRoot->GetChildren().size();

                            LOG(
                                "Scene children BEFORE: %d",
                                static_cast<int>(previousCount)
                            );

                            // Load model from Library and instantiate it.
                            const bool loaded =
                                engine.resourceManager->LoadModelFromLibrary(
                                    asset->guid,
                                    modelName
                                );

                            if (loaded)
                            {
                                const auto& rootsAfter =
                                    engine.scene->GetRootObjects();

                                if (!rootsAfter.empty())
                                {
                                    GameObject* currentSceneRoot =
                                        rootsAfter.front().get();

                                    const auto& children =
                                        currentSceneRoot->GetChildren();

                                    const std::size_t newCount =
                                        children.size();

                                    LOG(
                                        "Scene children AFTER: %d",
                                        static_cast<int>(newCount)
                                    );

                                    // Check whether a new GameObject was added.
                                    if (newCount > previousCount)
                                    {
                                        // Select the newly created model.
                                        selectedObject = children.back().get();

                                        LOG(
                                            "Selected new GameObject: %s",
                                            selectedObject->GetName().c_str()
                                        );
                                    }
                                    else
                                    {
                                        LOG(
                                            "WARNING: Model loaded, but no new child was added!"
                                        );
                                    }
                                }

                                LOG(
                                    "Model dropped into Scene: %s",
                                    modelName.c_str()
                                );

                                AddConsoleLog(
                                    "Model added to Scene: " + modelName
                                );
                            }
                            else
                            {
                                LOG(
                                    "ERROR: Could not instantiate model: %s",
                                    modelName.c_str()
                                );
                            }
                        }

                        LOG("========== END MODEL DROP ==========");
                    }
                    else
                    {
                        LOG(
                            "ERROR: Asset not found or asset is not a model"
                        );
                    }
                }
            }

            ImGui::EndDragDropTarget();
        }


        // ========================================================
        // MOUSE PICKING
        // ========================================================

        const bool leftClicked =
            ImGui::IsMouseClicked(ImGuiMouseButton_Left);

        if (leftClicked && imageHovered)
        {
            LOG("PICKING: Click detected on Scene viewport");

            if (engine.scene == nullptr)
            {
                LOG("PICKING ERROR: Scene is nullptr");
            }
            else if (engine.resourceManager == nullptr)
            {
                LOG("PICKING ERROR: ResourceManager is nullptr");
            }
            else if (ImGui::IsKeyDown(ImGuiKey_LeftAlt) ||
                ImGui::IsKeyDown(ImGuiKey_RightAlt))
            {
                LOG("PICKING: Alt pressed, ignoring click");
            }
            else
            {
                const ImVec2 mouse = ImGui::GetIO().MousePos;

                const float imageWidth = imageMax.x - imageMin.x;
                const float imageHeight = imageMax.y - imageMin.y;

                if (imageWidth > 0.0f && imageHeight > 0.0f)
                {
                    // Coordenadas normalizadas dentro de la imagen.
                    const float normalizedX =
                        (mouse.x - imageMin.x) / imageWidth;

                    const float normalizedY =
                        (mouse.y - imageMin.y) / imageHeight;

                    // Convertir de [0,1] a NDC [-1,1].
                    const float ndcX = normalizedX * 2.0f - 1.0f;
                    const float ndcY = 1.0f - normalizedY * 2.0f;

                    // El picking utiliza siempre la cámara del editor.
                    const auto& roots = engine.scene->GetRootObjects();
                    glm::mat4 view = engine.editorCamera.GetViewMatrix();
                    glm::mat4 projection = engine.editorCamera.GetProjectionMatrix();
                    glm::vec3 cameraPosition = engine.editorCamera.position;

                    PickingRay ray;

                    if (CreatePickingRay(
                        ndcX,
                        ndcY,
                        cameraPosition,
                        view,
                        projection,
                        ray))
                    {
                        GameObject* sceneRoot =
                            roots.empty() ? nullptr : roots.front().get();

                        selectedObject = RaycastScene(
                            sceneRoot,
                            *engine.resourceManager,
                            engine.scene->GetOctree(),
                            ray
                        );

                        if (selectedObject != nullptr)
                        {
                            LOG(
                                "PICKING SUCCESS: Selected %s",
                                selectedObject->GetName().c_str()
                            );
                        }
                        else
                        {
                            LOG("PICKING: Raycast did not hit any GameObject");
                        }
                    }
                    else
                    {
                        selectedObject = nullptr;
                    }
                }
            }
        }


    }

    ImGui::End();
}

void Editor::DrawGameWindow()
{
    ImGui::Begin("Game");

    ImVec2 available = ImGui::GetContentRegionAvail();

    int width = std::max(1, static_cast<int>(available.x));
    int height = std::max(1, static_cast<int>(available.y));

    auto& engine = Engine::GetInstance();

    if (engine.render != nullptr)
    {
        engine.render->SetGameViewportSize(width, height);

        if (engine.scene != nullptr &&
            !engine.scene->GetMainCameraUID().empty())
        {
            ImGui::Image(
                (ImTextureID)(intptr_t)engine.render->GetGameTexture(),
                ImVec2(
                    static_cast<float>(width),
                    static_cast<float>(height)
                ),
                ImVec2(0.0f, 1.0f),
                ImVec2(1.0f, 0.0f)
            );
        }
        else
        {
            ImGui::SetCursorPos(
                ImVec2(
                    available.x * 0.5f - 65.0f,
                    available.y * 0.5f
                )
            );

            ImGui::TextDisabled("No Active Camera");
        }
    }

    ImGui::End();
}

void Editor::DrawHierarchy()
{
    ImGui::Begin("Hierarchy");

    auto scene = Engine::GetInstance().scene;

    if (scene)
    {
        const auto& roots = scene->GetRootObjects();

        // Hierarchy toolbar
        ImGui::TextDisabled("SCENE OBJECTS");
        ImGui::SameLine();

        ImGui::SetCursorPosX(
            ImGui::GetWindowWidth() - 105.0f
        );

        if (ImGui::Button("+ CREATE", ImVec2(90.0f, 0.0f)))
        {
            GameObject& object =
                scene->CreateGameObject("GameObject");

            selectedObject = &object;
        }

        ImGui::Separator();

        ImGui::TextDisabled(
            "%zu root objects",
            roots.size()
        );

        ImGui::Spacing();

        for (const auto& object : roots)
        {
            if (object)
                DrawHierarchyNode(*object);
        }

        // Apply reparenting after traversing the hierarchy.
        if (pendingReparentObject != nullptr)
        {
            scene->ReparentGameObject(
                pendingReparentObject,
                pendingReparentParent
            );

            pendingReparentObject = nullptr;
            pendingReparentParent = nullptr;
        }
    }
    else
    {
        ImGui::TextDisabled("No scene loaded");
    }

    ImGui::End();
}


void Editor::DrawHierarchyNode(GameObject& object)
{
    static GameObject* renamingObject = nullptr;
    static char renameBuffer[256] = {};

    static bool focusRename = false;

    const bool hasChildren =
        !object.GetChildren().empty();

    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow |
        ImGuiTreeNodeFlags_SpanAvailWidth;

    if (!hasChildren)
        flags |= ImGuiTreeNodeFlags_Leaf;

    if (selectedObject == &object)
        flags |= ImGuiTreeNodeFlags_Selected;

    if (selectedObject == &object)
    {
        ImGui::PushStyleColor(
            ImGuiCol_Header,
            ImVec4(0.13f, 0.34f, 0.57f, 0.85f)
        );

        ImGui::PushStyleColor(
            ImGuiCol_HeaderHovered,
            ImVec4(0.17f, 0.42f, 0.68f, 0.95f)
        );
    }

    const bool renaming = renamingObject == &object;

    const bool opened = ImGui::TreeNodeEx(
        static_cast<void*>(&object),
        flags,
        "%s",
        renaming ? "##Renaming" : object.GetName().c_str()
    );

    if (selectedObject == &object)
        ImGui::PopStyleColor(2);

    // ========================================================
    // RENAME
    // ========================================================

    if (ImGui::IsItemClicked())
        selectedObject = &object;

    if (!renaming &&
        ImGui::IsItemHovered() &&
        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
    {
        renamingObject = &object;

        std::snprintf(
            renameBuffer,
            sizeof(renameBuffer),
            "%s",
            object.GetName().c_str()
        );
    }

    if (renaming)
    {
        ImGui::SameLine();

        ImGui::SetNextItemWidth(150.0f);

        if (focusRename)
        {
            ImGui::SetKeyboardFocusHere();
            focusRename = false;
        }

        if (ImGui::InputText(
            "##RenameInput",
            renameBuffer,
            sizeof(renameBuffer),
            ImGuiInputTextFlags_EnterReturnsTrue |
            ImGuiInputTextFlags_AutoSelectAll))
        {
            object.SetName(renameBuffer);
            renamingObject = nullptr;
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            renamingObject = nullptr;
        }
    }

    // ========================================================
    // DRAG SOURCE
    // ========================================================

    if (ImGui::BeginDragDropSource())
    {
        GameObject* draggedObject = &object;

        ImGui::SetDragDropPayload(
            "GAMEOBJECT",
            &draggedObject,
            sizeof(GameObject*)
        );

        ImGui::Text(
            "Move: %s",
            object.GetName().c_str()
        );

        ImGui::EndDragDropSource();
    }

    // ========================================================
    // DROP TARGET
    // ========================================================

    if (ImGui::BeginDragDropTarget())
    {
        if (const ImGuiPayload* payload =
            ImGui::AcceptDragDropPayload("GAMEOBJECT"))
        {
            GameObject* draggedObject =
                *static_cast<GameObject**>(payload->Data);

            if (draggedObject != nullptr &&
                draggedObject != &object)
            {
                pendingReparentObject = draggedObject;
                pendingReparentParent = &object;
            }
        }

        ImGui::EndDragDropTarget();
    }

    // ========================================================
    // CHILDREN
    // ========================================================

    if (opened)
    {
        for (const auto& child : object.GetChildren())
        {
            if (child)
                DrawHierarchyNode(*child);
        }

        ImGui::TreePop();
    }
}



void Editor::DrawProjectWindow()
{
    namespace fs = std::filesystem;

    const fs::path assetsRoot =
        fs::path(SUPERENGINE_PROJECT_ROOT) / "Assets";

    if (!fs::exists(assetsRoot))
        return;

    std::vector<ProjectFolderTarget> folderTargets;

    // ========================================================
    // FOLDER POPUP STATE
    // ========================================================

    static char folderNameBuffer[128] = "New Folder";

    static bool openFolderPopup = false;
    static fs::path folderCreationParent;
    static fs::path folderToRename;
    static std::vector<Mesh> previewCPUMeshes;
    static std::string previewAssetPath;

    // ========================================================
    // ASSET SELECTION AND DELETE STATE
    // ========================================================

    static std::string selectedAssetPath;
    static std::string pendingDeleteAssetPath;

    static bool openDeleteConfirmation = false;

    // Tamaño de las miniaturas del Project Window.
    static float projectThumbnailSize = 88.0f;

    static bool renamingFolder = false;
    static bool focusFolderName = false;

    if (!ImGui::Begin("Project", &showProject))
    {
        ImGui::End();
        return;
    }

    const ImVec2 projectWindowMin = ImGui::GetWindowPos();
    const ImVec2 projectWindowSize = ImGui::GetWindowSize();

    const ImVec2 projectWindowMax(
        projectWindowMin.x + projectWindowSize.x,
        projectWindowMin.y + projectWindowSize.y
    );

    // ========================================================
    // IMPORT SETTINGS POPUP
    // ========================================================

    static bool openImportSettingsPopup = false;
    static bool initializeImportSettings = false;

    static std::string importSettingsAssetPath;

    static char importGlobalScale[32] = "1.0";

    static int importUpAxis = 1;
    static int importForwardAxis = 5;

    static int importFiltering = 2;
    static int importWrapping = 0;

    static bool importFlipX = false;
    static bool importFlipY = true;

    // ========================================================
    // BREADCRUMB
    // ========================================================

    ImGui::Text("Assets");

    fs::path relativePath =
        fs::path(projectCurrentPath).lexically_relative("Assets");

    fs::path currentFolder = assetsRoot / relativePath;

    if (!fs::exists(currentFolder) ||
        !fs::is_directory(currentFolder))
    {
        projectCurrentPath = "Assets";
        currentFolder = assetsRoot;
    }

    ImGui::SameLine();

    if (ImGui::Button("Root"))
    {
        projectCurrentPath = "Assets";
    }

    ImGui::Separator();

    // ========================================================
    // FOLDER TREE
    // ========================================================

    ImGui::BeginChild(
        "ProjectFolderTree",
        ImVec2(200.0f, 0.0f),
        ImGuiChildFlags_Borders
    );

    DrawProjectFolderTree("Assets", folderTargets);

    ImGui::EndChild();

    ImGui::SameLine();

    // ========================================================
    // CURRENT FOLDER CONTENT
    // ========================================================

    ImGui::BeginChild(
        "ProjectContent",
        ImVec2(0.0f, 0.0f),
        ImGuiChildFlags_Borders
    );

    ImGui::Text("%s", projectCurrentPath.c_str());
    ImGui::Separator();

    // ========================================================
// PROJECT GRID SETTINGS
// ========================================================

    ImGui::SetNextItemWidth(150.0f);
    ImGui::SliderFloat(
        "Thumbnail Size",
        &projectThumbnailSize,
        48.0f,
        160.0f,
        "%.0f"
    );

    ImGui::Separator();

    std::error_code error;

    const float tileWidth = (std::max)(projectThumbnailSize + 24.0f, 112.0f);
    const float tileHeight = projectThumbnailSize + 48.0f;

    const float availableWidth = ImGui::GetContentRegionAvail().x;

    const int columns = (std::max)(
        1,
        static_cast<int>(availableWidth / tileWidth)
        );

    Engine& engine = Engine::GetInstance();

    const AssetDatabase* database = nullptr;

    if (engine.resourceManager != nullptr)
    {
        database = &engine.resourceManager->GetAssetDatabase();
    }

    int column = 0;

    for (const auto& entry :
        fs::directory_iterator(currentFolder, error))
    {
        if (error)
            break;

        const std::string name =
            entry.path().filename().string();

        if (!entry.is_directory() &&
            entry.path().extension() == ".meta")
        {
            continue;
        }

        const fs::path itemPath = entry.path();

        ImGui::PushID(itemPath.string().c_str());

        ImGui::BeginGroup();

        // ----------------------------------------------------
        // THUMBNAIL BUTTON
        // ----------------------------------------------------

        const ImVec2 buttonSize(
            tileWidth - 8.0f,
            projectThumbnailSize + 8.0f
        );

        ImGui::InvisibleButton(
            "AssetThumbnail",
            buttonSize
        );

        const ImVec2 itemMin = ImGui::GetItemRectMin();
        const ImVec2 itemMax = ImGui::GetItemRectMax();

        // ----------------------------------------------------
        // ASSET SELECTION
        // ----------------------------------------------------

        const bool assetLeftClicked =
            ImGui::IsItemClicked(ImGuiMouseButton_Left);

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        const ImVec2 center(
            (itemMin.x + itemMax.x) * 0.5f,
            (itemMin.y + itemMax.y) * 0.5f
        );

        const float halfSize = projectThumbnailSize * 0.5f;

        const ImVec2 imageMin(
            center.x - halfSize,
            center.y - halfSize
        );

        const ImVec2 imageMax(
            center.x + halfSize,
            center.y + halfSize
        );

        // Fondo de la miniatura.
        drawList->AddRectFilled(
            itemMin,
            itemMax,
            IM_COL32(45, 47, 53, 255),
            5.0f
        );

        drawList->AddRect(
            itemMin,
            itemMax,
            IM_COL32(75, 78, 86, 255),
            5.0f
        );

        bool isFolder = entry.is_directory();

        const AssetInfo* asset = nullptr;

        if (!isFolder && database != nullptr)
        {
            asset = database->FindByPath(
                fs::absolute(itemPath).string()
            );
        }

        // ----------------------------------------------------
        // SELECT ASSET
        // ----------------------------------------------------

        if (!isFolder && assetLeftClicked && asset != nullptr)
        {
            selectedAssetPath =
                fs::absolute(itemPath).lexically_normal().string();
        }

        // ----------------------------------------------------
        // SELECTED ASSET HIGHLIGHT
        // ----------------------------------------------------

        if (!isFolder &&
            !selectedAssetPath.empty() &&
            fs::absolute(itemPath).lexically_normal().string()
            == selectedAssetPath)
        {
            drawList->AddRect(
                itemMin,
                itemMax,
                IM_COL32(70, 145, 255, 255),
                5.0f,
                0,
                2.5f
            );
        }

        const std::string extension =
            itemPath.extension().string();

        // ----------------------------------------------------
        // FOLDER PREVIEW
        // ----------------------------------------------------

        if (isFolder)
        {
            const float folderWidth = projectThumbnailSize * 0.72f;
            const float folderHeight = projectThumbnailSize * 0.48f;

            const ImVec2 folderMin(
                center.x - folderWidth * 0.5f,
                center.y - folderHeight * 0.35f
            );

            const ImVec2 folderMax(
                center.x + folderWidth * 0.5f,
                center.y + folderHeight * 0.65f
            );

            drawList->AddRectFilled(
                ImVec2(folderMin.x, folderMin.y - folderHeight * 0.18f),
                ImVec2(folderMin.x + folderWidth * 0.42f, folderMin.y),
                IM_COL32(220, 166, 65, 255),
                3.0f
            );

            drawList->AddRectFilled(
                folderMin,
                folderMax,
                IM_COL32(220, 166, 65, 255),
                5.0f
            );
        }

        // ----------------------------------------------------
        // TEXTURE PREVIEW
        // ----------------------------------------------------

        else if (asset != nullptr &&
            asset->assetType == "texture" &&
            engine.render != nullptr)
        {
            const GLuint textureID =
                engine.render->GetTexturePreview(asset->guid);

            if (textureID != 0)
            {
                drawList->AddImage(
                    (ImTextureID)(intptr_t)textureID,
                    imageMin,
                    imageMax,
                    ImVec2(0.0f, 1.0f),
                    ImVec2(1.0f, 0.0f)
                );
            }
            else
            {
                drawList->AddText(
                    ImVec2(center.x - 25.0f, center.y - 7.0f),
                    IM_COL32(220, 220, 220, 255),
                    "IMAGE"
                );
            }
        }

        // ----------------------------------------------------
        // MODEL PREVIEW PLACEHOLDER
        // ----------------------------------------------------

        else if (asset != nullptr &&
            asset->assetType == "model")
        {
            // ========================================================
// REAL 3D MODEL THUMBNAIL
// ========================================================

            Engine& modelEngine = Engine::GetInstance();

            GLuint thumbnailTexture = 0;

            if (modelEngine.render != nullptr &&
                modelEngine.resourceManager != nullptr)
            {
                const AssetDatabase& assetDatabase =
                    modelEngine.resourceManager->GetAssetDatabase();

                const AssetInfo* modelAsset =
                    assetDatabase.FindByPath(
                        fs::absolute(itemPath).string()
                    );

                if (modelAsset != nullptr &&
                    modelAsset->assetType == "model")
                {
                    // 1. Comprobar si ya existe la miniatura.
                    thumbnailTexture =
                        modelEngine.render->GetModelThumbnail(
                            modelAsset->guid
                        );

                    // 2. Si no existe, generar el preview.
                    if (thumbnailTexture == 0)
                    {
                        std::vector<Mesh> cpuMeshes;
                        std::string outputBinaryPath;

                        const bool imported =
                            ModelImporter::ImportModel(
                                itemPath.string(),
                                modelAsset->guid,
                                assetDatabase,
                                cpuMeshes,
                                outputBinaryPath,
                                false
                            );

                        if (imported)
                        {
                            const bool uploaded =
                                modelEngine.render->SetModelPreviewMeshes(
                                    cpuMeshes
                                );

                            if (uploaded)
                            {
                                thumbnailTexture =
                                    modelEngine.render->CreateModelThumbnail(
                                        modelAsset->guid,
                                        128,
                                        128
                                    );
                            }

                            // Liberar los meshes GPU temporales.
                            modelEngine.render->ClearModelPreview();
                        }
                    }
                }
            }

            // 3. Mostrar la miniatura.
            if (thumbnailTexture != 0)
            {
                ImVec2 imageMin = ImGui::GetItemRectMin();
                ImVec2 imageMax = ImGui::GetItemRectMax();

                ImGui::GetWindowDrawList()->AddImage(
                    (ImTextureID)(intptr_t)thumbnailTexture,
                    imageMin,
                    imageMax,
                    ImVec2(0, 1),
                    ImVec2(1, 0)
                );
            }
        }

        // ----------------------------------------------------
        // OTHER FILE TYPES
        // ----------------------------------------------------

        else
        {
            const char* fileType = "FILE";
            ImU32 fileColor = IM_COL32(145, 150, 160, 255);

            if (extension == ".glsl" ||
                extension == ".vert" ||
                extension == ".frag")
            {
                fileType = "SHADER";
                fileColor = IM_COL32(180, 125, 220, 255);
            }
            else if (extension == ".json")
            {
                fileType = "JSON";
                fileColor = IM_COL32(220, 175, 90, 255);
            }
            else if (extension == ".scene")
            {
                fileType = "SCENE";
                fileColor = IM_COL32(100, 190, 145, 255);
            }

            drawList->AddRectFilled(
                ImVec2(center.x - 25.0f, center.y - 32.0f),
                ImVec2(center.x + 25.0f, center.y + 32.0f),
                fileColor,
                5.0f
            );

            const ImVec2 textSize = ImGui::CalcTextSize(fileType);

            drawList->AddText(
                ImVec2(
                    center.x - textSize.x * 0.5f,
                    center.y - textSize.y * 0.5f
                ),
                IM_COL32(255, 255, 255, 255),
                fileType
            );
        }

        // ----------------------------------------------------
        // FOLDER DOUBLE CLICK
        // ----------------------------------------------------

        if (isFolder &&
            ImGui::IsItemHovered() &&
            ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            const fs::path relativeFolderPath =
                itemPath.lexically_relative(assetsRoot);

            projectCurrentPath =
                (fs::path("Assets") / relativeFolderPath)
                .generic_string();
        }

        // ----------------------------------------------------
        // FOLDER DROP TARGET
        // ----------------------------------------------------

        if (isFolder)
        {
            const fs::path relativeFolderPath =
                itemPath.lexically_relative(assetsRoot);

            const std::string relativeFolderString =
                (fs::path("Assets") / relativeFolderPath)
                .generic_string();

            folderTargets.push_back({
                relativeFolderString,
                itemMin.x,
                itemMin.y,
                itemMax.x,
                itemMax.y
                });

            // Context menu de carpeta.
            if (ImGui::BeginPopupContextItem("FolderContext"))
            {
                if (ImGui::MenuItem("New Folder"))
                {
                    folderCreationParent = itemPath;
                    folderToRename.clear();

                    strcpy_s(
                        folderNameBuffer,
                        sizeof(folderNameBuffer),
                        "New Folder"
                    );

                    renamingFolder = false;
                    focusFolderName = true;
                    openFolderPopup = true;
                }

                if (ImGui::MenuItem("Rename"))
                {
                    folderToRename = itemPath;
                    folderCreationParent.clear();

                    strcpy_s(
                        folderNameBuffer,
                        sizeof(folderNameBuffer),
                        name.c_str()
                    );

                    renamingFolder = true;
                    focusFolderName = true;
                    openFolderPopup = true;
                }

                ImGui::EndPopup();
            }
        }

        // ----------------------------------------------------
        // FILE CONTEXT MENU
        // ----------------------------------------------------


        else if (ImGui::BeginPopupContextItem("FileContext"))
        {
            if (asset != nullptr)
            {
                // Seleccionar también al abrir el menú contextual.
                selectedAssetPath =
                    fs::absolute(itemPath).lexically_normal().string();

                // ------------------------------------------------
                // IMPORT SETTINGS
                // ------------------------------------------------

                if (asset->assetType == "model" ||
                    asset->assetType == "texture")
                {
                    if (ImGui::MenuItem("Import Settings"))
                    {
                        importSettingsAssetPath =
                            fs::absolute(itemPath).string();

                        initializeImportSettings = true;
                        openImportSettingsPopup = true;
                    }
                }
                else
                {
                    ImGui::TextDisabled(
                        "No import settings available"
                    );
                }

                ImGui::Separator();

                // ------------------------------------------------
                // DELETE
                // ------------------------------------------------

                if (ImGui::MenuItem("Delete"))
                {
                    pendingDeleteAssetPath =
                        fs::absolute(itemPath).lexically_normal().string();

                    openDeleteConfirmation = true;
                }
            }

            ImGui::EndPopup();
        }

        // ----------------------------------------------------
        // MODEL DRAG SOURCE
        // ----------------------------------------------------

        if (!isFolder &&
            asset != nullptr &&
            asset->assetType == "model" &&
            ImGui::BeginDragDropSource())
        {
            ImGui::SetDragDropPayload(
                "ASSET_MODEL_GUID",
                asset->guid.c_str(),
                asset->guid.size() + 1
            );

            ImGui::Text(
                "Model: %s",
                name.c_str()
            );

            ImGui::EndDragDropSource();
        }
        // ----------------------------------------------------
        // TEXTURE DRAG SOURCE
        // ----------------------------------------------------

        if (!isFolder &&
            asset != nullptr &&
            asset->assetType == "texture" &&
            ImGui::BeginDragDropSource())
        {
            ImGui::SetDragDropPayload(
                "ASSET_TEXTURE_GUID",
                asset->guid.c_str(),
                asset->guid.size() + 1
            );

            ImGui::Text(
                "Texture: %s",
                name.c_str()
            );

            ImGui::EndDragDropSource();
        }
        // ----------------------------------------------------
        // ASSET NAME
        // ----------------------------------------------------

        ImGui::SetCursorPosX(
            ImGui::GetCursorPosX() + 2.0f
        );

        ImGui::PushTextWrapPos(
            ImGui::GetCursorPosX() + tileWidth - 12.0f
        );

        ImGui::Text(
            "%s",
            name.c_str()
        );

        ImGui::PopTextWrapPos();

        ImGui::EndGroup();

        ImGui::PopID();

        // ----------------------------------------------------
        // NEXT GRID COLUMN
        // ----------------------------------------------------

        ++column;

        if (column < columns)
            ImGui::SameLine();
        else
            column = 0;
    }

    // ========================================================
    // DELETE KEY
    // ========================================================

    if (!selectedAssetPath.empty() &&
        ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
        !ImGui::GetIO().WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Delete))
    {
        pendingDeleteAssetPath = selectedAssetPath;
        openDeleteConfirmation = true;
    }

    // ========================================================
    // BACKGROUND CONTEXT MENU
    // ========================================================

    if (ImGui::BeginPopupContextWindow(
        "ProjectBackgroundContext",
        ImGuiPopupFlags_MouseButtonRight |
        ImGuiPopupFlags_NoOpenOverItems))
    {
        if (ImGui::MenuItem("New Folder"))
        {
            folderCreationParent = currentFolder;
            folderToRename.clear();

            strcpy_s(
                folderNameBuffer,
                sizeof(folderNameBuffer),
                "New Folder"
            );

            renamingFolder = false;
            focusFolderName = true;
            openFolderPopup = true;
        }

        ImGui::EndPopup();
    }

    ImGui::EndChild();


    // ========================================================
    // DELETE ASSET CONFIRMATION
    // ========================================================

    if (openDeleteConfirmation)
    {
        ImGui::OpenPopup("Delete Asset Confirmation");
        openDeleteConfirmation = false;
    }

    if (ImGui::BeginPopupModal(
        "Delete Asset Confirmation",
        nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextWrapped(
            "This will permanently delete the asset and its "
            "imported data from Library."
        );

        ImGui::TextWrapped(
            "This action cannot be undone."
        );

        ImGui::Spacing();

        ImGui::Separator();

        ImGui::Spacing();

        ImGui::Text(
            "Asset: %s",
            fs::path(pendingDeleteAssetPath)
            .filename().string().c_str()
        );

        ImGui::Spacing();

        // ------------------------------------------------
        // CONFIRM DELETE
        // ------------------------------------------------

        if (ImGui::Button("Delete", ImVec2(120.0f, 0.0f)))
        {
            Engine& engine = Engine::GetInstance();

            if (engine.resourceManager != nullptr)
            {
                if (engine.resourceManager->DeleteAsset(
                    pendingDeleteAssetPath))
                {
                    LOG("Asset deleted from Project Window");

                    selectedAssetPath.clear();
                    pendingDeleteAssetPath.clear();
                }
                else
                {
                    LOG("ERROR: Could not delete selected asset");
                }
            }

            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        // ------------------------------------------------
        // CANCEL
        // ------------------------------------------------

        if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
        {
            pendingDeleteAssetPath.clear();

            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }


    // ========================================================
    // IMPORT SETTINGS WINDOW
    // ========================================================

    if (openImportSettingsPopup)
    {
        ImGui::OpenPopup("Import Settings");
        openImportSettingsPopup = false;
    }

    if (initializeImportSettings)
    {
        bool previewSettingsChanged = false;
        initializeImportSettings = false;

        Engine& engine = Engine::GetInstance();

        if (engine.resourceManager != nullptr)
        {
            const AssetInfo* asset =
                engine.resourceManager->GetAssetDatabase()
                .FindByPath(importSettingsAssetPath);

            if (asset != nullptr)
            {
                auto GetOption = [&](const std::string& key,
                    const std::string& defaultValue)
                    {
                        auto it = asset->importOptions.find(key);

                        return it != asset->importOptions.end()
                            ? it->second
                            : defaultValue;
                    };

                // Model settings.
                const std::string scale =
                    GetOption("option.global_scale", "1.0");

                strcpy_s(
                    importGlobalScale,
                    sizeof(importGlobalScale),
                    scale.c_str()
                );

                const char* axisOptions[] =
                {
                    "X", "-X", "Y", "-Y", "Z", "-Z"
                };

                const std::string up =
                    GetOption("option.up_axis", "Y");

                const std::string forward =
                    GetOption("option.forward_axis", "-Z");

                for (int i = 0; i < 6; ++i)
                {
                    if (up == axisOptions[i])
                        importUpAxis = i;

                    if (forward == axisOptions[i])
                        importForwardAxis = i;
                }

                // Texture settings.
                const std::string filtering =
                    GetOption("option.filtering", "trilinear");

                const std::string wrapping =
                    GetOption("option.wrapping", "repeat");

                const char* filteringOptions[] =
                {
                    "Nearest", "Linear", "Trilinear"
                };

                const char* wrappingOptions[] =
                {
                    "Repeat", "Clamp to Edge", "Mirrored Repeat"
                };

                if (filtering == "nearest")
                    importFiltering = 0;
                else if (filtering == "linear")
                    importFiltering = 1;
                else
                    importFiltering = 2;

                if (wrapping == "clamp")
                    importWrapping = 1;
                else if (wrapping == "mirrored_repeat")
                    importWrapping = 2;
                else
                    importWrapping = 0;

                importFlipX =
                    GetOption("option.flip_horizontal", "false") == "true";

                importFlipY =
                    GetOption("option.flip_vertical", "true") == "true";

                // ====================================================
                // LOAD MODEL PREVIEW
                // ====================================================

                if (asset->assetType == "model" &&
                    engine.render != nullptr)
                {
                    // Evitar conservar el preview del modelo anterior.
                    engine.render->ClearModelPreview();

                    previewCPUMeshes.clear();

                    std::string previewBinaryPath;

                    const bool imported =
                        ModelImporter::ImportModel(
                            importSettingsAssetPath,
                            asset->guid,
                            engine.resourceManager->GetAssetDatabase(),
                            previewCPUMeshes,
                            previewBinaryPath,
                            false // No escribir en Library.
                        );

                    if (imported)
                    {
                        engine.render->SetModelPreviewMeshes(
                            previewCPUMeshes
                        );

                        previewAssetPath = importSettingsAssetPath;
                    }
                    else
                    {
                        AddConsoleLog(
                            "Could not load model preview: " +
                            importSettingsAssetPath
                        );
                    }

                    // Render ya tiene sus propios recursos GPU.
                    previewCPUMeshes.clear();
                }
                // ====================================================
                // LOAD TEXTURE PREVIEW
                // ====================================================

                if (asset->assetType == "texture" &&
                    engine.render != nullptr)
                {
                    std::map<std::string, std::string> options;

                    options["option.flip_horizontal"] =
                        importFlipX ? "true" : "false";

                    options["option.flip_vertical"] =
                        importFlipY ? "true" : "false";

                    const char* filteringOptions[] =
                    {
                        "nearest", "linear", "trilinear"
                    };

                    const char* wrappingOptions[] =
                    {
                        "repeat", "clamp", "mirrored_repeat"
                    };

                    options["option.filtering"] =
                        filteringOptions[importFiltering];

                    options["option.wrapping"] =
                        wrappingOptions[importWrapping];

                    Texture previewTexture;

                    if (engine.resourceManager->LoadTexture(
                        importSettingsAssetPath.c_str(),
                        previewTexture,
                        &options))
                    {
                        engine.render->UpdateImportSettingsTexturePreview(
                            previewTexture,
                            options["option.filtering"],
                            options["option.wrapping"]
                        );
                    }
                    else
                    {
                        AddConsoleLog(
                            "Could not load texture preview: " +
                            importSettingsAssetPath
                        );
                    }
                }
            }
        }
    }

    ImGui::SetNextWindowSize(
        ImVec2(760.0f, 480.0f),
        ImGuiCond_Appearing
    );

    if (ImGui::BeginPopupModal(
        "Import Settings",
        nullptr,
        ImGuiWindowFlags_NoResize))
    {
        Engine& engine = Engine::GetInstance();

        const AssetInfo* asset = nullptr;

        if (engine.resourceManager != nullptr)
        {
            asset = engine.resourceManager
                ->GetAssetDatabase()
                .FindByPath(importSettingsAssetPath);
        }

        if (asset == nullptr)
        {
            ImGui::TextColored(
                ImVec4(1, 0.3f, 0.3f, 1),
                "Asset not found."
            );
        }
        else
        {
            const bool isModel = asset->assetType == "model";
            const bool isTexture = asset->assetType == "texture";

            ImGui::Text(
                "Import Settings: %s",
                std::filesystem::path(importSettingsAssetPath)
                .filename().string().c_str()
            );

            ImGui::TextDisabled(
                "Importer: %s",
                asset->importer.c_str()
            );

            ImGui::Separator();

            // =================================================
            // LEFT PANEL: OPTIONS
            // =================================================

            bool importSettingsChanged = false;

            ImGui::BeginChild(
                "ImportSettingsOptions",
                ImVec2(350.0f, -45.0f),
                true
            );

            if (isModel)
            {
                ImGui::Text("MODEL SETTINGS");
                ImGui::Separator();

                ImGui::Text("Geometry");

                ImGui::SetNextItemWidth(-1.0f);

                importSettingsChanged |= ImGui::InputText(
                    "Global Scale",
                    importGlobalScale,
                    sizeof(importGlobalScale)
                );

                ImGui::Spacing();
                ImGui::Text("Coordinate System");

                const char* axisOptions[] =
                {
                    "X", "-X", "Y", "-Y", "Z", "-Z"
                };

                ImGui::SetNextItemWidth(-1.0f);

                importSettingsChanged |= ImGui::Combo(
                    "Up Axis",
                    &importUpAxis,
                    axisOptions,
                    IM_ARRAYSIZE(axisOptions)
                );

                ImGui::SetNextItemWidth(-1.0f);

                importSettingsChanged |= ImGui::Combo(
                    "Forward Axis",
                    &importForwardAxis,
                    axisOptions,
                    IM_ARRAYSIZE(axisOptions)
                );

                ImGui::Spacing();
                ImGui::Separator();

                ImGui::Text("Additional Options");

                ImGui::BeginDisabled();

                bool triangulate = true;
                bool ignoreCameras = true;
                bool ignoreLights = true;

                ImGui::Checkbox("Triangulate", &triangulate);
                ImGui::Checkbox("Ignore Cameras", &ignoreCameras);
                ImGui::Checkbox("Ignore Lights", &ignoreLights);

                ImGui::EndDisabled();

                ImGui::TextDisabled(
                    "These options are currently fixed by the importer."
                );
            }
            else if (isTexture)
            {
                ImGui::Text("TEXTURE SETTINGS");
                ImGui::Separator();

                ImGui::Text("Filtering");

                const char* filteringOptions[] =
                {
                    "Nearest", "Linear", "Trilinear"
                };

                ImGui::SetNextItemWidth(-1.0f);

                importSettingsChanged |= ImGui::Combo(
                    "Filter Mode",
                    &importFiltering,
                    filteringOptions,
                    IM_ARRAYSIZE(filteringOptions)
                );

                ImGui::Spacing();

                ImGui::Text("Wrapping");

                const char* wrappingOptions[] =
                {
                    "Repeat",
                    "Clamp to Edge",
                    "Mirrored Repeat"
                };

                ImGui::SetNextItemWidth(-1.0f);

                importSettingsChanged |= ImGui::Combo(
                    "Wrap Mode",
                    &importWrapping,
                    wrappingOptions,
                    IM_ARRAYSIZE(wrappingOptions)
                );

                ImGui::Spacing();
                ImGui::Separator();

                ImGui::Text("Image Transform");

                importSettingsChanged |= ImGui::Checkbox(
                    "Flip Horizontally (X)",
                    &importFlipX
                );

                importSettingsChanged |= ImGui::Checkbox(
                    "Flip Vertically (Y)",
                    &importFlipY
                );
            }

            ImGui::EndChild();

            ImGui::SameLine();

            // ====================================================
            // UPDATE IMPORT PREVIEW WHEN SETTINGS CHANGE
            // ====================================================

            if (importSettingsChanged && engine.render != nullptr)
            {
                if (isModel)
                {
                    float scale = 1.0f;
                    bool validScale = true;

                    try
                    {
                        scale = std::stof(importGlobalScale);

                        if (!std::isfinite(scale) || scale <= 0.0f)
                            validScale = false;
                    }
                    catch (...)
                    {
                        validScale = false;
                    }

                    // No intentamos importar mientras el valor sea inválido.
                    if (validScale)
                    {
                        const char* axisOptions[] =
                        {
                            "X", "-X", "Y", "-Y", "Z", "-Z"
                        };

                        std::map<std::string, std::string> options;

                        options["option.global_scale"] =
                            std::to_string(scale);

                        options["option.up_axis"] =
                            axisOptions[importUpAxis];

                        options["option.forward_axis"] =
                            axisOptions[importForwardAxis];

                        // Eliminar el preview anterior.
                        engine.render->ClearModelPreview();

                        previewCPUMeshes.clear();

                        std::string previewBinaryPath;

                        const bool imported =
                            ModelImporter::ImportModel(
                                importSettingsAssetPath,
                                asset->guid,
                                engine.resourceManager->GetAssetDatabase(),
                                previewCPUMeshes,
                                previewBinaryPath,
                                false,
                                &options
                            );

                        if (imported)
                        {
                            engine.render->SetModelPreviewMeshes(
                                previewCPUMeshes
                            );
                        }
                        else
                        {
                            AddConsoleLog(
                                "Could not update model preview: " +
                                importSettingsAssetPath
                            );
                        }

                        // Render ya tiene sus recursos GPU.
                        previewCPUMeshes.clear();
                    }
                }
                else if (isTexture)
                {
                    const char* filteringOptions[] =
                    {
                        "nearest", "linear", "trilinear"
                    };

                    const char* wrappingOptions[] =
                    {
                        "repeat", "clamp", "mirrored_repeat"
                    };

                    std::map<std::string, std::string> options;

                    options["option.flip_horizontal"] =
                        importFlipX ? "true" : "false";

                    options["option.flip_vertical"] =
                        importFlipY ? "true" : "false";

                    options["option.filtering"] =
                        filteringOptions[importFiltering];

                    options["option.wrapping"] =
                        wrappingOptions[importWrapping];

                    Texture previewTexture;

                    if (engine.resourceManager->LoadTexture(
                        importSettingsAssetPath.c_str(),
                        previewTexture,
                        &options))
                    {
                        engine.render->UpdateImportSettingsTexturePreview(
                            previewTexture,
                            options["option.filtering"],
                            options["option.wrapping"]
                        );
                    }
                    else
                    {
                        AddConsoleLog(
                            "Could not update texture preview: " +
                            importSettingsAssetPath
                        );
                    }
                }
            }

            // =================================================
            // RIGHT PANEL: PREVIEW
            // =================================================

            ImGui::BeginChild(
                "ImportSettingsPreview",
                ImVec2(0.0f, -45.0f),
                true
            );

            ImGui::Text("PREVIEW");
            ImGui::Separator();

            if (isTexture)
            {
                ImGui::TextWrapped("Texture preview");

                if (engine.render != nullptr)
                {
                    // Cargar la textura original para obtener sus dimensiones.
                    engine.render->GetTexturePreview(asset->guid);

                    // Obtener la textura OpenGL del preview de Import Settings.
                    const GLuint previewTexture =
                        engine.render->GetImportSettingsTexturePreview();

                    int textureWidth = 0;
                    int textureHeight = 0;

                    const bool hasTextureInfo =
                        engine.render->GetOverrideTextureInfo(
                            asset->guid,
                            textureWidth,
                            textureHeight
                        );

                    if (previewTexture == 0)
                    {
                        ImGui::TextColored(
                            ImVec4(1, 0, 0, 1),
                            "ERROR: Texture could not be loaded."
                        );
                    }
                    else if (!hasTextureInfo ||
                        textureWidth <= 0 ||
                        textureHeight <= 0)
                    {
                        ImGui::TextColored(
                            ImVec4(1, 0, 0, 1),
                            "ERROR: Invalid texture dimensions."
                        );
                    }
                    else
                    {
                        const ImVec2 available =
                            ImGui::GetContentRegionAvail();

                        const float scale = std::min(
                            available.x / static_cast<float>(textureWidth),
                            available.y / static_cast<float>(textureHeight)
                        );

                        const ImVec2 imageSize(
                            textureWidth * scale,
                            textureHeight * scale
                        );

                        ImGui::SetCursorPosX(
                            ImGui::GetCursorPosX() +
                            (available.x - imageSize.x) * 0.5f
                        );

                        ImVec2 uv0(
                            importFlipX ? 1.0f : 0.0f,
                            importFlipY ? 1.0f : 0.0f
                        );

                        ImVec2 uv1(
                            importFlipX ? 0.0f : 1.0f,
                            importFlipY ? 0.0f : 1.0f
                        );

                        ImGui::Image(
                            (ImTextureID)(intptr_t)previewTexture,
                            imageSize,
                            uv0,
                            uv1
                        );
                    }
                }
            }
            else if (isModel)
            {
                ImGui::Text("3D MODEL PREVIEW");
                ImGui::Separator();

                if (engine.render != nullptr)
                {
                    ImVec2 available = ImGui::GetContentRegionAvail();

                    const int previewWidth =
                        (std::max)(1, static_cast<int>(available.x));

                    const int previewHeight =
                        (std::max)(1, static_cast<int>(available.y - 30.0f));

                    const GLuint previewTexture =
                        engine.render->RenderModelPreview(
                            previewWidth,
                            previewHeight
                        );

                    if (previewTexture != 0)
                    {
                        ImGui::Image(
                            (ImTextureID)(intptr_t)previewTexture,
                            ImVec2(
                                static_cast<float>(previewWidth),
                                static_cast<float>(previewHeight)
                            ),
                            ImVec2(0.0f, 1.0f),
                            ImVec2(1.0f, 0.0f)
                        );
                    }
                    else
                    {
                        ImGui::TextDisabled(
                            "No model available for preview."
                        );
                    }
                }
            }

            ImGui::EndChild();

            // =================================================
            // FOOTER
            // =================================================

            ImGui::Separator();

            if (ImGui::Button("Apply", ImVec2(120.0f, 0.0f)))
            {
                std::map<std::string, std::string> options;

                if (isModel)
                {
                    float scale = 1.0f;

                    try
                    {
                        scale = std::stof(importGlobalScale);

                        if (!std::isfinite(scale) || scale <= 0.0f)
                            throw std::invalid_argument("Invalid scale");
                    }
                    catch (...)
                    {
                        AddConsoleLog(
                            "Invalid global scale. Enter a positive number."
                        );

                        ImGui::EndPopup();
                        return;
                    }

                    const char* axisOptions[] =
                    {
                        "X", "-X", "Y", "-Y", "Z", "-Z"
                    };

                    options["option.global_scale"] =
                        std::to_string(scale);

                    options["option.up_axis"] =
                        axisOptions[importUpAxis];

                    options["option.forward_axis"] =
                        axisOptions[importForwardAxis];
                }
                else if (isTexture)
                {
                    const char* filteringOptions[] =
                    {
                        "nearest", "linear", "trilinear"
                    };

                    const char* wrappingOptions[] =
                    {
                        "repeat", "clamp", "mirrored_repeat"
                    };

                    options["option.filtering"] =
                        filteringOptions[importFiltering];

                    options["option.wrapping"] =
                        wrappingOptions[importWrapping];

                    options["option.flip_horizontal"] =
                        importFlipX ? "true" : "false";

                    options["option.flip_vertical"] =
                        importFlipY ? "true" : "false";
                }

                if (engine.resourceManager->GetAssetDatabase()
                    .UpdateImportOptions(
                        importSettingsAssetPath,
                        options))
                {
                    if (engine.resourceManager->ReimportAsset(
                        importSettingsAssetPath))
                    {
                        // Obtener el GUID del asset actualizado.
                        const AssetInfo* updatedAsset =
                            engine.resourceManager->GetAssetDatabase()
                            .FindByPath(importSettingsAssetPath);

                        // Invalidar las previews almacenadas en Render.
                        if (engine.render != nullptr && updatedAsset != nullptr)
                        {
                            const std::string normalizedPath =
                                std::filesystem::absolute(importSettingsAssetPath)
                                .lexically_normal()
                                .string();

                            engine.render->InvalidateAssetPreview(
                                normalizedPath,
                                updatedAsset->guid
                            );
                        }

                        AddConsoleLog(
                            "Asset reimported successfully: " +
                            std::filesystem::path(importSettingsAssetPath)
                            .filename().string()
                        );
                    }
                    else
                    {
                        AddConsoleLog(
                            "Settings saved, but asset reimport failed: " +
                            importSettingsAssetPath
                        );
                    }
                }
                else
                {
                    AddConsoleLog(
                        "Could not save import settings: " +
                        importSettingsAssetPath
                    );
                }

                if (engine.render != nullptr)
                {
                    engine.render->ClearModelPreview();
                    engine.render->ClearImportSettingsTexturePreview();
                }

                ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();

            if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)))
            {
                if (engine.render != nullptr)
                {
                    engine.render->ClearModelPreview();
                    engine.render->ClearImportSettingsTexturePreview();
                }

                ImGui::CloseCurrentPopup();
            }
        }

        ImGui::EndPopup();
    }


    // ========================================================
    // FOLDER NAME POPUP
    // ========================================================

    if (openFolderPopup)
    {
        ImGui::OpenPopup("FolderNamePopup");
        openFolderPopup = false;
    }

    if (ImGui::BeginPopupModal(
        "FolderNamePopup",
        nullptr,
        ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text(
            "%s",
            renamingFolder ? "Rename Folder" : "Create Folder"
        );

        ImGui::Separator();

        if (focusFolderName)
        {
            ImGui::SetKeyboardFocusHere();
            focusFolderName = false;
        }

        ImGui::SetNextItemWidth(250.0f);

        const bool enterPressed = ImGui::InputText(
            "##FolderName",
            folderNameBuffer,
            sizeof(folderNameBuffer),
            ImGuiInputTextFlags_EnterReturnsTrue |
            ImGuiInputTextFlags_AutoSelectAll
        );

        bool confirm = false;

        if (ImGui::Button(
            renamingFolder ? "Rename" : "Create"))
        {
            confirm = true;
        }

        if (enterPressed)
            confirm = true;

        ImGui::SameLine();

        if (ImGui::Button("Cancel"))
        {
            ImGui::CloseCurrentPopup();
        }

        // -----------------------------------------------
        // CREATE / RENAME
        // -----------------------------------------------

        if (confirm)
        {
            const std::string newName = folderNameBuffer;

            const fs::path newNamePath(newName);

            const bool validName =
                !newName.empty() &&
                newName != "." &&
                newName != ".." &&
                newNamePath.filename() == newNamePath &&
                !newNamePath.is_absolute();

            if (!validName)
            {
                LOG("ERROR: Invalid folder name");
                AddConsoleLog("Invalid folder name");
            }
            else
            {
                std::error_code folderError;

                if (renamingFolder)
                {
                    const fs::path newFolderPath =
                        folderToRename.parent_path() / newName;

                    if (newFolderPath == folderToRename)
                    {
                        ImGui::CloseCurrentPopup();
                    }
                    else if (fs::exists(newFolderPath))
                    {
                        LOG("ERROR: A folder with that name already exists");
                        AddConsoleLog(
                            "A folder with that name already exists"
                        );
                    }
                    else
                    {
                        fs::rename(
                            folderToRename,
                            newFolderPath,
                            folderError
                        );

                        if (folderError)
                        {
                            LOG(
                                "ERROR: Could not rename folder: %s",
                                folderError.message().c_str()
                            );

                            AddConsoleLog(
                                "Could not rename folder"
                            );
                        }
                        else
                        {
                            // Si estábamos dentro de la carpeta
                            // renombrada, actualizar la ruta actual.

                            const fs::path oldRelative =
                                folderToRename.lexically_relative(assetsRoot);

                            const fs::path newRelative =
                                newFolderPath.lexically_relative(assetsRoot);

                            const fs::path currentRelative =
                                fs::path(projectCurrentPath)
                                .lexically_relative("Assets");

                            if (currentRelative == oldRelative ||
                                std::mismatch(
                                    oldRelative.begin(),
                                    oldRelative.end(),
                                    currentRelative.begin(),
                                    currentRelative.end()
                                ).first == oldRelative.end())
                            {
                                projectCurrentPath =
                                    (fs::path("Assets") / newRelative)
                                    .generic_string();

                                if (currentRelative != oldRelative)
                                {
                                    const fs::path remaining =
                                        currentRelative.lexically_relative(
                                            oldRelative
                                        );

                                    projectCurrentPath =
                                        (fs::path("Assets") /
                                            newRelative /
                                            remaining)
                                        .generic_string();
                                }
                            }

                            LOG(
                                "Folder renamed: %s",
                                newFolderPath.string().c_str()
                            );

                            AddConsoleLog(
                                "Folder renamed: " + newName
                            );

                            Engine& engine = Engine::GetInstance();

                            if (engine.resourceManager != nullptr)
                            {
                                engine.resourceManager
                                    ->GetAssetDatabase()
                                    .Refresh(assetsRoot.string());
                            }

                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
                else
                {
                    const fs::path newFolderPath =
                        folderCreationParent / newName;

                    if (fs::exists(newFolderPath))
                    {
                        LOG("ERROR: Folder already exists");
                        AddConsoleLog("Folder already exists");
                    }
                    else
                    {
                        fs::create_directory(
                            newFolderPath,
                            folderError
                        );

                        if (folderError)
                        {
                            LOG(
                                "ERROR: Could not create folder: %s",
                                folderError.message().c_str()
                            );

                            AddConsoleLog(
                                "Could not create folder"
                            );
                        }
                        else
                        {
                            LOG(
                                "Folder created: %s",
                                newFolderPath.string().c_str()
                            );

                            AddConsoleLog(
                                "Folder created: " + newName
                            );

                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
            }
        }

        ImGui::EndPopup();
    }

    // ========================================================
    // EXTERNAL FILE DROP
    // ========================================================

    if (!pendingExternalDrops.empty())
    {
        bool copiedAnyFile = false;
        std::vector<std::string> copiedAssetPaths;

        for (const PendingExternalFileDrop& drop : pendingExternalDrops)
        {
            const bool insideProject =
                drop.x >= projectWindowMin.x &&
                drop.x <= projectWindowMax.x &&
                drop.y >= projectWindowMin.y &&
                drop.y <= projectWindowMax.y;

            if (!insideProject)
                continue;

            // Por defecto, utilizar la carpeta actual.

            std::string destinationFolder =
                projectCurrentPath.generic_string();

            // Comprobar si se ha soltado encima de una carpeta.

            for (const ProjectFolderTarget& target : folderTargets)
            {
                const bool insideFolder =
                    drop.x >= target.minX &&
                    drop.x <= target.maxX &&
                    drop.y >= target.minY &&
                    drop.y <= target.maxY;

                if (insideFolder)
                {
                    destinationFolder = target.path;
                    break;
                }
            }

            const fs::path sourcePath = fs::path(drop.path);

            if (!fs::exists(sourcePath) ||
                !fs::is_regular_file(sourcePath))
            {
                LOG(
                    "ERROR: Invalid dropped file: %s",
                    drop.path.c_str()
                );

                continue;
            }

            const fs::path relativeDestination =
                fs::path(destinationFolder).lexically_relative("Assets");

            const fs::path destinationDirectory =
                assetsRoot / relativeDestination;

            const fs::path destinationPath =
                destinationDirectory / sourcePath.filename();

            std::error_code copyError;

            fs::copy_file(
                sourcePath,
                destinationPath,
                fs::copy_options::none,
                copyError
            );

            if (copyError)
            {
                LOG(
                    "ERROR: Could not copy asset: %s",
                    copyError.message().c_str()
                );

                continue;
            }

            LOG(
                "Asset copied to Assets: %s",
                destinationPath.string().c_str()
            );

            copiedAssetPaths.push_back(
                destinationPath.lexically_normal().string()
            );

            AddConsoleLog(
                "Asset copied: " +
                destinationPath.filename().string()
            );

            copiedAnyFile = true;
        }

        pendingExternalDrops.clear();

        // Actualizar AssetDatabase para crear los .meta.

        
if (copiedAnyFile)
{
    Engine& engine = Engine::GetInstance();

    if (engine.resourceManager != nullptr)
    {
        ResourceManager* resourceManager = engine.resourceManager.get();

        // Actualizar AssetDatabase y generar los .meta.
        if (!resourceManager->GetAssetDatabase().Refresh(
            assetsRoot.string()))
        {
            LOG("ERROR: Could not refresh AssetDatabase");
        }
        else
        {
            LOG("AssetDatabase refreshed successfully");

            // Generar inmediatamente los binarios de Library.
            for (const std::string& assetPath : copiedAssetPaths)
            {
                const AssetInfo* asset =
                    resourceManager->GetAssetDatabase()
                    .FindByPath(assetPath);

                if (asset == nullptr)
                {
                    LOG(
                        "ERROR: Imported asset not found: %s",
                        assetPath.c_str()
                    );

                    continue;
                }

                // ReimportAsset soporta modelos y texturas.
                if (asset->assetType == "model" ||
                    asset->assetType == "texture")
                {
                    if (resourceManager->ReimportAsset(assetPath))
                    {
                        LOG(
                            "Asset imported successfully: %s",
                            assetPath.c_str()
                        );

                        AddConsoleLog(
                            "Asset imported: " +
                            std::filesystem::path(assetPath)
                            .filename().string()
                        );
                    }
                    else
                    {
                        LOG(
                            "ERROR: Could not generate Library binary: %s",
                            assetPath.c_str()
                        );
                    }
                }
                else
                {
                    LOG(
                        "No binary importer available for asset: %s",
                        assetPath.c_str()
                    );
                }
            }
        }
    }
}

    }

    ImGui::End();
}


void Editor::DrawProjectFolderTree(
    const std::string& folderPath,
    std::vector<ProjectFolderTarget>& folderTargets
)
{
    namespace fs = std::filesystem;

    const fs::path assetsRoot =
        fs::path(SUPERENGINE_PROJECT_ROOT) / "Assets";

    const fs::path relativePath =
        fs::path(folderPath).lexically_relative("Assets");

    const fs::path absolutePath =
        assetsRoot / relativePath;

    if (!fs::exists(absolutePath) ||
        !fs::is_directory(absolutePath))
        return;

    const std::string folderName =
        fs::path(folderPath).filename().string();

    const bool selected =
        projectCurrentPath == folderPath;

    ImGuiTreeNodeFlags flags =
        ImGuiTreeNodeFlags_OpenOnArrow |
        ImGuiTreeNodeFlags_SpanAvailWidth;

    if (selected)
        flags |= ImGuiTreeNodeFlags_Selected;

    std::error_code error;
    bool hasSubdirectories = false;

    for (const auto& entry : fs::directory_iterator(absolutePath, error))
    {
        if (error)
            break;

        if (entry.is_directory())
        {
            hasSubdirectories = true;
            break;
        }
    }

    if (!hasSubdirectories)
        flags |= ImGuiTreeNodeFlags_Leaf;

    const bool opened = ImGui::TreeNodeEx(
        folderPath.c_str(),
        flags,
        "%s",
        folderName.c_str()
    );

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();

    folderTargets.push_back({
        folderPath,
        min.x,
        min.y,
        max.x,
        max.y
        });

    if (ImGui::IsItemClicked())
        projectCurrentPath = folderPath;

    if (opened)
    {
        for (const auto& entry : fs::directory_iterator(absolutePath, error))
        {
            if (error)
                break;

            if (!entry.is_directory())
                continue;

            const std::string childPath =
                (fs::path(folderPath) /
                    entry.path().filename()).generic_string();

            DrawProjectFolderTree(childPath, folderTargets);
        }

        ImGui::TreePop();
    }
}



void Editor::DrawConfiguration()
{
    if (!showConfiguration)
        return;

    ImGui::Begin(
        "Configuration",
        &showConfiguration
    );

    auto& engine = Engine::GetInstance();

    Camera& camera = engine.editorCamera;

    // ========================================================
    // PERFORMANCE
    // ========================================================

    if (ImGui::CollapsingHeader(
        "Performance",
        ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGuiIO& io = ImGui::GetIO();

        float fps = io.Framerate;
        float frameTime = fps > 0.0f
            ? 1000.0f / fps
            : 0.0f;

        // Guardar FPS en el historial circular
        fpsHistory[fpsHistoryOffset] = fps;

        fpsHistoryOffset =
            (fpsHistoryOffset + 1) % FPS_HISTORY_SIZE;

        ImGui::Text("FPS: %.1f", fps);
        ImGui::Text("Frame time: %.3f ms", frameTime);

        ImGui::Spacing();

        ImGui::PlotLines(
            "FPS History",
            fpsHistory,
            FPS_HISTORY_SIZE,
            fpsHistoryOffset,
            nullptr,
            0.0f,
            120.0f,
            ImVec2(0, 100)
        );

        ImGui::Spacing();
        ImGui::Separator();
    }

    // ========================================================
    // RENDERER
    // ========================================================

    if (ImGui::CollapsingHeader(
        "Renderer",
        ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (engine.render != nullptr)
        {
            Render& render = *engine.render;

            ImGui::SliderFloat(
                "Normal Length",
                &render.normalLength,
                0.01f,
                5.0f
            );

            ImGui::ColorEdit3(
                "Normal Color",
                glm::value_ptr(render.normalColor)
            );

            ImGui::Checkbox(
                "Debug Draw Octree",
                &render.debugDrawOctree
            );

            // ========================================================
// MAIN CAMERA
// ========================================================

            if (engine.scene != nullptr)
            {
                Scene* scene = engine.scene.get();

                const std::string& mainCameraUID =
                    scene->GetMainCameraUID();

                // Recopilar todas las cámaras de la escena.
                std::vector<GameObject*> cameraObjects;

                std::function<void(GameObject&)> FindCameras;

                FindCameras = [&](GameObject& object)
                    {
                        if (!object.IsActive())
                            return;

                        for (const auto& component : object.GetComponents())
                        {
                            if (!component ||
                                component->GetType() != ComponentType::Camera ||
                                !component->IsActive())
                            {
                                continue;
                            }

                            cameraObjects.push_back(&object);
                            break;
                        }

                        for (const auto& child : object.GetChildren())
                        {
                            if (child)
                                FindCameras(*child);
                        }
                    };

                for (const auto& root : scene->GetRootObjects())
                {
                    if (root)
                        FindCameras(*root);
                }

                // Encontrar el nombre de la cámara seleccionada.
                const char* currentCameraName = "None";

                for (GameObject* object : cameraObjects)
                {
                    if (object->GetUID() == mainCameraUID)
                    {
                        currentCameraName = object->GetName().c_str();
                        break;
                    }
                }

                ImGui::Text("Main Camera");

                if (ImGui::BeginCombo(
                    "##MainCamera",
                    currentCameraName))
                {
                    // Opción None.
                    const bool noneSelected = mainCameraUID.empty();

                    if (ImGui::Selectable("None", noneSelected))
                    {
                        scene->SetMainCameraUID("");
                    }

                    if (noneSelected)
                        ImGui::SetItemDefaultFocus();

                    // Cámaras disponibles.
                    for (GameObject* object : cameraObjects)
                    {
                        const bool selected =
                            object->GetUID() == mainCameraUID;

                        if (ImGui::Selectable(
                            object->GetName().c_str(),
                            selected))
                        {
                            scene->SetMainCameraUID(object->GetUID());
                        }

                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }

                    ImGui::EndCombo();
                }
            }

            ImGui::Separator();

            // SHOW AABBs
            ImGui::Checkbox("Show AABBs", &render.showAABBs);

            // ========================================================
            // OCTREE SETTINGS
            // ========================================================

            if (engine.scene != nullptr)
            {
                Octree& octree = engine.scene->GetOctree();

                ImGui::Spacing();
                ImGui::Separator();

                ImGui::Text("Octree Settings");

                int maxObjects = static_cast<int>(
                    octree.GetMaxObjectsPerNode()
                    );

                int maxDepth = static_cast<int>(
                    octree.GetMaxDepth()
                    );

                bool settingsChanged = false;

                if (ImGui::SliderInt(
                    "Max Objects Per Node",
                    &maxObjects,
                    1,
                    64
                ))
                {
                    settingsChanged = true;
                }

                if (ImGui::SliderInt(
                    "Max Depth",
                    &maxDepth,
                    1,
                    16
                ))
                {
                    settingsChanged = true;
                }

                if (settingsChanged)
                {
                    octree.SetSettings(
                        static_cast<unsigned int>(maxObjects),
                        static_cast<unsigned int>(maxDepth)
                    );
                }

                ImGui::Spacing();

                if (ImGui::Button("Rebuild Octree"))
                {
                    engine.scene->RebuildOctree();
                }

                ImGui::Spacing();
                ImGui::Separator();

                // OCTREE INFORMATION

                ImGui::Text(
                    "Status: %s",
                    octree.IsCreated() ? "Created" : "Not Created"
                );

                ImGui::Text(
                    "Objects: %u",
                    octree.GetObjectCount()
                );
            }
        }

        ImGui::Separator();
    }

    // ========================================================
    // RENDERING SETTINGS
    // ========================================================

    if (ImGui::CollapsingHeader(
        "Rendering Settings",
        ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::Text("OpenGL State");

        ImGui::Separator();

        // FACE CULLING
        static bool faceCulling = true;

        if (ImGui::Checkbox("Face Culling", &faceCulling))
        {
            if (faceCulling)
                glEnable(GL_CULL_FACE);
            else
                glDisable(GL_CULL_FACE);
        }

        // CULL FACE MODE
        static int cullMode = 0;

        const char* cullModes[] =
        {
            "Back",
            "Front",
            "Front and Back"
        };

        if (ImGui::Combo(
            "Cull Face Mode",
            &cullMode,
            cullModes,
            IM_ARRAYSIZE(cullModes)))
        {
            const GLenum modes[] =
            {
                GL_BACK,
                GL_FRONT,
                GL_FRONT_AND_BACK
            };

            glCullFace(modes[cullMode]);
        }

        // FRONT FACE
        static int frontFace = 0;

        const char* frontModes[] =
        {
            "Counter Clockwise",
            "Clockwise"
        };

        if (ImGui::Combo(
            "Front Face",
            &frontFace,
            frontModes,
            IM_ARRAYSIZE(frontModes)))
        {
            glFrontFace(frontFace == 0 ? GL_CCW : GL_CW);
        }

        ImGui::Separator();

        // BLENDING
        static bool blending = false;

        if (ImGui::Checkbox("Blending", &blending))
        {
            if (blending)
            {
                glEnable(GL_BLEND);
                glBlendFunc(
                    GL_SRC_ALPHA,
                    GL_ONE_MINUS_SRC_ALPHA
                );
            }
            else
            {
                glDisable(GL_BLEND);
            }
        }

        // MULTISAMPLING
        static bool multisampling = true;

        if (ImGui::Checkbox("Multisampling", &multisampling))
        {
            if (multisampling)
                glEnable(GL_MULTISAMPLE);
            else
                glDisable(GL_MULTISAMPLE);
        }

        ImGui::Separator();

        // WIREFRAME
        static bool wireframe = false;

        if (ImGui::Checkbox("Wireframe", &wireframe))
        {
            glPolygonMode(
                GL_FRONT_AND_BACK,
                wireframe ? GL_LINE : GL_FILL
            );
        }

        ImGui::Separator();
    }

    // ========================================================
    // CAMERA SETTINGS
    // ========================================================

    if (ImGui::CollapsingHeader("Camera"))
    {
        ImGui::Text("Camera Movement");

        ImGui::SliderFloat(
            "Movement Speed",
            &camera.movementSpeed,
            1.0f,
            30.0f
        );

        ImGui::SliderFloat(
            "Fast Movement Multiplier",
            &camera.fastMovementMultiplier,
            1.0f,
            10.0f
        );

        ImGui::SliderFloat(
            "Mouse Sensitivity",
            &camera.mouseSensitivity,
            0.01f,
            1.0f
        );

        ImGui::Separator();

        ImGui::Text("Camera Projection");

        ImGui::SliderFloat(
            "Field of View",
            &camera.zoom,
            10.0f,
            120.0f
        );

        ImGui::SliderFloat(
            "Near Plane",
            &camera.nearPlane,
            0.01f,
            10.0f
        );

        ImGui::SliderFloat(
            "Far Plane",
            &camera.farPlane,
            10.0f,
            5000.0f
        );
    }

    static bool vsync = true;

    if (ImGui::Checkbox("VSync", &vsync))
    {
        SDL_GL_SetSwapInterval(vsync ? 1 : 0);
    }

    // ========================================================
    // WINDOW
    // ========================================================

    if (ImGui::CollapsingHeader("Window"))
    {
        if (engine.window != nullptr)
        {
            int width = 0;
            int height = 0;

            SDL_GetWindowSize(
                engine.window->GetWindow(),
                &width,
                &height
            );

            ImGui::Text(
                "Resolution: %d x %d",
                width,
                height
            );

            ImGui::Text(
                "Scale: %.2f",
                engine.window->GetScale()
            );

            SDL_WindowFlags flags =
                SDL_GetWindowFlags(
                    engine.window->GetWindow()
                );

            ImGui::Text(
                "Fullscreen: %s",
                (flags & SDL_WINDOW_FULLSCREEN)
                ? "Yes"
                : "No"
            );
        }

        ImGui::Separator();
    }

    // ========================================================
    // HARDWARE / OPENGL
    // ========================================================

    if (ImGui::CollapsingHeader("Hardware"))
    {
        ImGui::Text(
            "Vendor: %s",
            glGetString(GL_VENDOR)
            ? reinterpret_cast<const char*>(
                glGetString(GL_VENDOR))
            : "Unknown"
        );

        ImGui::Text(
            "GPU: %s",
            glGetString(GL_RENDERER)
            ? reinterpret_cast<const char*>(
                glGetString(GL_RENDERER))
            : "Unknown"
        );

        ImGui::Text(
            "OpenGL: %s",
            glGetString(GL_VERSION)
            ? reinterpret_cast<const char*>(
                glGetString(GL_VERSION))
            : "Unknown"
        );

        ImGui::Text(
            "GLSL: %s",
            glGetString(GL_SHADING_LANGUAGE_VERSION)
            ? reinterpret_cast<const char*>(
                glGetString(GL_SHADING_LANGUAGE_VERSION))
            : "Unknown"
        );
    }

    ImGui::End();
}

void Editor::DrawAbout()
{
    if (!showAbout)
        return;

    ImGui::Begin(
        "About",
        &showAbout
    );

    ImGui::Spacing();

    ImGui::SetWindowFontScale(1.5f);

    ImGui::Text("SUPER ENGINE");

    ImGui::SetWindowFontScale(1.0f);

    ImGui::Separator();

    ImGui::Spacing();

    ImGui::Text("Version: 1.0");

    ImGui::Text("Geometry Visualizer");

    ImGui::Spacing();

    ImGui::Separator();

    // ========================================================
    // TEAM
    // ========================================================

    if (ImGui::CollapsingHeader(
        "Development Team",
        ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (ImGui::TextLink("Marc González - GitHub"))
            SDL_OpenURL("https://github.com/MarcGonzalezCarro");

        if (ImGui::TextLink("Irene Calatrava - GitHub"))
            SDL_OpenURL("https://github.com/irentren");

        if (ImGui::TextLink("Lluís Cazorla - GitHub"))
            SDL_OpenURL("https://github.com/LluisCazorla");
    }

    // ========================================================
    // LIBRARIES
    // ========================================================

    if (ImGui::CollapsingHeader(
        "Third Party Libraries",
        ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::BulletText("SDL3");
        ImGui::BulletText("OpenGL");
        ImGui::BulletText("GLM");
        ImGui::BulletText("Assimp");
        ImGui::BulletText("DevIL");
        ImGui::BulletText("Dear ImGui");
    }

    // ========================================================
    // LICENSE
    // ========================================================

    if (ImGui::CollapsingHeader("License"))
    {
        ImGui::TextWrapped(
            "This project is licensed under the MIT License."
        );

        ImGui::Spacing();

        ImGui::TextWrapped(
            "Copyright (c) 2026"
        );

        if (ImGui::Button("View MIT License"))
        {
            SDL_OpenURL(
                "https://opensource.org/license/mit"
            );
        }
    }

    ImGui::Spacing();

    ImGui::Separator();

    ImGui::TextDisabled(
        "Geometry Visualizer - 2026"
    );

    ImGui::End();
}

void Editor::DrawInspector()
{
    ImGui::Begin("Inspector");

    if (selectedObject == nullptr)
    {
        ImGui::TextUnformatted("No GameObject selected");
        ImGui::End();
        return;
    }

    // ========================================================
    // SELECTED GAMEOBJECT HEADER
    // ========================================================

    ImGui::BeginChild(
        "SelectedObjectHeader",
        ImVec2(0.0f, 82.0f),
        ImGuiChildFlags_Borders
    );

    ImGui::TextColored(
        ImVec4(0.30f, 0.62f, 1.0f, 1.0f),
        "GAME OBJECT"
    );

    ImGui::SameLine();

    ImGui::TextDisabled(" / INSPECTOR");

    ImGui::Spacing();

    ImGui::Text(
        "%s",
        selectedObject->GetName().c_str()
    );

    ImGui::SameLine();

    bool objectActive = selectedObject->IsActive();

    if (ImGui::Checkbox("Active", &objectActive))
    {
        selectedObject->SetActive(objectActive);
    }

    bool objectStatic = selectedObject->IsStatic();

    if (ImGui::Checkbox("Static", &objectStatic))
    {
        selectedObject->SetStatic(objectStatic);
    }

    ImGui::TextDisabled(
        "UID: %s",
        selectedObject->GetUID().c_str()
    );

    ImGui::EndChild();

    ImGui::Spacing();

    ImGui::Separator();

    ImGui::TextDisabled("OBJECT ACTIONS");

    if (ImGui::Button("Duplicate"))
    {
        auto& engine = Engine::GetInstance();

        if (engine.scene)
        {
            GameObject* duplicate =
                engine.scene->DuplicateGameObject(selectedObject);

            if (duplicate != nullptr)
            {
                selectedObject = duplicate;
            }
        }
    }

    ImGui::SameLine();

    if (ImGui::Button("Delete"))
    {
        auto& engine = Engine::GetInstance();

        if (engine.scene)
        {
            engine.scene->DeleteGameObject(selectedObject);

            selectedObject = nullptr;
        }

        ImGui::End();
        return;
    }

    ImGui::Separator();

    // ========================================================
    // TRANSFORM
    // ========================================================

    Component* component =
        selectedObject->GetComponent(
            ComponentType::Transform
        );

    if (component != nullptr)
    {
        auto* transform =
            static_cast<Transform*>(component);

        if (ImGui::CollapsingHeader(
            "Transform",
            ImGuiTreeNodeFlags_DefaultOpen))
        {
            glm::vec3 position = transform->GetPosition();
            glm::vec3 rotation = transform->GetRotation();
            glm::vec3 scale = transform->GetScale();

            if (ImGui::DragFloat3(
                "Position",
                &position.x,
                0.1f))
            {
                transform->SetPosition(position);
            }

            if (ImGui::DragFloat3(
                "Rotation",
                &rotation.x,
                0.5f))
            {
                transform->SetRotation(rotation);
            }

            if (ImGui::DragFloat3(
                "Scale",
                &scale.x,
                0.01f))
            {
                transform->SetScale(scale);
            }

            ImGui::Separator();
        }
    }


    // ========================================================
    // ADD COMPONENTS
    // ========================================================

    if (selectedObject->GetComponent(ComponentType::MeshRenderer) == nullptr)
    {
        if (ImGui::Button("Add Mesh Renderer"))
        {
            selectedObject->CreateComponent(ComponentType::MeshRenderer);
        }
    }

    ImGui::SameLine();

    if (ImGui::Button("Add Camera Component"))
    {
        selectedObject->CreateComponent(ComponentType::Camera);
    }

    ImGui::SameLine();

    if (selectedObject->GetComponent(ComponentType::Texture) == nullptr)
    {
        if (ImGui::Button("Add Texture Component"))
        {
            selectedObject->CreateComponent(ComponentType::Texture);
        }
    }

    // ========================================================
    // CAMERA COMPONENTS
    // ========================================================

    Component* cameraToRemove = nullptr;
    int cameraIndex = 0;

    for (const auto& component : selectedObject->GetComponents())
    {
        if (!component ||
            component->GetType() != ComponentType::Camera)
        {
            continue;
        }

        auto* camera = static_cast<CameraComponent*>(component.get());

        ImGui::PushID(cameraIndex++);

        // Botón para eliminar esta cámara.
        if (ImGui::Button("Remove Camera"))
        {
            cameraToRemove = component.get();
        }

        // Desplegable de la cámara.
        if (ImGui::CollapsingHeader("Camera"))
        {
            if (cameraToRemove != component.get())
            {
                float horizontalFOV = camera->GetHorizontalFOV();

                if (ImGui::DragFloat(
                    "Horizontal FOV",
                    &horizontalFOV,
                    0.5f,
                    1.0f,
                    179.0f))
                {
                    camera->SetHorizontalFOV(horizontalFOV);
                }

                float nearPlane = camera->GetNearPlane();

                if (ImGui::DragFloat(
                    "Near Plane",
                    &nearPlane,
                    0.01f,
                    0.001f,
                    camera->GetFarPlane() - 0.001f))
                {
                    camera->SetNearPlane(nearPlane);
                }

                float farPlane = camera->GetFarPlane();

                if (ImGui::DragFloat(
                    "Far Plane",
                    &farPlane,
                    1.0f,
                    camera->GetNearPlane() + 0.001f,
                    100000.0f))
                {
                    camera->SetFarPlane(farPlane);
                }

                bool culling = camera->IsFrustumCullingEnabled();

                if (ImGui::Checkbox("Frustum Culling", &culling))
                {
                    camera->SetFrustumCullingEnabled(culling);
                }

                ImGui::Separator();

                ImGui::TextDisabled("Camera direction: +Z");
            }
        }

        ImGui::PopID();
    }

    // Eliminar después del bucle para no invalidar el iterador.
    if (cameraToRemove != nullptr)
    {
        selectedObject->RemoveComponent(cameraToRemove);
    }
    // ========================================================
    // MESH RENDERER
    // ========================================================

    Component* renderer =
        selectedObject->GetComponent(ComponentType::MeshRenderer);

    if (renderer != nullptr)
    {
        // Botón para eliminar el componente.
        if (ImGui::Button("Remove Mesh Renderer"))
        {
            selectedObject->RemoveComponent(renderer);
            renderer = nullptr;
        }

        // Solo mostramos el desplegable si el componente sigue existiendo.
        if (renderer != nullptr &&
            ImGui::CollapsingHeader(
                "Mesh Renderer",
                ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto* meshRenderer =
                static_cast<MeshRenderer*>(renderer);
            // ========================================
            // MESH SELECTION
            // ========================================

            auto& engine = Engine::GetInstance();

            if (engine.resourceManager != nullptr)
            {
                auto& resourceManager = *engine.resourceManager;
                auto& assetDatabase = resourceManager.GetAssetDatabase();

                // ------------------------------------
                // FUNCIÓN PARA ASIGNAR UN SUBMESH
                // ------------------------------------

                auto AssignSubmesh =
                    [&](const std::string& guid, std::size_t subMeshIndex) -> bool
                    {
                        std::size_t meshIndex = 0;

                        // Cargar el mesh desde Library sin instanciar
                        // ningún GameObject adicional.
                        if (!resourceManager.LoadMeshFromLibrary(
                            guid,
                            subMeshIndex,
                            meshIndex))
                        {
                            LOG("ERROR: Could not load selected submesh");
                            return false;
                        }

                        const Mesh* mesh =
                            resourceManager.GetMesh(guid, subMeshIndex);

                        if (mesh == nullptr)
                            return false;

                        // Calcular los bounds locales.
                        AABB localBounds;
                        localBounds.Clear();

                        if (mesh->vertices != nullptr &&
                            mesh->num_vertices > 0)
                        {
                            for (GLuint i = 0; i < mesh->num_vertices; ++i)
                            {
                                const std::size_t offset =
                                    static_cast<std::size_t>(i) * 5;

                                glm::vec3 position(
                                    mesh->vertices[offset],
                                    mesh->vertices[offset + 1],
                                    mesh->vertices[offset + 2]
                                );

                                localBounds.Encapsulate(position);
                            }
                        }

                        // Actualizar el MeshRenderer existente.
                        meshRenderer->SetModelReference(
                            guid,
                            subMeshIndex
                        );

                        meshRenderer->SetMeshIndex(meshIndex);
                        meshRenderer->SetLocalBounds(localBounds);

                        selectedObject->UpdateWorldAABBRecursive();
                        selectedObject->UpdateAncestorsAABB();

                        LOG(
                            "Mesh assigned: GUID %s | Submesh %zu | Index %zu",
                            guid.c_str(),
                            subMeshIndex,
                            meshIndex
                        );

                        return true;
                    };

                // ------------------------------------
                // MODEL SELECTOR
                // ------------------------------------

                const std::string currentGUID =
                    meshRenderer->GetModelGUID();

                const AssetInfo* currentAsset =
                    assetDatabase.FindByGUID(currentGUID);

                std::string modelPreview = "None";

                if (currentAsset != nullptr)
                {
                    modelPreview =
                        std::filesystem::path(currentAsset->path)
                        .filename().string();
                }

                if (ImGui::BeginCombo(
                    "Model",
                    modelPreview.c_str()))
                {
                    const auto& assets = assetDatabase.GetAssets();

                    for (const AssetInfo& asset : assets)
                    {
                        if (asset.assetType != "model")
                            continue;

                        const std::string assetName =
                            std::filesystem::path(asset.path)
                            .filename().string();

                        const bool isSelected =
                            asset.guid == currentGUID;

                        if (ImGui::Selectable(
                            assetName.c_str(),
                            isSelected))
                        {
                            AssignSubmesh(asset.guid, 0);
                        }

                        if (isSelected)
                            ImGui::SetItemDefaultFocus();
                    }

                    ImGui::EndCombo();
                }

                // ------------------------------------
                // SUBMESH SELECTOR
                // ------------------------------------

                const std::string selectedGUID =
                    meshRenderer->GetModelGUID();

                if (!selectedGUID.empty())
                {
                    // Asegurarnos de que el modelo está cargado.
                    std::size_t firstMeshIndex = 0;

                    resourceManager.LoadMeshFromLibrary(
                        selectedGUID,
                        0,
                        firstMeshIndex
                    );

                    const Mesh* currentMesh =
                        resourceManager.GetMesh(
                            selectedGUID,
                            meshRenderer->GetSubMeshIndex()
                        );

                    std::string submeshPreview = "None";

                    if (currentMesh != nullptr)
                        submeshPreview = currentMesh->name;

                    if (ImGui::BeginCombo(
                        "Submesh",
                        submeshPreview.c_str()))
                    {
                        for (std::size_t i = 0; ; ++i)
                        {
                            const Mesh* mesh =
                                resourceManager.GetMesh(selectedGUID, i);

                            if (mesh == nullptr)
                                break;

                            const bool isSelected =
                                i == meshRenderer->GetSubMeshIndex();

                            std::string submeshName = mesh->name;

                            if (submeshName.empty())
                                submeshName = "Submesh " + std::to_string(i);

                            if (ImGui::Selectable(
                                submeshName.c_str(),
                                isSelected))
                            {
                                AssignSubmesh(selectedGUID, i);
                            }

                            if (isSelected)
                                ImGui::SetItemDefaultFocus();
                        }

                        ImGui::EndCombo();
                    }
                }

                // ------------------------------------
                // MODEL DRAG & DROP
                // ------------------------------------

                ImGui::Button(
                    "Drop a model here",
                    ImVec2(-1.0f, 45.0f)
                );

                if (ImGui::BeginDragDropTarget())
                {
                    const ImGuiPayload* payload =
                        ImGui::AcceptDragDropPayload("ASSET_MODEL_GUID");

                    if (payload != nullptr &&
                        payload->IsDelivery() &&
                        payload->Data != nullptr &&
                        engine.resourceManager != nullptr)
                    {
                        const char* droppedGUID =
                            static_cast<const char*>(payload->Data);

                        const AssetInfo* droppedAsset =
                            assetDatabase.FindByGUID(droppedGUID);

                        if (droppedAsset != nullptr &&
                            droppedAsset->assetType == "model")
                        {
                            AssignSubmesh(droppedAsset->guid, 0);
                        }
                    }

                    ImGui::EndDragDropTarget();
                }
            }

            ImGui::Separator();

            ImGui::Text(
                "Mesh index: %zu",
                meshRenderer->GetMeshIndex()
            );

            ImGui::Text(
                "Has mesh: %s",
                meshRenderer->HasMesh() ? "Yes" : "No"
            );
        }
    }
      
    // ========================================================
// TEXTURE COMPONENT
// ========================================================

    Component* textureBase =
        selectedObject->GetComponent(ComponentType::Texture);

    if (textureBase != nullptr)
    {
        auto* textureComponent =
            static_cast<TextureComponent*>(textureBase);

        if (ImGui::Button("Remove Texture Component"))
        {
            selectedObject->RemoveComponent(textureBase);
            textureBase = nullptr;
        }

        if (textureBase != nullptr &&
            ImGui::CollapsingHeader(
                "Texture",
                ImGuiTreeNodeFlags_DefaultOpen))
        {
            auto& engine = Engine::GetInstance();

            // ========================================
            // TEXTURE DRAG & DROP
            // ========================================

            ImGui::Text("Custom Texture");

            ImGui::Button(
                "Drop a texture here",
                ImVec2(-1.0f, 45.0f)
            );

            if (ImGui::BeginDragDropTarget())
            {
                const ImGuiPayload* payload =
                    ImGui::AcceptDragDropPayload("ASSET_TEXTURE_GUID");

                if (payload != nullptr &&
                    payload->IsDelivery() &&
                    payload->Data != nullptr &&
                    engine.resourceManager != nullptr)
                {
                    const char* droppedGUID =
                        static_cast<const char*>(payload->Data);

                    const AssetInfo* droppedAsset =
                        engine.resourceManager
                        ->GetAssetDatabase()
                        .FindByGUID(droppedGUID);

                    if (droppedAsset != nullptr &&
                        droppedAsset->assetType == "texture")
                    {
                        textureComponent->SetTextureGUID(
                            droppedAsset->guid
                        );

                        LOG(
                            "Texture assigned to TextureComponent: %s",
                            droppedAsset->guid.c_str()
                        );
                    }
                }

                ImGui::EndDragDropTarget();
            }

            // ========================================
            // TEXTURE INFORMATION
            // ========================================

            GLuint textureID = 0;
            int width = 0;
            int height = 0;

            std::string path;
            const char* source = "None";

            const std::string& guid =
                textureComponent->GetTextureGUID();

            // ========================================
            // CUSTOM TEXTURE
            // ========================================

            if (!guid.empty())
            {
                path = "GUID: " + guid;

                if (engine.render != nullptr)
                {
                    textureID =
                        engine.render->GetOrLoadOverrideTexture(guid);

                    engine.render->GetOverrideTextureInfo(
                        guid,
                        width,
                        height
                    );
                }

                source = "Custom texture";

                if (ImGui::Button("Remove Custom Texture"))
                {
                    textureComponent->ClearTexture();

                    textureID = 0;
                    width = 0;
                    height = 0;
                    path.clear();
                    source = "None";
                }
            }

            // ========================================
            // IMPORTED MESH TEXTURE (FALLBACK)
            // ========================================

            Component* rendererBase =
                selectedObject->GetComponent(
                    ComponentType::MeshRenderer
                );

            MeshRenderer* meshRenderer = nullptr;

            if (rendererBase != nullptr)
            {
                meshRenderer =
                    static_cast<MeshRenderer*>(rendererBase);
            }

            if (guid.empty() &&
                meshRenderer != nullptr &&
                meshRenderer->HasMesh())
            {
                const std::size_t index =
                    meshRenderer->GetMeshIndex();

                if (engine.resourceManager != nullptr)
                {
                    const auto& meshes =
                        engine.resourceManager->GetMeshes();

                    if (index < meshes.size())
                    {
                        path = meshes[index].diffuseTexture;
                    }
                }

                if (engine.render != nullptr &&
                    index < engine.render->modelMeshes.size())
                {
                    const auto& gpuMesh =
                        engine.render->modelMeshes[index];

                    textureID = gpuMesh.textureID;
                    width = gpuMesh.textureWidth;
                    height = gpuMesh.textureHeight;
                }

                source = path.empty()
                    ? "No imported texture"
                    : "Imported mesh";
            }

            // ========================================
            // CHECKERBOARD
            // ========================================

            if (meshRenderer != nullptr)
            {
                bool checkerboard =
                    meshRenderer->GetUseCheckerboard();

                if (ImGui::Checkbox(
                    "Use Checkerboard",
                    &checkerboard))
                {
                    meshRenderer->SetUseCheckerboard(checkerboard);
                }

                if (checkerboard && engine.render != nullptr)
                {
                    textureID =
                        engine.render->GetCheckerboardTexture();

                    path = "Generated Checkerboard";
                    width = 64;
                    height = 64;
                    source = "Checkerboard";
                }
            }

            // ========================================
            // INFORMATION
            // ========================================

            ImGui::Separator();

            ImGui::Text("Source: %s", source);

            ImGui::TextWrapped(
                "Path: %s",
                path.empty() ? "None" : path.c_str()
            );

            ImGui::Text(
                "Size: %d x %d",
                width,
                height
            );

            // ========================================
            // PREVIEW
            // ========================================

            ImGui::Separator();

            if (textureID != 0)
            {
                ImGui::Text("Preview:");

                ImGui::Image(
                    (ImTextureID)(intptr_t)textureID,
                    ImVec2(200.0f, 200.0f),
                    ImVec2(0.0f, 1.0f),
                    ImVec2(1.0f, 0.0f)
                );
            }
            else
            {
                ImGui::TextUnformatted(
                    "No texture available"
                );
            }
        }
    }

    ImGui::End();
}

void Editor::DrawConsole()
{
    ImGui::Begin("Console");

    ImGui::TextDisabled("OUTPUT LOG");
    ImGui::SameLine();

    const auto& messages = Logger::GetMessages();

    ImGui::TextDisabled(
        "| %zu messages",
        messages.size()
    );

    ImGui::SameLine();

    ImGui::SetCursorPosX(
        ImGui::GetWindowWidth() - 75.0f
    );

    if (ImGui::Button("CLEAR"))
    {
        Logger::Clear();
    }

    ImGui::Separator();

    ImGui::BeginChild(
        "ConsoleMessages",
        ImVec2(0, 0),
        ImGuiChildFlags_None,
        ImGuiWindowFlags_HorizontalScrollbar
    );

    for (const std::string& message : messages)
    {
        ImVec4 messageColor(0.78f, 0.82f, 0.89f, 1.0f);

        if (message.find("ERROR") != std::string::npos)
        {
            messageColor = ImVec4(
                1.0f, 0.32f, 0.35f, 1.0f
            );
        }
        else if (
            message.find("WARNING") != std::string::npos ||
            message.find("WARN") != std::string::npos)
        {
            messageColor = ImVec4(
                1.0f, 0.72f, 0.28f, 1.0f
            );
        }
        else if (
            message.find("SUCCESS") != std::string::npos)
        {
            messageColor = ImVec4(
                0.30f, 0.82f, 0.58f, 1.0f
            );
        }

        ImGui::PushStyleColor(
            ImGuiCol_Text,
            messageColor
        );

        ImGui::TextUnformatted(message.c_str());

        ImGui::PopStyleColor();
    }

    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
    {
        ImGui::SetScrollHereY(1.0f);
    }

    ImGui::EndChild();

    ImGui::End();
}

void Editor::AddConsoleLog(const std::string& message)
{
    consoleLogs.push_back(message);
}

GameObject* Editor::GetSelectedObject() const
{
    return selectedObject;
}


void Editor::CreatePrimitive(const std::string& primitiveName)
{
    auto& engine = Engine::GetInstance();

    if (!engine.scene || !engine.render || !engine.resourceManager)
    {
        LOG("ERROR: Cannot create primitive. Engine modules unavailable.");
        return;
    }

    // --------------------------------------------------------
    // GENERAR MESH
    // --------------------------------------------------------

    Mesh mesh;

    if (primitiveName == "Cube")
        mesh = CreateCubeMesh();
    else if (primitiveName == "Sphere")
        mesh = CreateSphereMesh();
    else if (primitiveName == "Plane")
        mesh = CreatePlaneMesh();
    else if (primitiveName == "Cylinder")
        mesh = CreateCylinderMesh();
    else
    {
        LOG("ERROR: Unknown primitive: %s", primitiveName.c_str());
        return;
    }

    // --------------------------------------------------------
    // REGISTRAR MESH EN RESOURCE MANAGER
    // --------------------------------------------------------

    std::string meshGUID;
    std::size_t meshIndex = 0;

    if (!engine.resourceManager->RegisterPrimitive(
        std::move(mesh),
        primitiveName,
        meshGUID,
        meshIndex))
    {
        LOG("ERROR: Could not register primitive: %s",
            primitiveName.c_str());

        return;
    }

    // --------------------------------------------------------
    // CREAR GAMEOBJECT
    // --------------------------------------------------------

    GameObject& object =
        engine.scene->CreateGameObject(primitiveName);

    // Asegurar que el GameObject tiene Transform.
    if (object.GetComponent(ComponentType::Transform) == nullptr)
    {
        object.CreateComponent(ComponentType::Transform);
    }

    Component& component =
        object.CreateComponent(ComponentType::MeshRenderer);

    auto* meshRenderer =
        static_cast<MeshRenderer*>(&component);

    meshRenderer->SetModelReference(meshGUID, 0);
    meshRenderer->SetMeshIndex(meshIndex);

    // --------------------------------------------------------
    // CALCULAR AABB LOCAL DEL MESH
    // --------------------------------------------------------

    const auto& meshes = engine.resourceManager->GetMeshes();

    if (meshIndex < meshes.size())
    {
        const Mesh& storedMesh = meshes[meshIndex];

        AABB localBounds;
        localBounds.Clear();

        if (storedMesh.vertices != nullptr &&
            storedMesh.num_vertices > 0)
        {
            for (GLuint vertex = 0;
                vertex < storedMesh.num_vertices;
                ++vertex)
            {
                const std::size_t offset =
                    static_cast<std::size_t>(vertex) * 5;

                const glm::vec3 position(
                    storedMesh.vertices[offset],
                    storedMesh.vertices[offset + 1],
                    storedMesh.vertices[offset + 2]
                );

                localBounds.Encapsulate(position);
            }
        }

        meshRenderer->SetLocalBounds(localBounds);

        LOG(
            "Primitive AABB: %s | Valid: %s",
            primitiveName.c_str(),
            localBounds.valid ? "YES" : "NO"
        );

        object.UpdateWorldAABB();

        const AABB& worldBounds = object.GetWorldAABB();

        LOG(
            "PRIMITIVE WORLD AABB: %s | Valid: %s",
            primitiveName.c_str(),
            worldBounds.valid ? "YES" : "NO"
        );

    }
    else
    {
        LOG("ERROR: Invalid mesh index for primitive: %s",
            primitiveName.c_str());
    }

    // --------------------------------------------------------
    // SELECCIONAR OBJETO
    // --------------------------------------------------------

    selectedObject = &object;

    LOG(
        "Primitive created: %s | GUID: %s | Mesh index: %zu",
        primitiveName.c_str(),
        meshGUID.c_str(),
        meshIndex
    );

    AddConsoleLog("Created primitive: " + primitiveName);
}

void Editor::QueueExternalFileDrop(
    const std::string& path,
    float x,
    float y
)
{
    if (path.empty())
        return;

    pendingExternalDrops.push_back({ path, x, y });
}

void Camera::ProcessMouseMovement(
    float xoffset,
    float yoffset,
    bool constrainPitch)
{
    xoffset *= mouseSensitivity;
    yoffset *= mouseSensitivity;

    yaw += xoffset;
    pitch += yoffset;

    if (constrainPitch)
    {
        pitch = glm::clamp(pitch, -89.0f, 89.0f);
    }

    UpdateCameraVectors();
}

void Camera::ProcessMouseScroll(float yoffset)
{
    if (orbitEnabled)
    {
        orbitDistance -= yoffset *
            glm::max(orbitDistance * 0.1f, 0.5f);

        orbitDistance = glm::clamp(
            orbitDistance,
            0.5f,
            500.0f
        );

        UpdateOrbitPosition();
    }
    else
    {
        position += front * yoffset * movementSpeed * 0.2f;
    }
}

void Camera::ProcessMousePan(
    float xoffset,
    float yoffset,
    float dt)
{
    const float speed = movementSpeed * dt;

    position -= right * xoffset * speed;
    position += up * yoffset * speed;
}

void Camera::UpdateCameraVectors()
{
    glm::vec3 newFront;

    newFront.x = cos(glm::radians(yaw)) *
        cos(glm::radians(pitch));

    newFront.y = sin(glm::radians(pitch));

    newFront.z = sin(glm::radians(yaw)) *
        cos(glm::radians(pitch));

    front = glm::normalize(newFront);
    right = glm::normalize(glm::cross(front, worldUp));
    up = glm::normalize(glm::cross(right, front));
}

void Camera::ProcessMouseOrbit(
    float xoffset,
    float yoffset
)
{
    if (!orbitEnabled)
        return;

    xoffset *= mouseSensitivity;
    yoffset *= mouseSensitivity;

    yaw += xoffset;
    pitch += yoffset;

    pitch = glm::clamp(pitch, -89.0f, 89.0f);

    UpdateCameraVectors();

    UpdateOrbitPosition();
}

void Camera::UpdateOrbitPosition()
{
    position = orbitTarget - front * orbitDistance;
}

void Camera::Focus(
    const glm::vec3& target,
    float distance
)
{
    orbitTarget = target;
    orbitDistance = glm::max(distance, 0.5f);

    orbitEnabled = true;

    UpdateOrbitPosition();

    LOG(
        "Camera focused on: (%.2f, %.2f, %.2f)",
        target.x,
        target.y,
        target.z
    );
}

void Camera::ClearOrbitTarget()
{
    orbitEnabled = false;
}

bool Editor::CleanUp()
{
    LOG("Editor::CleanUp");

    if (imguiInitialized)
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();

        imguiInitialized = false;
    }

    return true;
}

void Editor::DrawTimeWindow()
{
    if (!showTime)
        return;

    ImGui::Begin("Time", &showTime);

    auto& time = Engine::GetInstance().timeManager;

    // Estado de la simulación.
    ImGui::TextDisabled("SIMULATION STATUS");

    if (!time.IsPlaying())
    {
        ImGui::TextColored(
            ImVec4(0.55f, 0.65f, 0.78f, 1.0f),
            "● EDIT MODE"
        );
    }
    else if (time.IsPaused())
    {
        ImGui::TextColored(
            ImVec4(1.0f, 0.72f, 0.28f, 1.0f),
            "● PAUSED"
        );
    }
    else
    {
        ImGui::TextColored(
            ImVec4(0.30f, 0.85f, 0.58f, 1.0f),
            "● RUNNING"
        );
    }

    ImGui::Separator();

    // Game Clock.
    ImGui::Text("Game Clock");

    ImGui::Text(
        "Frame Count: %llu",
        static_cast<unsigned long long>(
            time.GetFrameCount()
            )
    );

    ImGui::Text(
        "Time: %.3f s",
        time.GetTime()
    );

    ImGui::Text(
        "Delta Time: %.4f s",
        time.GetDeltaTime()
    );

    ImGui::Spacing();

    float timeScale = time.GetTimeScale();

    if (ImGui::SliderFloat(
        "Time Scale",
        &timeScale,
        0.0f,
        4.0f,
        "%.2fx"))
    {
        time.SetTimeScale(timeScale);
    }

    ImGui::Separator();

    // Real Time Clock.
    ImGui::Text("Real Time Clock");

    ImGui::Text(
        "Real Time Since Startup: %.3f s",
        time.GetRealTimeSinceStartup()
    );

    ImGui::Text(
        "Real Time Delta Time: %.4f s",
        time.GetRealDeltaTime()
    );

    ImGui::End();
}

void Editor::DrawResourceManager()
{
    auto& engine = Engine::GetInstance();

    if (!engine.resourceManager || !engine.scene)
        return;

    if (!ImGui::Begin("Resource Manager", &showResourceManager))
    {
        ImGui::End();
        return;
    }

    const auto& references =
        engine.resourceManager->GetResourceReferences();

    ImGui::Text(
        "Resources in use: %zu",
        references.size()
    );

    ImGui::Separator();

    if (references.empty())
    {
        ImGui::TextDisabled("No resources are currently referenced.");
    }

    for (const auto& pair : references)
    {
        const ResourceReference& resource = pair.second;

        ImGui::PushID(resource.guid.c_str());

        std::string label =
            resource.resourceName +
            " (" + resource.resourceType + ")";

        if (ImGui::TreeNode(
            label.c_str(),
            "%s - %zu users",
            label.c_str(),
            resource.users.size()))
        {
            ImGui::TextWrapped(
                "GUID: %s",
                resource.guid.c_str()
            );

            ImGui::Separator();
            ImGui::Text("Used by:");

            for (const std::string& uid : resource.users)
            {
                GameObject* object =
                    engine.scene->FindGameObjectByUID(uid);

                if (object)
                {
                    ImGui::BulletText(
                        "%s",
                        object->GetName().c_str()
                    );
                }
                else
                {
                    ImGui::BulletText(
                        "Unknown GameObject (%s)",
                        uid.c_str()
                    );
                }
            }

            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    ImGui::End();
}