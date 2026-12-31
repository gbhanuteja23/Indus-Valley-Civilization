#include "scene/SolarEphemeris.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace RealityTransformer {

SolarEphemerisState SolarEphemeris::Evaluate(const SolarEphemerisConfig& cfg) noexcept {
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kDegToRad = kPi / 180.0f;

    const float latRad = std::clamp(cfg.latitudeDeg, -89.5f, 89.5f) * kDegToRad;
    const int doy = std::clamp(cfg.dayOfYear, 1, 365);

    // Cooper / Spencer solar declination approximation
    const float gamma = (2.0f * kPi / 365.0f) * (static_cast<float>(doy - 81));
    const float declRad = 23.44f * kDegToRad * std::sin(gamma);

    // Local apparent hour angle: H < 0 morning (East), H = 0 solar noon (South), H > 0 afternoon (West)
    float hour = std::fmod(cfg.solarHour, 24.0f);
    if (hour < 0.0f) hour += 24.0f;
    const float hourAngleRad = (hour - 12.0f) * 15.0f * kDegToRad;

    const float sinLat = std::sin(latRad);
    const float cosLat = std::cos(latRad);
    const float sinDec = std::sin(declRad);
    const float cosDec = std::cos(declRad);
    const float cosH = std::cos(hourAngleRad);
    const float sinH = std::sin(hourAngleRad);

    const float sinEl = std::clamp(sinLat * sinDec + cosLat * cosDec * cosH, -1.0f, 1.0f);
    const float elRad = std::asin(sinEl);

    // Canonical Y-up world coordinates: +X = East, +Y = Up, -Z = North, +Z = South
    // Horizontal vector pointing toward the sun:
    //   East  (+X) = -cos(decl) * sin(H)
    //   North (-Z) = (sin(decl)*cos(lat) - cos(decl)*sin(lat)*cos(H))
    //   => +Z (South) = -(North)
    const float sunEast = -cosDec * sinH;
    const float sunNorth = (sinDec * cosLat - cosDec * sinLat * cosH);
    const float sunUp = sinEl;

    glm::vec3 dir(sunEast, sunUp, -sunNorth);
    const float len = glm::length(dir);
    dir = (len > 1e-6f) ? (dir / len) : glm::vec3(0.0f, 1.0f, 0.0f);

    SolarEphemerisState st{};
    st.sunDirection = dir;
    st.elevationRad = elRad;
    st.azimuthRad = std::atan2(sunEast, sunNorth); // 0 = North, +pi/2 = East, pi = South, -pi/2 = West

    const float elDeg = elRad / kDegToRad;
    const float dust = std::clamp(cfg.dustTurbidity, 0.0f, 1.0f);

    if (elDeg <= -6.0f) {
        // Civil night over Sindh floodplain
        st.directIntensity = 0.04f;
        st.sunColor = glm::vec3(0.42f, 0.50f, 0.72f);
        st.skyZenithColor = glm::vec3(0.02f, 0.04f, 0.09f);
        st.skyHorizonColor = glm::vec3(0.06f, 0.07f, 0.11f);
        st.hazeColor = glm::vec3(0.08f, 0.08f, 0.11f);
        st.groundBounceColor = glm::vec3(0.03f, 0.03f, 0.04f);
        // Moon proxy direction so night scenes stay legible
        st.sunDirection = glm::normalize(glm::vec3(-0.35f, 0.65f, 0.45f));
        return st;
    }

    // Kasten-Young optical airmass for Rayleigh + alluvial aerosol extinction
    const float clampedElDeg = std::max(elDeg, -1.5f);
    const float airMass = 1.0f / std::max(
        std::sin(std::max(clampedElDeg, 0.5f) * kDegToRad) +
        0.50572f * std::pow(std::max(clampedElDeg + 6.07995f, 0.5f), -1.6364f),
        0.05f);

    // Wavelength-dependent Rayleigh + Indus dust Mie optical depth
    const glm::vec3 tauRayleigh(0.095f, 0.175f, 0.340f);
    const glm::vec3 tauDust = glm::vec3(0.11f, 0.16f, 0.25f) * (0.35f + 1.45f * dust);
    const glm::vec3 transmittance = glm::exp(-(tauRayleigh + tauDust) * std::min(airMass, 18.0f));

    const float twilightFade = glm::smoothstep(-6.0f, 2.0f, elDeg);
    st.sunColor = glm::clamp(transmittance * glm::vec3(1.06f, 1.01f, 0.96f), glm::vec3(0.05f), glm::vec3(1.0f));
    st.directIntensity = twilightFade * (1.1f + 3.4f * glm::smoothstep(0.0f, 42.0f, elDeg)) * (1.0f - 0.18f * dust);

    const float dayFactor = glm::smoothstep(-2.0f, 28.0f, elDeg);
    const float goldenFactor = twilightFade * (1.0f - glm::smoothstep(2.0f, 26.0f, elDeg));

    const glm::vec3 noonZenith = glm::mix(glm::vec3(0.11f, 0.29f, 0.66f), glm::vec3(0.24f, 0.36f, 0.56f), dust);
    const glm::vec3 duskZenith(0.10f, 0.14f, 0.30f);
    st.skyZenithColor = glm::mix(duskZenith, noonZenith, dayFactor) * (0.30f + 0.75f * twilightFade);

    const glm::vec3 noonHorizon = glm::mix(glm::vec3(0.66f, 0.76f, 0.88f), glm::vec3(0.85f, 0.75f, 0.59f), 0.45f + 0.50f * dust);
    const glm::vec3 goldenHorizon(0.95f, 0.56f, 0.28f);
    st.skyHorizonColor = glm::mix(noonHorizon * twilightFade, goldenHorizon, goldenFactor * 0.78f);

    st.hazeColor = glm::mix(st.skyHorizonColor, glm::vec3(0.83f, 0.70f, 0.52f), 0.35f + 0.45f * dust) *
                   std::max(twilightFade, 0.15f);
    st.groundBounceColor = glm::vec3(0.34f, 0.25f, 0.17f) * (0.20f + 0.80f * dayFactor);
    return st;
}

SolarAtmosphereUBO SolarEphemeris::PackUBO(const SolarEphemerisConfig& cfg, const SolarEphemerisState& state) noexcept {
    SolarAtmosphereUBO ubo{};
    ubo.sunDir_intensity = glm::vec4(state.sunDirection, cfg.enabled ? state.directIntensity : 0.0f);
    ubo.sunColor_elevation = glm::vec4(state.sunColor, state.elevationRad);
    ubo.hazeColor_density = glm::vec4(state.hazeColor, cfg.enabled ? std::max(0.0f, cfg.hazeDensity) : 0.0f);
    // Turquoise-silt Beer-Lambert water absorption (red absorbed fastest, green/blue penetrate ~2.4 m tank)
    ubo.waterAbsorption_time = glm::vec4(0.46f, 0.16f, 0.13f, cfg.elapsedTimeSec);
    ubo.waterParams = glm::vec4(
        std::clamp(cfg.waterTurbidity, 0.0f, 1.0f),
        std::clamp(cfg.waterRippleAmp, 0.0f, 0.15f),
        1.333f,
        cfg.enabled ? 1.0f : 0.0f);
    return ubo;
}

} // namespace RealityTransformer
