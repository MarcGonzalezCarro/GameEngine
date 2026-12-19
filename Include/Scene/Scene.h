
#pragma once

#include <vector>
#include <memory>
#include <string>
#include <nlohmann/json.hpp>

#include "Module.h"
#include "Scene/GameObject.h"
#include "Scene/Octree.h"

class ResourceManager;
// ============================================================
// SCENE
// ============================================================

class Scene : public Module
{
public:

    Scene();
    ~Scene();

    // Ciclo de vida
    bool Awake() override;
    bool Start() override;
    bool Update(float dt) override;
    bool CleanUp() override;

    // Creación de objetos
    GameObject& CreateGameObject(
        const std::string& name,
        GameObject* parent = nullptr
    );

    // Gestión de la escena
    void Clear();

    const std::vector<std::unique_ptr<GameObject>>&
        GetRootObjects() const;

    bool DeleteGameObject(GameObject* object);

    GameObject* DuplicateGameObject(GameObject* object);

    bool ReparentGameObject(
        GameObject* object,
        GameObject* newParent
    );

    // Búsqueda por UUID
    GameObject* FindGameObjectByUID(const std::string& uid) const;

    // Asignación segura de UUID (para futuras cargas de escenas)
    bool SetGameObjectUID(GameObject* object, const std::string& uid);

    nlohmann::json Serialize() const;
    bool Deserialize(const nlohmann::json& data);
    bool ResolveMeshReferences(ResourceManager& resourceManager);

    bool BeginPlay();
    bool RestorePlayState();

    // Octree
    void RebuildOctree();
    const Octree& GetOctree() const;
    Octree& GetOctree();

    void SetMainCameraUID(const std::string& uid);
    const std::string& GetMainCameraUID() const;
private:

    // Objetos raíz de la escena
    std::vector<std::unique_ptr<GameObject>> rootObjects;

    bool IsUIDInUse(
        const std::string& uid,
        const GameObject* excludedObject = nullptr
    ) const;

    void EnsureUniqueUIDs(GameObject* object);

    nlohmann::json playSnapshot;
    bool hasPlaySnapshot = false;

    // Octree
    Octree octree;
    
    void CollectStaticObjects(
        GameObject* object,
        std::vector<GameObject*>& objects
    ) const;

    std::string mainCameraUID;
   

};
