
#pragma once

#include <string>
#include <vector>
#include <memory>

#include "Scene/Component.h"
#include "Scene/AABB.h"

class Transform;
class MeshRenderer;

// ============================================================
// GAME OBJECT
// ============================================================

class GameObject
{
public:

    // Constructor / Destructor
    explicit GameObject(
        const std::string& name,
        GameObject* parent = nullptr
    );

    ~GameObject() = default;

    // Actualización
    void Update(float dt = 0.0f);
    void UpdateHierarchy(float dt, bool parentActive);

    // Creación
    Component& CreateComponent(ComponentType type);

    GameObject& CreateChild(const std::string& name);

    // Información
    const std::string& GetName() const;
    GameObject* GetParent() const;

    const std::vector<std::unique_ptr<GameObject>>&
        GetChildren() const;

    const std::vector<std::unique_ptr<Component>>&
        GetComponents() const;

    // Búsqueda de componentes
    Component* GetComponent(ComponentType type);

    // Gestión de componentes
    bool RemoveComponent(Component* component);

    // Gestión de objetos
    bool RemoveChild(GameObject* child);
    
    GameObject* Duplicate(GameObject* newParent = nullptr);

    void CopyComponentsTo(GameObject& target);
    void SetName(const std::string& newName);
    // Gestión de jerarquía
    std::unique_ptr<GameObject> DetachChild(GameObject* child);

    bool AddChild(std::unique_ptr<GameObject> child);

    bool IsDescendantOf(GameObject* object) const;

    // Activación
    void SetActive(bool active);
    bool IsActive() const;

    // Estado estático
    void SetStatic(bool value);
    bool IsStatic() const;

    const std::string& GetUID() const;
    bool SetUID(const std::string& newUID);

    const AABB& GetOwnWorldAABB() const;
    const AABB& GetWorldAABB() const;
    void UpdateWorldAABB();
    void UpdateWorldAABBRecursive();
    void UpdateAncestorsAABB();

private:

    friend class Scene;

    std::string name;

    bool active = true;
    bool isStatic = false;

    GameObject* parent = nullptr;

    std::vector<std::unique_ptr<Component>> components;

    std::vector<std::unique_ptr<GameObject>> children;

    static std::string GenerateUID();
    static bool IsValidUID(const std::string& uid);

    nlohmann::json Serialize() const;
    bool Deserialize(const nlohmann::json& data);

    std::string uid;
    AABB ownWorldAABB;
    AABB worldAABB;
};
