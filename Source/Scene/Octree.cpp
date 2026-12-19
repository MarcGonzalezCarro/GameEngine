
#include "Scene/Octree.h"

#include "Scene/GameObject.h"

#include <algorithm>
#include <cmath>
#include <limits>

// ============================================================
// NODE
// ============================================================

bool Octree::Node::IsLeaf() const
{
    for (const auto& child : children)
    {
        if (child != nullptr)
            return false;
    }

    return true;
}

// ============================================================
// CREATE
// ============================================================

bool Octree::Create(
    const AABB& limits,
    unsigned int maxObjects,
    unsigned int depthLimit
)
{
    Clear();

    if (!limits.valid || maxObjects == 0 || depthLimit == 0)
        return false;

    root = std::make_unique<Node>();

    root->bounds = limits;
    root->depth = 0;

    maxObjectsPerNode = maxObjects;
    maxDepth = depthLimit;

    return true;
}

// ============================================================
// CLEAR
// ============================================================

void Octree::Clear()
{
    root.reset();
    objectCount = 0;
}

// ============================================================
// INSERT
// ============================================================

bool Octree::Insert(GameObject* object)
{
    if (!root || object == nullptr)
        return false;

    const AABB& objectBounds = object->GetOwnWorldAABB();

    if (!objectBounds.valid)
        return false;

    // No insertamos objetos que estén fuera de los límites.
    if (!Contains(root->bounds, objectBounds))
        return false;

    if (!Insert(*root, object))
        return false;

    ++objectCount;

    return true;
}

bool Octree::Insert(Node& node, GameObject* object)
{
    const AABB& objectBounds = object->GetOwnWorldAABB();

    // Si ya hay subdivisiones, intentar encontrar
    // un único hijo que contenga completamente el objeto.
    if (!node.IsLeaf())
    {
        const int childIndex =
            GetContainingChild(node, objectBounds);

        if (childIndex >= 0)
        {
            return Insert(*node.children[childIndex], object);
        }

        // Si ocupa varios sectores, permanece en este nodo.
        node.objects.push_back(object);
        return true;
    }

    node.objects.push_back(object);

    // Comprobar si necesitamos subdividir.
    if (node.objects.size() > maxObjectsPerNode &&
        node.depth < maxDepth)
    {
        Subdivide(node);
    }

    return true;
}

// ============================================================
// SUBDIVIDE
// ============================================================

void Octree::Subdivide(Node& node)
{
    if (!node.IsLeaf() || node.depth >= maxDepth)
        return;

    const glm::vec3 center = node.bounds.GetCenter();

    const glm::vec3 min = node.bounds.min;
    const glm::vec3 max = node.bounds.max;

    // Evitar subdivisiones degeneradas.
    const glm::vec3 size = max - min;

    if (size.x <= 0.0001f ||
        size.y <= 0.0001f ||
        size.z <= 0.0001f)
    {
        return;
    }

    // Crear los ocho octantes.
    for (int i = 0; i < 8; ++i)
    {
        auto child = std::make_unique<Node>();

        child->depth = node.depth + 1;

        child->bounds.valid = true;

        child->bounds.min = glm::vec3(
            (i & 1) ? center.x : min.x,
            (i & 2) ? center.y : min.y,
            (i & 4) ? center.z : min.z
        );

        child->bounds.max = glm::vec3(
            (i & 1) ? max.x : center.x,
            (i & 2) ? max.y : center.y,
            (i & 4) ? max.z : center.z
        );

        node.children[i] = std::move(child);
    }

    RedistributeObjects(node);
}

// ============================================================
// REDISTRIBUTE OBJECTS
// ============================================================

void Octree::RedistributeObjects(Node& node)
{
    std::vector<GameObject*> remainingObjects;

    for (GameObject* object : node.objects)
    {
        if (object == nullptr)
            continue;

        const int childIndex =
            GetContainingChild(
                node,
                object->GetOwnWorldAABB()
            );

        if (childIndex >= 0)
        {
            Insert(*node.children[childIndex], object);
        }
        else
        {
            remainingObjects.push_back(object);
        }
    }

    node.objects = std::move(remainingObjects);
}

// ============================================================
// REMOVE
// ============================================================

bool Octree::Remove(GameObject* object)
{
    if (!root || object == nullptr)
        return false;

    if (!Remove(*root, object))
        return false;

    --objectCount;

    return true;
}

bool Octree::Remove(Node& node, GameObject* object)
{
    auto it = std::find(
        node.objects.begin(),
        node.objects.end(),
        object
    );

    if (it != node.objects.end())
    {
        node.objects.erase(it);
        return true;
    }

    for (auto& child : node.children)
    {
        if (child && Remove(*child, object))
            return true;
    }

    return false;
}

// ============================================================
// QUERY AABB
// ============================================================

void Octree::Query(
    const AABB& area,
    std::vector<GameObject*>& results
) const
{
    if (!root || !area.valid)
        return;

    Query(*root, area, results);
}

void Octree::Query(
    const Node& node,
    const AABB& area,
    std::vector<GameObject*>& results
) const
{
    // Si la zona de consulta no toca este nodo,
    // descartamos todo su contenido.
    if (!Intersects(node.bounds, area))
        return;

    // Comprobar los objetos almacenados en este nodo.
    for (GameObject* object : node.objects)
    {
        if (object == nullptr)
            continue;

        if (Intersects(object->GetOwnWorldAABB(), area))
            results.push_back(object);
    }

    // Consultar los hijos.
    for (const auto& child : node.children)
    {
        if (child)
            Query(*child, area, results);
    }
}

// ============================================================
// QUERY RAY
// ============================================================

