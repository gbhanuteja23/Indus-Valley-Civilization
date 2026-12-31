#pragma once

#include "pathtracer/GPUStructs.h"

#include <glm/vec3.hpp>

namespace RealityTransformer {

struct SolarEphemerisConfig {
    bool enabled = false;
    float latitudeDeg = 27.3242f;   // Mohenjo-daro, Larkana District, Sindh floodplain
    float solarHour = 9.50f;        // Local apparent solar time [0..24), default 09:30 morning raking light
    int dayOfYear = 110;            // Late April dry pre-monsoon harvest season
    float dustTurbidity = 0.32f;    // Suspended Indus alluvial dust-haze [0..1]
    float hazeDensity = 0.00055f;   // Aerial perspective extinction coefficient (1/m)
    float waterTurbidity = 0.24f;   // Great Bath suspended mineral silt scattering [0..1]
    float waterRippleAmp = 0.022f;  // Capillary surface micro-ripple normal amplitude
    float elapsedTimeSec = 0.0f;    // Continuous simulation clock for water micro-ripples
};

struct SolarEphemerisState {
    glm::vec3 sunDirection{ 0.42f, 0.74f, 0.52f }; // Unit vector pointing TOWARD the sun (+Y up, +X East, +Z South)
    float elevationRad = 0.85f;
    float azimuthRad = 2.1f;
    float directIntensity = 3.4f;
    glm::vec3 sunColor{ 1.0f, 0.94f, 0.83f };
    glm::vec3 skyZenithColor{ 0.13f, 0.30f, 0.62f };
    glm::vec3 skyHorizonColor{ 0.82f, 0.74f, 0.60f };
    glm::vec3 groundBounceColor{ 0.28f, 0.21f, 0.15f };
    glm::vec3 hazeColor{ 0.84f, 0.73f, 0.57f };
};

class SolarEphemeris {
public:
    static SolarEphemerisState Evaluate(const SolarEphemerisConfig& cfg) noexcept;
    static SolarAtmosphereUBO PackUBO(const SolarEphemerisConfig& cfg, const SolarEphemerisState& state) noexcept;
};

} // namespace RealityTransformer
