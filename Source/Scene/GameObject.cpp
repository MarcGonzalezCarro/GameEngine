
#include "Scene/GameObject.h"

#include "Components/Transform.h"
#include "Components/MeshRenderer.h"
#include "Components/TextureComponent.h"
#include "Components/CameraComponent.h"

#include <array>
#include <cstdint>
#include <cctype>
#include <iomanip>
#include <random>
#include <sstream>
#include <algorithm>

// ============================================================
// CONSTRUCTOR
// ============================================================

GameObject::GameObject(const std::string& name, GameObject* parent)
    : name(name), uid(GenerateUID()), parent(parent)
{
    CreateComponent(ComponentType::Transform);
    CreateComponent(ComponentType::Texture);
}

// ============================================================
// CREATE COMPONENT
// ============================================================

Component& GameObject::CreateComponent(ComponentType type)
{
    // Evitar componentes únicos duplicados.
    if (type == ComponentType::Transform || type == ComponentType::MeshRenderer || type == ComponentType::Texture)
    {
        Component* existing = GetComponent(type);

        if (existing != nullptr)
        {
            return *existing;
        }
    }

    std::unique_ptr<Component> component;

    switch (type)
    {
    case ComponentType::Transform:

        component = std::make_unique<Transform>(this);
        break;

    case ComponentType::MeshRenderer:

        component = std::make_unique<MeshRenderer>(this);
        break;

    case ComponentType::Texture:

        component = std::make_unique<TextureComponent>(this);
        break;

    case ComponentType::Camera:
        component = std::make_unique<CameraComponent>(this);
        break;

        
        return CreateComponent(ComponentType::Unknown);

    case ComponentType::Unknown:
    default:
        return *components.front();
    }

    Component& reference = *component;

    components.push_back(std::move(component));

    return reference;
}

// ============================================================
// CREATE CHILD
// ============================================================

GameObject& GameObject::CreateChild(
    const std::string& childName
)
{
    auto child = std::make_unique<GameObject>(childName, this);

    GameObject& reference = *child;

    children.push_back(std::move(child));

    return reference;
}

// ============================================================
// UPDATE HIERARCHY
// ============================================================

void GameObject::UpdateHierarchy(float dt, bool parentActive)
{
    const bool hierarchyActive = active && parentActive;

    for (auto& component : components)
    {
        if (component)
            component->Tick(dt, hierarchyActive);
    }

    for (auto& child : children)
    {
        if (child)
            child->UpdateHierarchy(dt, hierarchyActive);
    }
}

// ============================================================
// UPDATE
// ============================================================

void GameObject::Update(float dt)
{
    UpdateHierarchy(dt, true);
}

// ============================================================
// GET COMPONENT
// ============================================================

Component* GameObject::GetComponent(ComponentType type)
{
    for (auto& component : components)
    {
        if (component->GetType() == type)
        {
            return component.get();
        }
    }

    return nullptr;
}

// ============================================================
// SET ACTIVE
// ============================================================

void GameObject::SetActive(bool value)
{
    active = value;
}

// ============================================================
// IS ACTIVE
// ============================================================

bool GameObject::IsActive() const
{
    return active;
}

// ============================================================
// GET NAME
// ============================================================

const std::string& GameObject::GetName() const
{
    return name;
}

// ============================================================
// GET PARENT
// ============================================================

GameObject* GameObject::GetParent() const
{
    return parent;
}

// ============================================================
// GET CHILDREN
// ============================================================

const std::vector<std::unique_ptr<GameObject>>&
GameObject::GetChildren() const
{
    return children;
}

// ============================================================
// GET COMPONENTS
// ============================================================

const std::vector<std::unique_ptr<Component>>&
GameObject::GetComponents() const
{
    return components;
}

// ============================================================
// BORRAR HIJOS
// ============================================================

