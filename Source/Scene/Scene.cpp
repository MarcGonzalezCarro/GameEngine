#include "Scene/AABB.h"
#include "Mesh.h"
#include "Scene/Scene.h"
#include "Log.h"
#include "Components/Transform.h"
#include <algorithm>
#include <functional>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <unordered_set>
#include "ResourceManager.h"
#include "Components/MeshRenderer.h"
#include <limits>
// ============================================================
// CONSTRUCTOR
// ============================================================

Scene::Scene() : Module()
{
    name = "Scene";

    rootObjects.push_back(
        std::make_unique<GameObject>("Scene")
    );
}

Scene::~Scene() = default;

// ============================================================
// AWAKE
// ============================================================

bool Scene::Awake()
{
    LOG("Scene::Awake");

    return true;
}

// ============================================================
// START
// ============================================================

bool Scene::Start()
{
    LOG("Scene::Start");

    return true;
}

// ============================================================
// CREATE GAME OBJECT
// ============================================================

GameObject& Scene::CreateGameObject(
    const std::string& name,
    GameObject* parent)
{
    if (rootObjects.empty())
    {
        rootObjects.push_back(
            std::make_unique<GameObject>("Scene")
        );
    }

    if (parent == nullptr)
        parent = rootObjects.front().get();

    GameObject& object = parent->CreateChild(name);

    EnsureUniqueUIDs(&object);

    return object;
}

// ============================================================
// UPDATE
// ============================================================

bool Scene::Update(float dt)
{
    for (auto& object : rootObjects)
    {
        if (object)
        {
            object->Update(dt);
            object->UpdateWorldAABB();
        }
    }

    return true;
}

// ============================================================
// CLEAR
// ============================================================

void Scene::Clear()
{
    rootObjects.clear();

    rootObjects.push_back(
        std::make_unique<GameObject>("Scene")
    );

    octree.Clear();
    mainCameraUID.clear();
}

// ============================================================
// GET ROOT OBJECTS
// ============================================================

const std::vector<std::unique_ptr<GameObject>>&
Scene::GetRootObjects() const
{
    return rootObjects;
}

GameObject* Scene::FindGameObjectByUID(const std::string& uid) const
{
    if (uid.empty())
        return nullptr;

    std::function<GameObject* (GameObject*)> search =
        [&](GameObject* object) -> GameObject*
        {
            if (object == nullptr)
                return nullptr;

            if (object->GetUID() == uid)
                return object;

            for (const auto& child : object->GetChildren())
            {
                GameObject* result = search(child.get());

                if (result != nullptr)
                    return result;
            }

            return nullptr;
        };

    for (const auto& root : rootObjects)
    {
        GameObject* result = search(root.get());

        if (result != nullptr)
            return result;
    }

    return nullptr;
}

bool Scene::IsUIDInUse(
    const std::string& uid,
    const GameObject* excludedObject) const
{
    if (uid.empty())
        return false;

    std::function<bool(const GameObject*)> search =
        [&](const GameObject* object) -> bool
        {
            if (object == nullptr)
                return false;

            if (object != excludedObject && object->GetUID() == uid)
                return true;

            for (const auto& child : object->GetChildren())
            {
                if (search(child.get()))
                    return true;
            }

            return false;
        };

    for (const auto& root : rootObjects)
    {
        if (search(root.get()))
            return true;
    }

    return false;
}

void Scene::EnsureUniqueUIDs(GameObject* object)
{
    if (object == nullptr)
        return;

    if (IsUIDInUse(object->GetUID(), object))
    {
        std::string newUID;

        do
        {
            newUID = GameObject::GenerateUID();
        } while (IsUIDInUse(newUID));

        object->SetUID(newUID);
    }

    for (const auto& child : object->GetChildren())
    {
        EnsureUniqueUIDs(child.get());
    }
}

bool Scene::SetGameObjectUID(
    GameObject* object,
    const std::string& uid)
{
    if (object == nullptr || uid.empty())
        return false;

    // Comprobar que el objeto pertenece a esta escena.
    bool belongsToScene = false;

    std::function<void(GameObject*)> search =
        [&](GameObject* current)
        {
            if (current == nullptr || belongsToScene)
                return;

            if (current == object)
            {
                belongsToScene = true;
                return;
            }

            for (const auto& child : current->GetChildren())
                search(child.get());
        };

    for (const auto& root : rootObjects)
        search(root.get());

    if (!belongsToScene)
        return false;

    // Rechazar UUID duplicados.
    if (IsUIDInUse(uid, object))
        return false;

    return object->SetUID(uid);
}

