#pragma once

#include "scene/Scene.h"
#include "worldmodel/WorldModelBridge.h"

#include <cstdint>
#include <functional>

namespace RealityTransformer {

struct IvcWorldModelUIState {
    bool active = false;
    bool* paused = nullptr;
    uint64_t stepIndex = 0;
    double simTimeSec = 0.0;
    float solarHour = 9.0f;
    bool policyLoaded = false;
    bool worldModelLoaded = false;
    float policyLatencyMs = 0.0f;
    float wmLatencyMs = 0.0f;
    float wmRolloutDriftL2 = 0.0f;
    float wmEpistemicStd = 0.0f;
    float gtReward = 0.0f;
    float predReward = 0.0f;
    int* reanchorHorizon = nullptr;
    int numCarts = 14;
    int yieldedCarts = 0;
    float minCartCitizenClearanceM = 0.0f;
    float maxRoadLateralErrorM = 0.0f;
    int numCitizens = 220;
    int dawnCount = 0;
    int middayCount = 0;
    int duskCount = 0;
    std::function<void()> onStepOnce;
    std::function<void()> onResetEpisode;
};

class WorldModelPanel {
public:
    WorldModelPanel() = default;

    // Returns true if user requested a manual step/frame change
    bool OnImGuiRender(
        WorldModelBridge& bridge,
        Scene& scene,
        bool& playing,
        const IvcWorldModelUIState* ivcState = nullptr);
};

} // namespace RealityTransformer
