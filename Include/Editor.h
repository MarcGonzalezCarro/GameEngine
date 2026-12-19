#pragma once

#include "Module.h"
#include "Log.h" // Incluimos tu sistema de logs
#include <string>
#include <vector>
#include <filesystem>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>


class GameObject;
// ============================================================
// MÓDULO EDITOR
// ============================================================
class Editor : public Module
{
public:
    Editor();
    ~Editor();

    bool Awake() override;
    bool Start() override;
    bool PreUpdate() override;
    bool Update(float dt) override;
    bool PostUpdate() override;
    bool CleanUp() override;

    // Selección
    GameObject* GetSelectedObject() const;

    // Consola
    void AddConsoleLog(const std::string& message);

    void QueueExternalFileDrop(
    const std::string& path,
    float x,
    float y
);

private:
    struct PendingExternalFileDrop
    {
        std::string path;
        float x = 0.0f;
        float y = 0.0f;
    };

    struct ProjectFolderTarget
    {
        std::string path;
        float minX = 0.0f;
        float minY = 0.0f;
        float maxX = 0.0f;
        float maxY = 0.0f;
    };

    void DrawHierarchy();
    void DrawHierarchyNode(GameObject& object);
    void DrawTimeWindow();
    void DrawInspector();
    void DrawConsole();
    void DrawSceneWindow();
    void DrawGameWindow();
    void DrawMainMenu();
    void DrawDockspace();
    void DrawConfiguration();
    void DrawResourceManager();
    void DrawAbout();
    void DrawProjectWindow();
    void DrawProjectFolderTree(
        const std::string& folderPath,
        std::vector<ProjectFolderTarget>& folderTargets
    );
    bool imguiInitialized = false;

    void CreatePrimitive(const std::string& primitiveName);

    GameObject* selectedObject = nullptr;

    GameObject* pendingReparentObject = nullptr;
    GameObject* pendingReparentParent = nullptr;

    std::vector<std::string> consoleLogs;

    bool showScene = true;
    bool showGame = true;
    bool showHierarchy = true;
    bool showInspector = true;
    bool showConsole = true;
    bool sceneHovered = false;
    bool sceneFocused = false;
    bool showResourceManager = true;

    bool showConfiguration = false;
    bool showAbout = false;

    bool showTime = false;

    static constexpr int FPS_HISTORY_SIZE = 120;

    float fpsHistory[FPS_HISTORY_SIZE] = {};
    int fpsHistoryOffset = 0;

    // Rendering configuration
    bool vsyncEnabled = true;
    bool depthTestEnabled = true;
    bool cullFaceEnabled = true;
    bool blendingEnabled = true;
    bool multisamplingEnabled = true;
    bool wireframeEnabled = false;
    bool scissorTestEnabled = false;
    bool stencilTestEnabled = false;

    int cullFaceMode = 0;  // 0 = BACK, 1 = FRONT, 2 = FRONT_AND_BACK
    int frontFaceMode = 0; // 0 = CCW, 1 = CW

    // Scene file dialog
    char sceneFileName[128] = "NewScene";
    int sceneDialogMode = 0; // 0 = closed, 1 = save, 2 = load

    bool showProject = true;

    std::filesystem::path currentProjectFolder;
    std::filesystem::path projectCurrentPath;

    

    std::vector<PendingExternalFileDrop> pendingExternalDrops;

};