bool Scene::DeleteGameObject(GameObject* object)
{
    if (object == nullptr)
        return false;

    // No permitir eliminar el objeto raíz Scene
    if (object == rootObjects.front().get())
        return false;

    GameObject* parent = object->GetParent();

    if (parent != nullptr)
    {
        return parent->RemoveChild(object);
    }

    auto it = std::find_if(
        rootObjects.begin(),
        rootObjects.end(),
        [object](const std::unique_ptr<GameObject>& obj)
        {
            return obj.get() == object;
        }
    );

    if (it == rootObjects.end())
        return false;

    rootObjects.erase(it);

    return true;
}

GameObject* Scene::DuplicateGameObject(GameObject* object)
{
    if (object == nullptr || rootObjects.empty())
        return nullptr;

    // No duplicar la raíz Scene.
    if (object == rootObjects.front().get())
        return nullptr;

    GameObject* duplicate = object->Duplicate();

    if (duplicate != nullptr)
    {
        EnsureUniqueUIDs(duplicate);
    }

    return duplicate;
}

// ============================================================
// REPARENT GAME OBJECT
// ============================================================

bool Scene::ReparentGameObject(
    GameObject* object,
    GameObject* newParent)
{
    if (object == nullptr)
        return false;

    GameObject* sceneRoot = rootObjects.front().get();

    // No mover la raíz de la escena.
    if (object == sceneRoot)
        return false;

    // nullptr significa volver a la raíz de la escena.
    if (newParent == nullptr)
        newParent = sceneRoot;

    // Evitar ciclos en la jerarquía.
    if (newParent == object ||
        newParent->IsDescendantOf(object))
    {
        return false;
    }

    GameObject* oldParent = object->GetParent();

    if (oldParent == nullptr)
        return false;

    // Obtener el Transform del objeto.
    auto* transform = static_cast<Transform*>(
        object->GetComponent(ComponentType::Transform)
        );

    if (transform == nullptr)
        return false;

    // 1. Guardar la matriz global actual.
    const glm::mat4 oldWorldMatrix =
        transform->GetWorldMatrix();

    // 2. Obtener el Transform del nuevo padre.
    auto* parentTransform = static_cast<Transform*>(
        newParent->GetComponent(ComponentType::Transform)
        );

    if (parentTransform == nullptr)
        return false;

    // 3. Obtener la matriz global del nuevo padre.
    const glm::mat4 parentWorldMatrix =
        parentTransform->GetWorldMatrix();

    // Evitar invertir una matriz singular.
    const float determinant = glm::determinant(parentWorldMatrix);

    if (glm::abs(determinant) < 0.000001f)
        return false;

    // 4. Calcular la nueva matriz local.
    const glm::mat4 newLocalMatrix =
        glm::inverse(parentWorldMatrix) * oldWorldMatrix;

    // 5. Extraer el objeto de su padre anterior.
    std::unique_ptr<GameObject> detached =
        oldParent->DetachChild(object);

    if (!detached)
        return false;

    // 6. Añadirlo al nuevo padre.
    if (!newParent->AddChild(std::move(detached)))
        return false;

    // 7. Aplicar la nueva transformación local.
    transform->SetLocalMatrix(newLocalMatrix);

    return true;
}

// ============================================================
// CLEAN UP
// ============================================================

bool Scene::CleanUp()
{
    LOG("Scene::CleanUp");

    Clear();

    return true;
}


// ============================================================
// SERIALIZE SCENE
// ============================================================

nlohmann::json Scene::Serialize() const
{
    nlohmann::json data;

    data["RootObjects"] = nlohmann::json::array();

    for (const auto& object : rootObjects)
    {
        if (object)
            data["RootObjects"].push_back(object->Serialize());
    }

    data["MainCameraUID"] = mainCameraUID;

    return data;
}


// ============================================================
// DESERIALIZE SCENE
// ============================================================

