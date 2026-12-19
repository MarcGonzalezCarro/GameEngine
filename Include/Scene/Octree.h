
#pragma once

#include "Scene/AABB.h"

#include <array>
#include <memory>
#include <vector>

class GameObject;

class Octree
{
public:
    Octree() = default;
    ~Octree() = default;

    // Crear / destruir el árbol.
    bool Create(
        const AABB& limits,
        unsigned int maxObjects = 8,
        unsigned int maxDepth = 8
    );

    void Clear();

    // Gestión de objetos.
    bool Insert(GameObject* object);
    bool Remove(GameObject* object);

    // Consultas espaciales.
    void Query(
        const AABB& area,
        std::vector<GameObject*>& results
    ) const;

    void QueryRay(
        const glm::vec3& origin,
        const glm::vec3& direction,
        std::vector<GameObject*>& results
    ) const;

    // Información y depuración.
    const AABB& GetBounds() const;
    void GetDebugBounds(std::vector<AABB>& bounds) const;

    unsigned int GetObjectCount() const;
    bool IsCreated() const;

    // Configuración
    void SetSettings(
        unsigned int maxObjects,
        unsigned int depth
    );

    unsigned int GetMaxObjectsPerNode() const;
    unsigned int GetMaxDepth() const;

    void Query(
        const std::function<bool(const AABB&)>& intersectsBounds,
        std::vector<GameObject*>& results
    ) const;


private:
    struct Node
    {
        AABB bounds;

        std::vector<GameObject*> objects;

        std::array<std::unique_ptr<Node>, 8> children;

        unsigned int depth = 0;

        bool IsLeaf() const;
    };

    void Query(
        const Node& node,
        const std::function<bool(const AABB&)>& intersectsBounds,
        std::vector<GameObject*>& results
    ) const;

    std::unique_ptr<Node> root;

    unsigned int maxObjectsPerNode = 8;
    unsigned int maxDepth = 8;
    unsigned int objectCount = 0;

    // Construcción del árbol.
    void Subdivide(Node& node);
    void RedistributeObjects(Node& node);

    // Inserción recursiva.
    bool Insert(Node& node, GameObject* object);

    // Eliminación recursiva.
    bool Remove(Node& node, GameObject* object);

    // Consultas recursivas.
    void Query(
        const Node& node,
        const AABB& area,
        std::vector<GameObject*>& results
    ) const;

    void QueryRay(
        const Node& node,
        const glm::vec3& origin,
        const glm::vec3& direction,
        std::vector<GameObject*>& results
    ) const;

    void CollectDebugBounds(
        const Node& node,
        std::vector<AABB>& bounds
    ) const;

    // Operaciones geométricas.
    static bool Contains(
        const AABB& container,
        const AABB& contained
    );

    static bool Intersects(
        const AABB& a,
        const AABB& b
    );

    static bool IntersectsRay(
        const AABB& bounds,
        const glm::vec3& origin,
        const glm::vec3& direction
    );

    // Determina si un objeto cabe completamente en un hijo.
    static int GetContainingChild(
        const Node& node,
        const AABB& objectBounds
    );

};
