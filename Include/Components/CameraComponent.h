#pragma once

#include "Scene/Component.h"

#include <glm/glm.hpp>

class CameraComponent
    : public Component
{
public:
    explicit CameraComponent(GameObject* owner);

    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix();

    void SetAspectRatio(float aspectRatio);

    float GetHorizontalFOV() const;
    void SetHorizontalFOV(float degrees);

    float GetNearPlane() const;
    void SetNearPlane(float value);

    float GetFarPlane() const;
    void SetFarPlane(float value);

    bool IsFrustumCullingEnabled() const;
    void SetFrustumCullingEnabled(bool enabled);

    glm::vec3 GetWorldPosition() const;
    glm::vec3 GetWorldFront() const;
    glm::vec3 GetWorldUp() const;

    nlohmann::json Serialize() const override;
    bool Deserialize(const nlohmann::json& data) override;

    bool GetShowAABBs() const;
    void SetShowAABBs(bool enabled);

    bool GetShowFrustum() const;
    void SetShowFrustum(bool enabled);

private:
    void RecalculateProjection();

    float horizontalFOV = 90.0f;
    float aspectRatio = 16.0f / 9.0f;
    float nearPlane = 0.1f;
    float farPlane = 1000.0f;

    bool frustumCulling = true;

    glm::mat4 projectionMatrix = glm::mat4(1.0f);
    bool projectionDirty = true;

    bool showAABBs = false;
    bool showFrustum = false;
};