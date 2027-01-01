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

    // Opposite-phase Full Moon ephemeris (~12.4h offset + 5.14 deg lunar inclination) so the moon rises at dusk (18:30),
    // culminates high across the Southern Sindh sky around midnight, and shimmers across the Great Bath water!
    const float moonHour = std::fmod(hour + 12.35f, 24.0f);
    const float moonHA = (moonHour - 12.0f) * 15.0f * kDegToRad;
    const float moonDecl = std::clamp(declRad + 5.14f * kDegToRad, -28.5f * kDegToRad, 28.5f * kDegToRad);
    const float sinMoonElRaw = std::clamp(
        sinLat * std::sin(moonDecl) + cosLat * std::cos(moonDecl) * std::cos(moonHA), -1.0f, 1.0f);
    const float moonEast = -std::cos(moonDecl) * std::sin(moonHA);
    const float moonNorth = (std::sin(moonDecl) * cosLat - std::cos(moonDecl) * sinLat * std::cos(moonHA));
    // Keep moon gracefully above horizon during civil night so moonlight & water reflection remain visible
    const float moonUp = std::max(sinMoonElRaw, 0.26f);
    st.moonDirection = glm::normalize(glm::vec3(moonEast, moonUp, -moonNorth));
    st.moonColor = glm::vec3(0.66f, 0.79f, 0.98f);

    const float elDeg = elRad / kDegToRad;
    const float dust = std::clamp(cfg.dustTurbidity, 0.0f, 1.0f);

    st.nightFactor = glm::smoothstep(2.0f, -7.5f, elDeg);
    st.oilLampFactor = glm::smoothstep(4.5f, -3.0f, elDeg);

    // Moonlit Sindh night baseline (readable mesopic exposure so brick masonry, streets & Great Bath shine under moonlight)
    const glm::vec3 nightZenith(0.055f, 0.095f, 0.210f);
    const glm::vec3 nightHorizon(0.115f, 0.160f, 0.270f);
    const glm::vec3 nightHaze(0.095f, 0.125f, 0.205f);
    const glm::vec3 nightGround(0.075f, 0.082f, 0.115f);
    const float moonDirect = 0.52f * (0.75f + 0.25f * moonUp);

    if (elDeg <= -8.0f) {
        st.directIntensity = moonDirect;
        st.sunColor = st.moonColor;
        st.sunDirection = st.moonDirection;
        st.skyZenithColor = nightZenith;
        st.skyHorizonColor = nightHorizon;
        st.hazeColor = nightHaze;
        st.groundBounceColor = nightGround;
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
    const glm::vec3 tauDust = glm::vec3(0.10f, 0.15f, 0.23f) * (0.30f + 1.30f * dust);
    const glm::vec3 transmittance = glm::exp(-(tauRayleigh + tauDust) * std::min(airMass, 18.0f));

    const float twilightFade = glm::smoothstep(-8.0f, 2.5f, elDeg);
    const glm::vec3 solarCol = glm::clamp(transmittance * glm::vec3(1.06f, 1.01f, 0.96f), glm::vec3(0.05f), glm::vec3(1.0f));
    const float solarDirect = twilightFade * (1.15f + 3.35f * glm::smoothstep(0.0f, 42.0f, elDeg)) * (1.0f - 0.16f * dust);

    // Smooth cross-fade from setting solar light to rising silver-blue lunar key light across twilight [-8..+2 deg]
    if (solarDirect >= moonDirect * st.nightFactor) {
        st.sunDirection = dir;
        st.sunColor = glm::mix(solarCol, st.moonColor, st.nightFactor * 0.35f);
        st.directIntensity = solarDirect + moonDirect * st.nightFactor * 0.45f;
    } else {
        st.sunDirection = st.moonDirection;
        st.sunColor = glm::mix(solarCol, st.moonColor, st.nightFactor);
        st.directIntensity = glm::mix(solarDirect, moonDirect, st.nightFactor);
    }

    const float dayFactor = glm::smoothstep(-2.0f, 26.0f, elDeg);
    const float goldenFactor = twilightFade * (1.0f - glm::smoothstep(2.0f, 26.0f, elDeg));

    // Elevated sky-dome & warm terracotta courtyard bounce so shaded Great Bath galleries read richly without crushing
    const glm::vec3 noonZenith = glm::mix(glm::vec3(0.14f, 0.35f, 0.74f), glm::vec3(0.26f, 0.40f, 0.62f), dust);
    const glm::vec3 duskZenith(0.11f, 0.16f, 0.34f);
    const glm::vec3 dayZenith = glm::mix(duskZenith, noonZenith, dayFactor) * (0.35f + 0.78f * twilightFade);
    st.skyZenithColor = glm::mix(dayZenith, nightZenith, st.nightFactor);

    const glm::vec3 noonHorizon = glm::mix(glm::vec3(0.68f, 0.79f, 0.92f), glm::vec3(0.86f, 0.77f, 0.63f), 0.38f + 0.45f * dust);
    const glm::vec3 goldenHorizon(0.96f, 0.56f, 0.28f);
    const glm::vec3 dayHorizon = glm::mix(noonHorizon * twilightFade, goldenHorizon, goldenFactor * 0.76f);
    st.skyHorizonColor = glm::mix(dayHorizon, nightHorizon, st.nightFactor);

    const glm::vec3 dayHaze = glm::mix(dayHorizon, glm::vec3(0.84f, 0.72f, 0.55f), 0.30f + 0.40f * dust) *
                              std::max(twilightFade, 0.20f);
    st.hazeColor = glm::mix(dayHaze, nightHaze, st.nightFactor);

    // Warm Harappan kiln-brick & alluvial courtyard indirect bounce
    const glm::vec3 dayBounce = glm::vec3(0.46f, 0.33f, 0.23f) * (0.28f + 0.82f * dayFactor);
    st.groundBounceColor = glm::mix(dayBounce, nightGround, st.nightFactor);
    return st;
}

SolarAtmosphereUBO SolarEphemeris::PackUBO(const SolarEphemerisConfig& cfg, const SolarEphemerisState& state) noexcept {
    SolarAtmosphereUBO ubo{};
    ubo.sunDir_intensity = glm::vec4(state.sunDirection, cfg.enabled ? state.directIntensity : 0.0f);
    ubo.sunColor_elevation = glm::vec4(state.sunColor, state.elevationRad);
    ubo.hazeColor_density = glm::vec4(state.hazeColor, cfg.enabled ? std::max(0.0f, cfg.hazeDensity) : 0.0f);
    // Clean turquoise-emerald Beer-Lambert water absorption (absorbs red fastest, revealing submerged brick steps)
    ubo.waterAbsorption_time = glm::vec4(0.55f, 0.16f, 0.12f, cfg.elapsedTimeSec);
    ubo.waterParams = glm::vec4(
        std::clamp(cfg.waterTurbidity, 0.0f, 1.0f),
        std::clamp(cfg.waterRippleAmp, 0.0f, 0.08f),
        1.333f,
        cfg.enabled ? 1.0f : 0.0f);
    const float flicker = 0.94f + 0.06f * std::sin(cfg.elapsedTimeSec * 7.3f) * std::cos(cfg.elapsedTimeSec * 4.1f);
    ubo.moonDir_nightFactor = glm::vec4(state.moonDirection, cfg.enabled ? state.nightFactor : 0.0f);
    ubo.moonColor_lampFactor = glm::vec4(state.moonColor, cfg.enabled ? (state.oilLampFactor * flicker) : 0.0f);
    return ubo;
}

} // namespace RealityTransformer
