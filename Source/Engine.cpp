#include "Engine.h"

#include <iostream>

#include "Log.h"

#include "Window.h"
#include "Input.h"
#include "ResourceManager.h"
#include "Render.h"
#include "Scene/Scene.h"
#include "Editor.h"

//#include "Textures.h"
//#include "Audio.h"



// ============================================================
// CONSTRUCTOR
// ============================================================

Engine::Engine()
{
    LOG("Constructor Engine::Engine");


    // ========================================================
    // MODULES
    // ========================================================

    window = std::make_shared<Window>();
    input = std::make_shared<Input>();
    resourceManager = std::make_shared<ResourceManager>();
    render = std::make_shared<Render>();
    #ifndef SUPERENGINE_GAME_MODE
    editor = std::make_shared<Editor>();
    #endif
    scene = std::make_shared<Scene>();
    /*
    textures = std::make_shared<Textures>();
    audio = std::make_shared<Audio>();
   
    */


    // ========================================================
    // MODULE ORDER
    // ========================================================
    //
    // Awake / Start / Update se ejecutan en este orden.
    //
    // CleanUp se ejecuta en orden inverso.
    //
    // Window
    // Input
    // Assets
    // Render
    // Editor
    //
    // ========================================================

    AddModule(
        std::static_pointer_cast<Module>(window)
    );

    AddModule(
        std::static_pointer_cast<Module>(input)
    );

    AddModule(
        std::static_pointer_cast<Module>(resourceManager)
    );

    AddModule(
        std::static_pointer_cast<Module>(scene)
    );
    /*
    AddModule(
        std::static_pointer_cast<Module>(textures)
    );

    AddModule(
        std::static_pointer_cast<Module>(audio)
    );

    
    */


    // Render después de Assets
    AddModule(
        std::static_pointer_cast<Module>(render)
    );


    // Editor después de Render
    AddModule(
        std::static_pointer_cast<Module>(editor)
    );

    render->SetCamera(&editorCamera);
}


// ============================================================
// SINGLETON
// ============================================================

Engine& Engine::GetInstance()
{
    static Engine instance;

    return instance;
}


// ============================================================
// ADD MODULE
// ============================================================

void Engine::AddModule(
    std::shared_ptr<Module> module
)
{
    module->Init();

    moduleList.push_back(module);
}


// ============================================================
// AWAKE
// ============================================================

bool Engine::Awake()
{
    LOG("Engine::Awake");

    bool result = true;


    for (const auto& module : moduleList)
    {
        result = module->Awake();

        if (!result)
        {
            break;
        }
    }


    return result;
}


// ============================================================
// START
// ============================================================

bool Engine::Start()
{
    LOG("Engine::Start");

    bool result = true;


    for (const auto& module : moduleList)
    {
        result = module->Start();

        if (!result)
        {
            break;
        }
    }

#ifdef SUPERENGINE_GAME_MODE
    if (!scene->BeginPlay())
        return false;

    timeManager.Start();
#endif

    return result;
}


// ============================================================
// UPDATE
// ============================================================

bool Engine::Update()
{
    bool ret = true;


    PrepareUpdate();


    // --------------------------------------------------------
    // Check quit event
    // --------------------------------------------------------

    if (input->GetWindowEvent(WE_QUIT) == true)
    {
        ret = false;
    }


    // --------------------------------------------------------
    // PreUpdate
    // --------------------------------------------------------

    if (ret == true)
    {
        ret = PreUpdate();
    }


    // --------------------------------------------------------
    // Update
    // --------------------------------------------------------

    if (ret == true)
    {
        ret = DoUpdate();
    }


    // --------------------------------------------------------
    // PostUpdate
    // --------------------------------------------------------

    if (ret == true)
    {
        ret = PostUpdate();
    }


    FinishUpdate();


    return ret;
}


// ============================================================
// CLEAN UP
// ============================================================

bool Engine::CleanUp()
{
    LOG("Engine::CleanUp");

    bool result = true;


    // ========================================================
    // IMPORTANT:
    // CleanUp in REVERSE order
    // ========================================================

    for (auto it = moduleList.rbegin();
        it != moduleList.rend();
        ++it)
    {
        result = (*it)->CleanUp();

        if (!result)
        {
            break;
        }
    }


    return result;
}


// ============================================================
// PREPARE UPDATE
// ============================================================

void Engine::PrepareUpdate()
{
    static std::uint64_t lastTime = SDL_GetTicks();

    const std::uint64_t currentTime = SDL_GetTicks();

    const float realDeltaTime =
        static_cast<float>(currentTime - lastTime) / 1000.0f;

    lastTime = currentTime;

    // Tiempo real limitado para evitar saltos en módulos como la cámara.
    dt = realDeltaTime;

    if (dt > 0.1f)
        dt = 0.1f;

    // El Time Manager conserva el delta real sin limitar.
    timeManager.Update(realDeltaTime);
}


// ============================================================
// FINISH UPDATE
// ============================================================

void Engine::FinishUpdate()
{
    window->SwapBuffers();
}


// ============================================================
// PRE UPDATE
// ============================================================

bool Engine::PreUpdate()
{
    bool result = true;


    for (const auto& module : moduleList)
    {
        result = module->PreUpdate();

        if (!result)
        {
            break;
        }
    }


    return result;
}


// ============================================================
// UPDATE
// ============================================================

bool Engine::DoUpdate()
{
    for (auto& module : moduleList)
    {
        // La Scene solo se actualiza cuando la simulación debe avanzar.
        if (module == scene)
        {
            if (timeManager.ShouldUpdateGame())
            {
                if (!module->Update(timeManager.GetDeltaTime()))
                    return false;
            }

            continue;
        }

        // Los demás módulos siguen funcionando con tiempo real.
        if (!module->Update(dt))
            return false;
    }

    return true;
}


// ============================================================
// POST UPDATE
// ============================================================

bool Engine::PostUpdate()
{
    bool result = true;


    for (const auto& module : moduleList)
    {
        result = module->PostUpdate();

        if (!result)
        {
            break;
        }
    }


    return result;
}

bool Engine::StartPlay()
{
    if (timeManager.IsPlaying())
    {
        if (timeManager.IsPaused())
            timeManager.Resume();

        return true;
    }

    if (scene == nullptr)
        return false;

    if (!scene->BeginPlay())
    {
        LOG("ERROR: Could not start Play Mode");
        return false;
    }

    timeManager.Start();

    LOG("Play Mode started");

    return true;
}

void Engine::PausePlay()
{
    timeManager.Pause();
}

void Engine::ResumePlay()
{
    timeManager.Resume();
}

bool Engine::StepPlay()
{
    if (!timeManager.IsPlaying())
    {
        if (!StartPlay())
            return false;

        timeManager.Pause();
    }

    timeManager.RequestStep();

    return true;
}

bool Engine::StopPlay()
{
    if (!timeManager.IsPlaying())
        return true;

    if (scene == nullptr)
        return false;

    if (!scene->RestorePlayState())
    {
        LOG("ERROR: Could not restore scene after Play Mode");
        return false;
    }

    if (resourceManager != nullptr)
    {
        scene->ResolveMeshReferences(*resourceManager);
    }

    timeManager.Stop();

    LOG("Play Mode stopped. Scene restored.");

    return true;
}