void Octree::QueryRay(
    const glm::vec3& origin,
    const glm::vec3& direction,
    std::vector<GameObject*>& results
) const
{
    if (!root)
        return;

    QueryRay(*root, origin, direction, results);
}

void Octree::QueryRay(
    const Node& node,
    const glm::vec3& origin,
    const glm::vec3& direction,
    std::vector<GameObject*>& results
) const
{
    // El rayo no atraviesa este nodo.
    if (!IntersectsRay(node.bounds, origin, direction))
        return;

    // Comprobar los objetos almacenados en este nodo.
    for (GameObject* object : node.objects)
    {
        if (object == nullptr)
            continue;

        if (IntersectsRay(
            object->GetOwnWorldAABB(),
            origin,
            direction
        ))
        {
            results.push_back(object);
        }
    }

    // Continuar únicamente por los hijos atravesados.
    for (const auto& child : node.children)
    {
        if (child)
        {
            QueryRay(
                *child,
                origin,
                direction,
                results
            );
        }
    }
}

// ============================================================
// CONTAINS
// ============================================================

bool Octree::Contains(
    const AABB& container,
    const AABB& contained
)
{
    if (!container.valid || !contained.valid)
        return false;

    return
        contained.min.x >= container.min.x &&
        contained.min.y >= container.min.y &&
        contained.min.z >= container.min.z &&
        contained.max.x <= container.max.x &&
        contained.max.y <= container.max.y &&
        contained.max.z <= container.max.z;
}

// ============================================================
// INTERSECTS AABB
// ============================================================

bool Octree::Intersects(
    const AABB& a,
    const AABB& b
)
{
    if (!a.valid || !b.valid)
        return false;

    return
        a.min.x <= b.max.x && a.max.x >= b.min.x &&
        a.min.y <= b.max.y && a.max.y >= b.min.y &&
        a.min.z <= b.max.z && a.max.z >= b.min.z;
}

// ============================================================
// INTERSECTS RAY
// ============================================================

bool Octree::IntersectsRay(
    const AABB& bounds,
    const glm::vec3& origin,
    const glm::vec3& direction
)
{
    if (!bounds.valid)
        return false;

    float tMin = 0.0f;
    float tMax = std::numeric_limits<float>::max();

    for (int axis = 0; axis < 3; ++axis)
    {
        const float rayOrigin = origin[axis];
        const float rayDirection = direction[axis];

        const float boxMin = bounds.min[axis];
        const float boxMax = bounds.max[axis];

        if (std::abs(rayDirection) < 0.000001f)
        {
            if (rayOrigin < boxMin || rayOrigin > boxMax)
                return false;

            continue;
        }

        const float inverseDirection = 1.0f / rayDirection;

        float t1 = (boxMin - rayOrigin) * inverseDirection;
        float t2 = (boxMax - rayOrigin) * inverseDirection;

        if (t1 > t2)
            std::swap(t1, t2);

        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);

        if (tMin > tMax)
            return false;
    }

    return tMax >= 0.0f;
}

// ============================================================
// GET CONTAINING CHILD
// ============================================================

int Octree::GetContainingChild(
    const Node& node,
    const AABB& objectBounds
)
{
    for (int i = 0; i < 8; ++i)
    {
        if (node.children[i] &&
            Contains(node.children[i]->bounds, objectBounds))
        {
            return i;
        }
    }

    return -1;
}

// ============================================================
// DEBUG BOUNDS
// ============================================================

void Octree::GetDebugBounds(std::vector<AABB>& bounds) const
{
    bounds.clear();

    if (root)
        CollectDebugBounds(*root, bounds);
}

void Octree::CollectDebugBounds(
    const Node& node,
    std::vector<AABB>& bounds
) const
{
    bounds.push_back(node.bounds);

    for (const auto& child : node.children)
    {
        if (child)
            CollectDebugBounds(*child, bounds);
    }
}

// ============================================================
// GET BOUNDS
// ============================================================

const AABB& Octree::GetBounds() const
{
    static const AABB invalidBounds;
    return root ? root->bounds : invalidBounds;
}

// ============================================================
// GET OBJECT COUNT
// ============================================================

unsigned int Octree::GetObjectCount() const
{
    return objectCount;
}

// ============================================================
// IS CREATED
// ============================================================

bool Octree::IsCreated() const
{
    return root != nullptr;
}

// ============================================================
// SETTINGS
// ============================================================

void Octree::SetSettings(
    unsigned int maxObjects,
    unsigned int depth
)
{
    maxObjectsPerNode = (std::max)(1u, maxObjects);
    maxDepth = (std::max)(1u, depth);
}

unsigned int Octree::GetMaxObjectsPerNode() const
{
    return maxObjectsPerNode;
}

unsigned int Octree::GetMaxDepth() const
{
    return maxDepth;
}

void Octree::Query(
    const std::function<bool(const AABB&)>& intersectsBounds,
    std::vector<GameObject*>& results
) const
{
    if (!root || !intersectsBounds)
        return;

    Query(*root, intersectsBounds, results);
}

void Octree::Query(
    const Node& node,
    const std::function<bool(const AABB&)>& intersectsBounds,
    std::vector<GameObject*>& results
) const
{
    // Si el nodo no intersecta ningún frustum,
    // descartamos todo su contenido.
    if (!intersectsBounds(node.bounds))
        return;

    // Comprobar los objetos almacenados en este nodo.
    for (GameObject* object : node.objects)
    {
        if (object == nullptr)
            continue;

        const AABB& bounds = object->GetOwnWorldAABB();

        if (bounds.valid && intersectsBounds(bounds))
            results.push_back(object);
    }

    // Comprobar los nodos hijos.
    for (const auto& child : node.children)
    {
        if (child)
            Query(*child, intersectsBounds, results);
    }
}