bool Scene::Deserialize(const nlohmann::json& data)
{
    if (!data.is_object() ||
        !data.contains("RootObjects") ||
        !data["RootObjects"].is_array() ||
        data["RootObjects"].empty())
    {
        LOG("ERROR: Invalid scene data");
        return false;
    }

    // Construimos la nueva escena temporalmente.
    // La escena actual no se modifica hasta completar la carga.
    std::vector<std::unique_ptr<GameObject>> loadedObjects;

    for (const auto& objectData : data["RootObjects"])
    {
        if (!objectData.is_object() ||
            !objectData.contains("Name") ||
            !objectData["Name"].is_string())
        {
            LOG("ERROR: Invalid root GameObject data");
            return false;
        }

        const std::string objectName =
            objectData["Name"].get<std::string>();

        auto object = std::make_unique<GameObject>(objectName);

        if (!object->Deserialize(objectData))
        {
            LOG("ERROR: Could not deserialize GameObject: %s",
                objectName.c_str());

            return false;
        }

        loadedObjects.push_back(std::move(object));
    }

    // --------------------------------------------------------
    // COMPROBAR UID DUPLICADOS
    // --------------------------------------------------------

    std::unordered_set<std::string> registeredUIDs;

    std::function<bool(const GameObject*)> validateUIDs =
        [&](const GameObject* object) -> bool
        {
            if (object == nullptr)
                return false;

            if (!registeredUIDs.insert(object->GetUID()).second)
                return false;

            for (const auto& child : object->GetChildren())
            {
                if (!validateUIDs(child.get()))
                    return false;
            }

            return true;
        };

    for (const auto& object : loadedObjects)
    {
        if (!validateUIDs(object.get()))
        {
            LOG("ERROR: Duplicate GameObject UID in scene");
            return false;
        }
    }

    const std::string loadedMainCameraUID = data.value(
        "MainCameraUID",
        std::string()
    );

    // --------------------------------------------------------
    // REEMPLAZAR ESCENA ACTUAL
    // --------------------------------------------------------

    rootObjects = std::move(loadedObjects);
    mainCameraUID = loadedMainCameraUID;
    octree.Clear();

    LOG("Scene deserialized successfully: %d root objects",
        static_cast<int>(rootObjects.size()));

    return true;
}
// ============================================================
// RESOLVE MESH REFERENCES
// ============================================================

bool Scene::ResolveMeshReferences(ResourceManager& resourceManager)
{
    LOG("DEBUG: Starting root objects traversal. Count: %zu",
        rootObjects.size());

    bool allResolved = true;

    std::function<void(GameObject*)> resolveObject =
        [&](GameObject* object)
        {
            if (object == nullptr)
                return;

            // --------------------------------------------
            // RESOLVER MESHRRENDERER
            // --------------------------------------------

            Component* component =
                object->GetComponent(ComponentType::MeshRenderer);

            if (component != nullptr)
            {
                auto* meshRenderer =
                    static_cast<MeshRenderer*>(component);

                if (meshRenderer->HasMesh())
                {
                    std::size_t meshIndex = 0;

                    if (resourceManager.LoadMeshFromLibrary(
                        meshRenderer->GetModelGUID(),
                        meshRenderer->GetSubMeshIndex(),
                        meshIndex))
                    {
                        meshRenderer->SetMeshIndex(meshIndex);

                        const auto& meshes = resourceManager.GetMeshes();

                        if (meshIndex < meshes.size())
                        {
                            const Mesh& mesh = meshes[meshIndex];

                            AABB localBounds;

                            if (mesh.vertices != nullptr)
                            {
                                // Cada vértice tiene 5 floats:
                                // X, Y, Z, U, V.
                                for (GLuint i = 0; i < mesh.num_vertices; ++i)
                                {
                                    const std::size_t offset =
                                        static_cast<std::size_t>(i) * 5;

                                    const glm::vec3 position(
                                        mesh.vertices[offset],
                                        mesh.vertices[offset + 1],
                                        mesh.vertices[offset + 2]
                                    );

                                    localBounds.Encapsulate(position);
                                }
                            }

                            meshRenderer->SetLocalBounds(localBounds);
                        }

                        LOG(
                            "Mesh reference resolved: %s | Submesh: %zu | Index: %zu",
                            meshRenderer->GetModelGUID().c_str(),
                            meshRenderer->GetSubMeshIndex(),
                            meshIndex
                        );
                    }
                    else
                    {
                        // Evitar que utilice accidentalmente el mesh 0.
                        meshRenderer->SetMeshIndex(
                            (std::numeric_limits<std::size_t>::max)()
                        );

                        LOG(
                            "ERROR: Could not resolve mesh reference: %s | Submesh: %zu",
                            meshRenderer->GetModelGUID().c_str(),
                            meshRenderer->GetSubMeshIndex()
                        );

                        allResolved = false;
                    }
                }
            }

            // --------------------------------------------
            // RECORRER HIJOS
            // --------------------------------------------
            LOG("DEBUG: Before GetChildren");

            const auto& children = object->GetChildren();

            LOG("OBJECT '%s' UID='%s' HAS %zu CHILDREN",
                object->GetName().c_str(),
                object->GetUID().c_str(),
                children.size());

            for (size_t i = 0; i < children.size(); ++i)
            {
                const auto& child = children[i];

                if (child)
                {
                    LOG("  CHILD %zu: Name='%s' UID='%s'",
                        i,
                        child->GetName().c_str(),
                        child->GetUID().c_str());
                }
                else
                {
                    LOG("  CHILD %zu: NULL", i);
                }
            }

            for (std::size_t i = 0; i < children.size(); ++i)
            {
                LOG("DEBUG: Checking child %zu of object %s",
                    i,
                    object->GetName().c_str());

                if (!children[i])
                {
                    LOG("WARNING: Null child found");
                    continue;
                }

                LOG("DEBUG: Child pointer valid. Resolving child");

                resolveObject(children[i].get());

                LOG("DEBUG: Child resolved successfully");
            }

            LOG("DEBUG: Finished children of object");
        };

    // --------------------------------------------
    // RECORRER RAÍCES
    // --------------------------------------------

    for (const auto& root : rootObjects)
    {
        resolveObject(root.get());
    }

    for (std::size_t i = 0; i < rootObjects.size(); ++i)
    {
        LOG("DEBUG: Resolving root object %zu", i);

        resolveObject(rootObjects[i].get());

        LOG("DEBUG: Root object %zu resolved", i);
    }

    LOG("DEBUG: Finished resolving all root objects");

    return allResolved;

}

