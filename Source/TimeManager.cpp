#include "TimeManager.h"

#include <algorithm>

void TimeManager::Update(float realDt)
{
    realDeltaTime = std::max(0.0f, realDt);
    realTimeSinceStartup += realDeltaTime;

    updateGameThisFrame = false;
    deltaTime = 0.0f;

    if (!playing)
        return;

    // Cuenta los frames de la aplicación mientras el juego está activo,
    // incluso cuando está pausado.
    ++frameCount;

    if (!paused || stepPending)
    {
        updateGameThisFrame = true;

        // Evitar saltos enormes de simulación después de una pausa del sistema.
        const float clampedDelta =
            std::min(realDeltaTime, MAX_DELTA_TIME);

        deltaTime = clampedDelta * timeScale;
        time += deltaTime;

        if (stepPending)
        {
            stepPending = false;
            paused = true;
        }
    }
}

void TimeManager::Start()
{
    playing = true;
    paused = false;
    stepPending = false;
    updateGameThisFrame = false;

    frameCount = 0;

    time = 0.0f;
    deltaTime = 0.0f;
    timeScale = 1.0f;
}

void TimeManager::Stop()
{
    playing = false;
    paused = false;
    stepPending = false;
    updateGameThisFrame = false;

    frameCount = 0;

    time = 0.0f;
    deltaTime = 0.0f;
    timeScale = 1.0f;
}

void TimeManager::Pause()
{
    if (playing)
    {
        paused = true;
        stepPending = false;
    }
}

void TimeManager::Resume()
{
    if (playing)
    {
        paused = false;
        stepPending = false;
    }
}

void TimeManager::RequestStep()
{
    if (!playing)
        return;

    paused = true;
    stepPending = true;
}

void TimeManager::SetTimeScale(float scale)
{
    timeScale = std::clamp(scale, 0.0f, 4.0f);
}

float TimeManager::GetTime() const
{
    return time;
}

float TimeManager::GetDeltaTime() const
{
    return deltaTime;
}

float TimeManager::GetRealTimeSinceStartup() const
{
    return realTimeSinceStartup;
}

float TimeManager::GetRealDeltaTime() const
{
    return realDeltaTime;
}

float TimeManager::GetTimeScale() const
{
    return timeScale;
}

std::uint64_t TimeManager::GetFrameCount() const
{
    return frameCount;
}

bool TimeManager::IsPlaying() const
{
    return playing;
}

bool TimeManager::IsPaused() const
{
    return paused;
}

bool TimeManager::ShouldUpdateGame() const
{
    return updateGameThisFrame;
}