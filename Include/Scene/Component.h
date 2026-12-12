
#pragma once
#include <nlohmann/json.hpp>

class GameObject;

// ============================================================
// COMPONENT TYPE
// ============================================================

enum class ComponentType
{
    Transform,
    MeshRenderer,
    Texture,
    Camera,
    Unknown
};

// ============================================================
// COMPONENT
// Clase base de todos los componentes
// ============================================================

class Component
{
public:

    // Constructor / Destructor
    Component(GameObject* owner, ComponentType type);
    virtual ~Component();

    // Ciclo de vida
    virtual void Enable();
    virtual void Update(float dt = 0.0f);
    virtual void Disable();

    // Activación
    void SetActive(bool active);
    bool IsActive() const;

    // Información
    ComponentType GetType() const;
    GameObject* GetOwner() const;

    // Actualización controlada
    void Tick(float dt, bool ownerActive);

    virtual nlohmann::json Serialize() const;
    virtual bool Deserialize(const nlohmann::json& data);

protected:

    ComponentType type = ComponentType::Unknown;

    bool active = true;
    bool enabled = false;

    GameObject* owner = nullptr;
};