bool Scene::BeginPlay()
{
    if (hasPlaySnapshot)
        return false;

    // Guardar toda la jerarquía antes de comenzar la simulación.
    playSnapshot = Serialize();
    hasPlaySnapshot = true;

    LOG("Scene snapshot saved for Play Mode");

    return true;
}

bool Scene::RestorePlayState()
{
    if (!hasPlaySnapshot)
    {
        LOG("ERROR: No Play Mode snapshot available");
        return false;
    }

    if (!Deserialize(playSnapshot))
    {
        LOG("ERROR: Could not restore Play Mode snapshot");
        return false;
    }

    playSnapshot.clear();
    hasPlaySnapshot = false;

    LOG("Scene restored from Play Mode snapshot");

    return true;
}


// ============================================================
// COLLECT STATIC OBJECTS
// ============================================================

void Scene::CollectStaticObjects(
    GameObject* object,
    std::vector<GameObject*>& objects
) const
{
    if (object == nullptr)
        return;

    Component* component =
        object->GetComponent(ComponentType::MeshRenderer);

    if (object->IsStatic() &&
        component != nullptr &&
        object->GetOwnWorldAABB().valid)
    {
        objects.push_back(object);
    }

    for (const auto& child : object->GetChildren())
    {
        CollectStaticObjects(child.get(), objects);
    }
}

// ============================================================
// REBUILD OCTREE
// ============================================================

void Scene::RebuildOctree()
{
    LOG("RebuildOctree() called");

    octree.Clear();
    

    // Actualizar los límites de la escena antes del bake.
    for (const auto& root : rootObjects)
    {
        if (root)
            root->UpdateWorldAABB();
    }

    std::vector<GameObject*> staticObjects;

    for (const auto& root : rootObjects)
    {
        if (root)
            CollectStaticObjects(root.get(), staticObjects);
    }

    LOG("Static objects found: %zu", staticObjects.size());

    if (staticObjects.empty())
    {
        
        return;
    }

    // Calcular los límites globales de todos los objetos estáticos.
    AABB sceneBounds;
    sceneBounds.Clear();

    for (GameObject* object : staticObjects)
    {
        const AABB& bounds = object->GetOwnWorldAABB();

        sceneBounds.Encapsulate(bounds);
    }

    if (!sceneBounds.valid)
    {
        
        return;
    }

    // Añadir margen para evitar límites degenerados
    // y permitir pequeñas variaciones de posición.
    const glm::vec3 size = sceneBounds.GetSize();

    const float padding = std::max(
        1.0f,
        std::max(size.x, std::max(size.y, size.z)) * 0.05f
    );

    sceneBounds.min -= glm::vec3(padding);
    sceneBounds.max += glm::vec3(padding);

    if (!octree.Create(
        sceneBounds,
        octree.GetMaxObjectsPerNode(),
        octree.GetMaxDepth()
    ))
    {
        return;
    }

    // Insertar objetos y guardar sus límites actuales.
    for (GameObject* object : staticObjects)
    {
        if (octree.Insert(object))
        {
           
        }
    }

    LOG("Octree created: %d", octree.IsCreated());
    LOG("Octree object count: %u", octree.GetObjectCount());

    LOG(
        "Octree rebuilt: %u static objects",
        octree.GetObjectCount()
    );
}



// ============================================================
// GET OCTREE
// ============================================================

const Octree& Scene::GetOctree() const
{
    return octree;
}

Octree& Scene::GetOctree()
{
    return octree;
}

void Scene::SetMainCameraUID(const std::string& uid)
{
    mainCameraUID = uid;
}

const std::string& Scene::GetMainCameraUID() const
{
    return mainCameraUID;
}