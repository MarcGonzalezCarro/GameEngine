
#include "Components/Transform.h"
#include "Scene/GameObject.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/matrix_decompose.hpp>
#include <cmath>

Transform::Transform(GameObject* owner)
    : Component(owner, ComponentType::Transform)
{
}

const glm::vec3& Transform::GetPosition() const
{
    return position;
}

const glm::vec3& Transform::GetRotation() const
{
    return rotation;
}

const glm::vec3& Transform::GetScale() const
{
    return scale;
}

void Transform::SetPosition(const glm::vec3& value)
{
    if (position == value)
        return;

    position = value;

    if (owner)
        owner->UpdateWorldAABB();
}

void Transform::SetRotation(const glm::vec3& degrees)
{
    if (rotation == degrees)
        return;

    rotation = degrees;

    if (owner)
        owner->UpdateWorldAABB();
}

void Transform::SetScale(const glm::vec3& value)
{
    if (scale == value)
        return;

    scale = value;

    if (owner)
        owner->UpdateWorldAABB();
}

glm::mat4 Transform::GetLocalMatrix() const
{
    const glm::mat4 translation = glm::translate(glm::mat4(1.0f), position);

    const glm::mat4 rotationMatrix = glm::mat4_cast(glm::quat(glm::radians(rotation)));

    const glm::mat4 scaleMatrix = glm::scale(glm::mat4(1.0f), scale);

    return translation * rotationMatrix * scaleMatrix;
}

glm::mat4 Transform::GetWorldMatrix() const
{
    const glm::mat4 local = GetLocalMatrix();

    if (owner == nullptr || owner->GetParent() == nullptr)
        return local;

    Component* component = owner->GetParent()->GetComponent(ComponentType::Transform);

    if (component == nullptr)
        return local;

    const auto* parentTransform = static_cast<const Transform*>(component);

    return parentTransform->GetWorldMatrix() * local;
}

void Transform::SetLocalMatrix(const glm::mat4& matrix)
{
    glm::vec3 skew;
    glm::vec4 perspective;
    glm::quat quaternion;

    glm::decompose(
        matrix,
        scale,
        quaternion,
        position,
        skew,
        perspective
    );

    rotation = glm::degrees(glm::eulerAngles(quaternion));

    if (owner)
        owner->UpdateWorldAABB();
}


nlohmann::json Transform::Serialize() const
{
    nlohmann::json data = Component::Serialize();

    data["Position"] = {
        position.x,
        position.y,
        position.z
    };

    data["Rotation"] = {
        rotation.x,
        rotation.y,
        rotation.z
    };

    data["Scale"] = {
        scale.x,
        scale.y,
        scale.z
    };

    return data;
}

bool Transform::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object())
        return false;

    // Comprobar que existen los tres campos.
    if (!data.contains("Position") ||
        !data.contains("Rotation") ||
        !data.contains("Scale"))
    {
        return false;
    }

    const auto& jsonPosition = data["Position"];
    const auto& jsonRotation = data["Rotation"];
    const auto& jsonScale = data["Scale"];

    // Comprobar que son arrays de tres elementos.
    if (!jsonPosition.is_array() || jsonPosition.size() != 3 ||
        !jsonRotation.is_array() || jsonRotation.size() != 3 ||
        !jsonScale.is_array() || jsonScale.size() != 3)
    {
        return false;
    }

    // Comprobar que todos los elementos son numéricos.
    for (int i = 0; i < 3; ++i)
    {
        if (!jsonPosition[i].is_number() ||
            !jsonRotation[i].is_number() ||
            !jsonScale[i].is_number())
        {
            return false;
        }
    }

    // Leer los valores.
    glm::vec3 newPosition(
        jsonPosition[0].get<float>(),
        jsonPosition[1].get<float>(),
        jsonPosition[2].get<float>()
    );

    glm::vec3 newRotation(
        jsonRotation[0].get<float>(),
        jsonRotation[1].get<float>(),
        jsonRotation[2].get<float>()
    );

    glm::vec3 newScale(
        jsonScale[0].get<float>(),
        jsonScale[1].get<float>(),
        jsonScale[2].get<float>()
    );

    if (!std::isfinite(newPosition.x) ||
        !std::isfinite(newPosition.y) ||
        !std::isfinite(newPosition.z) ||

        !std::isfinite(newRotation.x) ||
        !std::isfinite(newRotation.y) ||
        !std::isfinite(newRotation.z) ||

        !std::isfinite(newScale.x) ||
        !std::isfinite(newScale.y) ||
        !std::isfinite(newScale.z))
    {
        return false;
    }

    // Recuperar también el estado Active del componente.
    if (!Component::Deserialize(data))
        return false;

    position = newPosition;
    rotation = newRotation;
    scale = newScale;

    return true;
}
