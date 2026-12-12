#pragma once

#include <cstdint>

class TimeManager
{
public:
    void Update(float realDeltaTime);

    void Start();
    void Stop();
    void Pause();
    void Resume();
    void RequestStep();

    void SetTimeScale(float scale);

    float GetTime() const;
    float GetDeltaTime() const;

    float GetRealTimeSinceStartup() const;
    float GetRealDeltaTime() const;

    float GetTimeScale() const;

    std::uint64_t GetFrameCount() const;

    bool IsPlaying() const;
    bool IsPaused() const;
    bool ShouldUpdateGame() const;

private:
    bool playing = false;
    bool paused = false;
    bool stepPending = false;
    bool updateGameThisFrame = false;

    std::uint64_t frameCount = 0;

    float time = 0.0f;
    float deltaTime = 0.0f;
    float timeScale = 1.0f;

    float realTimeSinceStartup = 0.0f;
    float realDeltaTime = 0.0f;

    static constexpr float MAX_DELTA_TIME = 0.1f;
};