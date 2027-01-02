#pragma once

#include <functional>

namespace RealityTransformer {

struct MohenjoDaroMapState {
    float vpMinX = 0.0f;
    float vpMinY = 0.0f;
    float vpMaxX = 0.0f;
    float vpMaxY = 0.0f;

    bool avatarMode = false;
    float focusX = 44.2f;
    float focusY = 0.35f;
    float focusZ = -26.0f;
    float headingYawRad = 3.14159265f; // atan2(fwd.x, fwd.z)

    float solarHour = 10.5f;
    bool lampsLit = false;

    const float* cartStates = nullptr;   // (numCarts, 13) [px, py, pz, ...]
    int numCarts = 0;
    const float* citizenStates = nullptr; // (numCitizens, 6) [px, py, pz, yaw, spd, role]
    int numCitizens = 0;

    bool* expanded = nullptr;
    std::function<void(float x, float z, float yawDeg)> onFastTravel;
};

class MohenjoDaroMapOverlay {
public:
    MohenjoDaroMapOverlay() = default;

    // Renders the compact top-right Viewport minimap and (when *state.expanded is true)
    // the full-city labeled Mohenjo-daro map modal with a top-right Close (X) icon button.
    void OnImGuiRender(const MohenjoDaroMapState& state);
};

} // namespace RealityTransformer