bool GameObject::RemoveChild(GameObject* child)
{
    if (child == nullptr)
        return false;

    auto it = std::find_if(
        children.begin(),
        children.end(),
        [child](const std::unique_ptr<GameObject>& object)
        {
            return object.get() == child;
        }
    );

    if (it == children.end())
        return false;

    children.erase(it);

    return true;
}

// ============================================================
// DUPLICAR GAMEOBJECTS
// ============================================================
GameObject* GameObject::Duplicate(GameObject* newParent)
{
    GameObject* destinationParent =
        newParent ? newParent : parent;

    // No podemos duplicar un objeto raíz desde GameObject.
    if (destinationParent == nullptr)
        return nullptr;

    GameObject& duplicate =
        destinationParent->CreateChild(name + " Copy");

    // Copiar componentes
    CopyComponentsTo(duplicate);

    // Duplicar hijos recursivamente
    for (const auto& child : children)
    {
        child->Duplicate(&duplicate);
    }

    return &duplicate;
}


void GameObject::CopyComponentsTo(GameObject& target)
{
    target.SetStatic(IsStatic());

    for (const auto& component : components)
    {
        if (!component)
            continue;

        switch (component->GetType())
        {
        case ComponentType::Transform:
        {
            auto* source =
                static_cast<Transform*>(component.get());

            auto* destination =
                static_cast<Transform*>(
                    target.GetComponent(ComponentType::Transform)
                    );

            if (destination != nullptr)
            {
                destination->SetPosition(source->GetPosition());
                destination->SetRotation(source->GetRotation());
                destination->SetScale(source->GetScale());
                destination->SetActive(source->IsActive());
            }

            break;
        }

        case ComponentType::MeshRenderer:
        {
            auto* source =
                static_cast<MeshRenderer*>(component.get());

            auto& newComponent =
                target.CreateComponent(ComponentType::MeshRenderer);

            auto* destination =
                static_cast<MeshRenderer*>(&newComponent);

            destination->SetModelReference(
                source->GetModelGUID(),
                source->GetSubMeshIndex()
            );

            destination->SetMeshIndex(source->GetMeshIndex());
            destination->SetLocalBounds(source->GetLocalBounds());

            destination->SetShowFaceNormals(
                source->GetShowFaceNormals()
            );

            destination->SetShowVertexNormals(
                source->GetShowVertexNormals()
            );

            destination->SetUseCheckerboard(
                source->GetUseCheckerboard()
            );

            destination->SetActive(source->IsActive());

            break;
        }

        case ComponentType::Texture:
        {
            auto* source =
                static_cast<TextureComponent*>(component.get());

            auto& newComponent =
                target.CreateComponent(ComponentType::Texture);

            auto* destination =
                static_cast<TextureComponent*>(&newComponent);

            destination->SetTextureGUID(
                source->GetTextureGUID()
            );

            destination->SetActive(source->IsActive());

            break;
        }
        case ComponentType::Camera:
        {
            auto& newComponent =
                target.CreateComponent(ComponentType::Camera);

            newComponent.Deserialize(component->Serialize());

            break;
        }

        default:
            break;
        }
    }
}


void GameObject::SetName(const std::string& newName)
{
    if (!newName.empty())
    {
        name = newName;
    }
}

// ============================================================
// DETACH CHILD
// ============================================================

std::unique_ptr<GameObject> GameObject::DetachChild(GameObject* child)
{
    if (child == nullptr)
        return nullptr;

    auto it = std::find_if(
        children.begin(),
        children.end(),
        [child](const std::unique_ptr<GameObject>& object)
        {
            return object.get() == child;
        }
    );

    if (it == children.end())
        return nullptr;

    std::unique_ptr<GameObject> detached = std::move(*it);

    children.erase(it);

    detached->parent = nullptr;

    return detached;
}

// ============================================================
// ADD CHILD
// ============================================================

