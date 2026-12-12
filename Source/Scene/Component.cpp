
#include "Scene/Component.h"

// ============================================================
// CONSTRUCTOR
// ============================================================

Component::Component(GameObject* owner, ComponentType type)
    : type(type), owner(owner)
{
}

// ============================================================
// DESTRUCTOR
// ============================================================

Component::~Component()
{
    if (enabled)
    {
        Disable();
        enabled = false;
    }
}

// ============================================================
// ENABLE
// ============================================================

void Component::Enable()
{
}

// ============================================================
// UPDATE
// ============================================================

void Component::Update(float dt)
{
}

// ============================================================
// DISABLE
// ============================================================

void Component::Disable()
{
}

// ============================================================
// SET ACTIVE
// ============================================================

void Component::SetActive(bool value)
{
    active = value;
}

// ============================================================
// IS ACTIVE
// ============================================================

bool Component::IsActive() const
{
    return active;
}

// ============================================================
// GET TYPE
// ============================================================

ComponentType Component::GetType() const
{
    return type;
}

// ============================================================
// GET OWNER
// ============================================================

GameObject* Component::GetOwner() const
{
    return owner;
}

// ============================================================
// TICK
// Gestiona el ciclo de vida del componente
// ============================================================

void Component::Tick(float dt, bool ownerActive)
{
    const bool shouldRun = active && ownerActive;

    if (shouldRun && !enabled)
    {
        enabled = true;
        Enable();
    }
    else if (!shouldRun && enabled)
    {
        enabled = false;
        Disable();
    }

    if (shouldRun)
    {
        Update(dt);
    }
}

nlohmann::json Component::Serialize() const
{
    std::string typeName;

    switch (type)
    {
    case ComponentType::Transform:
        typeName = "Transform";
        break;

    case ComponentType::MeshRenderer:
        typeName = "MeshRenderer";
        break;

    case ComponentType::Texture:
        typeName = "Texture";
        break;

    case ComponentType::Camera:
        typeName = "Camera";
        break;

    default:
        typeName = "Unknown";
        break;
    }

    return {
        { "Type", typeName },
        { "Active", active }
    };
}

bool Component::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object())
        return false;

    if (data.contains("Active"))
    {
        if (!data["Active"].is_boolean())
            return false;

        active = data["Active"].get<bool>();
    }

    return true;
}
