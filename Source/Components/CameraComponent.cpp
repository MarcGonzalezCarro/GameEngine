#include "Components/CameraComponent.h"

#include "Components/Transform.h"
#include "Scene/GameObject.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/norm.hpp>

#include <cmath>

CameraComponent::CameraComponent(GameObject* owner)
    : Component(owner, ComponentType::Camera)
{
}

glm::vec3 CameraComponent::GetWorldPosition() const
{
    if (GetOwner() == nullptr)
        return glm::vec3(0.0f);

    auto* transform = static_cast<Transform*>(
        GetOwner()->GetComponent(ComponentType::Transform)
        );

    if (transform == nullptr)
        return glm::vec3(0.0f);

    const glm::mat4 world = transform->GetWorldMatrix();

    return glm::vec3(world[3]);
}

glm::vec3 CameraComponent::GetWorldFront() const
{
    if (GetOwner() == nullptr)
        return glm::vec3(0.0f, 0.0f, 1.0f);

    auto* transform = static_cast<Transform*>(
        GetOwner()->GetComponent(ComponentType::Transform)
        );

    if (transform == nullptr)
        return glm::vec3(0.0f, 0.0f, 1.0f);

    const glm::mat4 world = transform->GetWorldMatrix();

    glm::vec3 front = glm::vec3(world[2]);

    if (glm::length2(front) < 0.000001f)
        return glm::vec3(0.0f, 0.0f, 1.0f);

    return glm::normalize(front);
}

glm::vec3 CameraComponent::GetWorldUp() const
{
    if (GetOwner() == nullptr)
        return glm::vec3(0.0f, 1.0f, 0.0f);

    auto* transform = static_cast<Transform*>(
        GetOwner()->GetComponent(ComponentType::Transform)
        );

    if (transform == nullptr)
        return glm::vec3(0.0f, 1.0f, 0.0f);

    const glm::mat4 world = transform->GetWorldMatrix();

    glm::vec3 up = glm::vec3(world[1]);

    if (glm::length2(up) < 0.000001f)
        return glm::vec3(0.0f, 1.0f, 0.0f);

    return glm::normalize(up);
}

glm::mat4 CameraComponent::GetViewMatrix() const
{
    const glm::vec3 position = GetWorldPosition();
    const glm::vec3 front = GetWorldFront();
    const glm::vec3 up = GetWorldUp();

    return glm::lookAt(
        position,
        position + front,
        up
    );
}

glm::mat4 CameraComponent::GetProjectionMatrix()
{
    if (projectionDirty)
        RecalculateProjection();

    return projectionMatrix;
}

void CameraComponent::RecalculateProjection()
{
    const float horizontalRadians = glm::radians(horizontalFOV);

    // HOR+: el FOV horizontal permanece constante.
    // El vertical se adapta al aspect ratio.
    const float verticalRadians =
        2.0f * std::atan(
            std::tan(horizontalRadians * 0.5f) / aspectRatio
        );

    projectionMatrix = glm::perspective(
        verticalRadians,
        aspectRatio,
        nearPlane,
        farPlane
    );

    projectionDirty = false;
}

void CameraComponent::SetAspectRatio(float value)
{
    if (value <= 0.0f || !std::isfinite(value))
        return;

    if (std::abs(aspectRatio - value) < 0.0001f)
        return;

    aspectRatio = value;
    projectionDirty = true;
}

float CameraComponent::GetHorizontalFOV() const
{
    return horizontalFOV;
}

void CameraComponent::SetHorizontalFOV(float degrees)
{
    if (!std::isfinite(degrees))
        return;

    horizontalFOV = glm::clamp(degrees, 1.0f, 179.0f);
    projectionDirty = true;
}

float CameraComponent::GetNearPlane() const
{
    return nearPlane;
}

void CameraComponent::SetNearPlane(float value)
{
    if (!std::isfinite(value) || value <= 0.0f || value >= farPlane)
        return;

    nearPlane = value;
    projectionDirty = true;
}

float CameraComponent::GetFarPlane() const
{
    return farPlane;
}

void CameraComponent::SetFarPlane(float value)
{
    if (!std::isfinite(value) || value <= nearPlane)
        return;

    farPlane = value;
    projectionDirty = true;
}

bool CameraComponent::IsFrustumCullingEnabled() const
{
    return frustumCulling;
}

void CameraComponent::SetFrustumCullingEnabled(bool enabled)
{
    frustumCulling = enabled;
}

nlohmann::json CameraComponent::Serialize() const
{
    nlohmann::json data = Component::Serialize();

    data["HorizontalFOV"] = horizontalFOV;
    data["NearPlane"] = nearPlane;
    data["FarPlane"] = farPlane;
    data["FrustumCulling"] = frustumCulling;
    data["ShowAABBs"] = showAABBs;
    data["ShowFrustum"] = showFrustum;

    return data;
}

bool CameraComponent::Deserialize(const nlohmann::json& data)
{
    if (!Component::Deserialize(data))
        return false;

    if (!data.contains("HorizontalFOV") ||
        !data["HorizontalFOV"].is_number() ||
        !data.contains("NearPlane") ||
        !data["NearPlane"].is_number() ||
        !data.contains("FarPlane") ||
        !data["FarPlane"].is_number() ||
        !data.contains("FrustumCulling") ||
        !data["FrustumCulling"].is_boolean())
    {
        return false;
    }

    bool loadedShowAABBs = false;
    bool loadedShowFrustum = false;

    if (data.contains("ShowAABBs"))
    {
        if (!data["ShowAABBs"].is_boolean())
            return false;

        loadedShowAABBs = data["ShowAABBs"].get<bool>();
    }

    if (data.contains("ShowFrustum"))
    {
        if (!data["ShowFrustum"].is_boolean())
            return false;

        loadedShowFrustum = data["ShowFrustum"].get<bool>();
    }

    const float fov = data["HorizontalFOV"].get<float>();
    const float nearValue = data["NearPlane"].get<float>();
    const float farValue = data["FarPlane"].get<float>();

    if (!std::isfinite(fov) ||
        !std::isfinite(nearValue) ||
        !std::isfinite(farValue) ||
        fov < 1.0f || fov > 179.0f ||
        nearValue <= 0.0f ||
        farValue <= nearValue)
    {
        return false;
    }

    horizontalFOV = fov;
    nearPlane = nearValue;
    farPlane = farValue;
    frustumCulling = data["FrustumCulling"].get<bool>();
    showAABBs = loadedShowAABBs;
    showFrustum = loadedShowFrustum;
    projectionDirty = true;

    return true;
}

bool CameraComponent::GetShowAABBs() const
{
    return showAABBs;
}

void CameraComponent::SetShowAABBs(bool enabled)
{
    showAABBs = enabled;
}

bool CameraComponent::GetShowFrustum() const
{
    return showFrustum;
}

void CameraComponent::SetShowFrustum(bool enabled)
{
    showFrustum = enabled;
}