bool GameObject::AddChild(std::unique_ptr<GameObject> child)
{
    if (!child || child.get() == this)
        return false;

    if (IsDescendantOf(child.get()))
        return false;

    child->parent = this;

    children.push_back(std::move(child));

    return true;
}

// ============================================================
// IS DESCENDANT OF
// ============================================================

bool GameObject::IsDescendantOf(GameObject* object) const
{
    GameObject* current = parent;

    while (current != nullptr)
    {
        if (current == object)
            return true;

        current = current->parent;
    }

    return false;
}

std::string GameObject::GenerateUID()
{

    static std::mt19937_64 generator([]()
        {
            std::random_device rd;
            std::seed_seq seed{
                rd(), rd(), rd(), rd(),
                rd(), rd(), rd(), rd()
            };

            return std::mt19937_64(seed);
        }());

    std::uniform_int_distribution<unsigned int> distribution(0, 255);

    std::array<uint8_t, 16> bytes{};

    for (uint8_t& byte : bytes)
        byte = static_cast<uint8_t>(distribution(generator));

    // UUID versión 4.
    bytes[6] = (bytes[6] & 0x0F) | 0x40;

    // Variante RFC 4122.
    bytes[8] = (bytes[8] & 0x3F) | 0x80;

    std::ostringstream result;

    result << std::hex << std::setfill('0');

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            result << '-';

        result << std::setw(2) << static_cast<unsigned int>(bytes[i]);
    }

    return result.str();
}

bool GameObject::IsValidUID(const std::string& uid)
{
    if (uid.size() != 36)
        return false;

    for (size_t i = 0; i < uid.size(); ++i)
    {
        if (i == 8 || i == 13 || i == 18 || i == 23)
        {
            if (uid[i] != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(uid[i])))
        {
            return false;
        }
    }

    return true;
}

const std::string& GameObject::GetUID() const
{
    return uid;
}

bool GameObject::SetUID(const std::string& newUID)
{
    if (!IsValidUID(newUID))
        return false;

    uid = newUID;
    return true;
}


nlohmann::json GameObject::Serialize() const
{
    nlohmann::json data;

    data["UID"] = uid;
    data["Name"] = name;
    data["Active"] = active;
    data["Static"] = isStatic;

    // Serializar componentes.
    data["Components"] = nlohmann::json::array();

    for (const auto& component : components)
    {
        if (component)
            data["Components"].push_back(component->Serialize());
    }

    // Serializar hijos recursivamente.
    data["Children"] = nlohmann::json::array();

    for (const auto& child : children)
    {
        if (child)
            data["Children"].push_back(child->Serialize());
    }

    return data;
}

bool GameObject::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object())
        return false;

    // --------------------------------------------------------
    // VALIDAR DATOS PRINCIPALES
    // --------------------------------------------------------

    if (!data.contains("UID") ||
        !data["UID"].is_string() ||
        !data.contains("Name") ||
        !data["Name"].is_string() ||
        !data.contains("Active") ||
        !data["Active"].is_boolean() ||
        !data.contains("Components") ||
        !data["Components"].is_array() ||
        !data.contains("Children") ||
        !data["Children"].is_array())
    {
        return false;
    }

    const std::string newUID = data["UID"].get<std::string>();

    if (!SetUID(newUID))
        return false;

    name = data["Name"].get<std::string>();
    active = data["Active"].get<bool>();
    // Recuperar estado estático.
    // Compatibilidad con escenas antiguas.
    if (data.contains("Static"))
    {
        if (!data["Static"].is_boolean())
            return false;

        isStatic = data["Static"].get<bool>();
    }
    else
    {
        isStatic = false;
    }

    // --------------------------------------------------------
    // DESERIALIZAR COMPONENTES
    // --------------------------------------------------------

    for (const auto& componentData : data["Components"])
    {
        if (!componentData.is_object() ||
            !componentData.contains("Type") ||
            !componentData["Type"].is_string())
        {
            return false;
        }

        const std::string type =
            componentData["Type"].get<std::string>();

        ComponentType componentType = ComponentType::Unknown;

        if (type == "Transform")
            componentType = ComponentType::Transform;
        else if (type == "MeshRenderer")
            componentType = ComponentType::MeshRenderer;
        else if (type == "Texture")
            componentType = ComponentType::Texture;
        else if (type == "Camera")
            componentType = ComponentType::Camera;
        else
        {
            // Todavía no tenemos implementada la carga de otros tipos.
            return false;
        }

        Component* component = nullptr;

        // Puede haber varias cámaras en un mismo GameObject.
        if (componentType == ComponentType::Camera)
        {
            component = &CreateComponent(ComponentType::Camera);
        }
        else
        {
            component = GetComponent(componentType);

            if (component == nullptr)
                component = &CreateComponent(componentType);
        }

        if (!component->Deserialize(componentData))
            return false;
    }

    // --------------------------------------------------------
    // DESERIALIZAR HIJOS
    // --------------------------------------------------------

    children.clear();

    for (const auto& childData : data["Children"])
    {
        if (!childData.is_object() ||
            !childData.contains("Name") ||
            !childData["Name"].is_string())
        {
            return false;
        }

        const std::string childName =
            childData["Name"].get<std::string>();

        auto child = std::make_unique<GameObject>(
            childName,
            this
        );

        if (!child->Deserialize(childData))
            return false;

        children.push_back(std::move(child));
    }

    return true;
}

const AABB& GameObject::GetWorldAABB() const
{
    return worldAABB;
}

// ============================================================
// SET STATIC
// ============================================================

void GameObject::SetStatic(bool value)
{
    isStatic = value;

    // Propagar el estado Static a todos los hijos.
    for (auto& child : children)
    {
        if (child)
            child->SetStatic(value);
    }
}

// ============================================================
// IS STATIC
// ============================================================

bool GameObject::IsStatic() const
{
    return isStatic;
}

const AABB& GameObject::GetOwnWorldAABB() const
{
    return ownWorldAABB;
}

void GameObject::UpdateWorldAABBRecursive()
{
    ownWorldAABB.Clear();
    worldAABB.Clear();

    auto* renderer = static_cast<MeshRenderer*>(
        GetComponent(ComponentType::MeshRenderer));

    auto* transform = static_cast<Transform*>(
        GetComponent(ComponentType::Transform));

    if (renderer && transform && renderer->GetLocalBounds().valid)
    {
        ownWorldAABB =
            renderer->GetLocalBounds().Transformed(transform->GetWorldMatrix());

        worldAABB.Encapsulate(ownWorldAABB);
    }

    for (const auto& child : children)
    {
        if (!child)
            continue;

        child->UpdateWorldAABBRecursive();
        worldAABB.Encapsulate(child->GetWorldAABB());
    }
}

void GameObject::UpdateAncestorsAABB()
{
    GameObject* current = parent;

    while (current)
    {
        current->worldAABB.Clear();
        current->worldAABB.Encapsulate(current->ownWorldAABB);

        for (const auto& child : current->children)
        {
            if (child)
                current->worldAABB.Encapsulate(child->GetWorldAABB());
        }

        current = current->parent;
    }
}

void GameObject::UpdateWorldAABB()
{
    UpdateWorldAABBRecursive();
    UpdateAncestorsAABB();
}

// ============================================================
// REMOVE COMPONENT
// ============================================================

bool GameObject::RemoveComponent(Component* component)
{
    if (component == nullptr)
        return false;

    const ComponentType type = component->GetType();

    if (type == ComponentType::Transform)
        return false;

    auto it = std::find_if(
        components.begin(),
        components.end(),
        [component](const std::unique_ptr<Component>& current)
        {
            return current.get() == component;
        }
    );

    if (it == components.end())
        return false;

    components.erase(it);

    if (type == ComponentType::MeshRenderer)
        UpdateWorldAABB();

    return true;
}