#version 460 core

#define RT_USE_CAMERA_UBO
#define RT_USE_SOLAR_UBO
#include "../common/gpu_structs.glsl"

in vec2 vUV;

uniform vec4 u_SkyZenithIntensity;
uniform vec4 u_SkyHorizonType; // .w == 1.0 -> SolidColor, else ProceduralSky
uniform vec4 u_GroundColor;

layout(location = 0) out vec4 FragColor;
layout(location = 1) out float OutRayDist;

// Stable 3D-direction subtropical starfield over the Sindh night sky (zero camera-rotation shimmer)
float EvalNightStarfield(vec3 dir, float nightFactor) {
    if (nightFactor <= 0.01 || dir.y <= 0.03) {
        return 0.0;
    }
    vec3 p = normalize(dir) * 210.0;
    vec3 cell = floor(p);
    vec3 fracP = fract(p) - 0.5;
    float h = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    if (h < 0.986) {
        return 0.0;
    }
    float dist = length(fracP);
    float star = smoothstep(0.34, 0.04, dist) * smoothstep(0.986, 0.9995, h);
    float horizonFade = smoothstep(0.03, 0.28, dir.y);
    return star * horizonFade * nightFactor * 1.65;
}

vec3 EvalMoonDiskAndHalo(vec3 dir, vec3 moonDir, vec3 moonCol, float nightFactor) {
    if (nightFactor <= 0.01) {
        return vec3(0.0);
    }
    float cosM = max(dot(dir, moonDir), 0.0);
    // Crisp ~0.68 deg lunar disk with subtle procedural lunar Maria contrast + soft silver atmospheric halo
    float disk = smoothstep(0.99972, 0.99984, cosM);
    float maria = 0.84 + 0.16 * sin(dir.x * 180.0 + dir.y * 140.0) * cos(dir.z * 165.0);
    vec3 glow = moonCol * (pow(cosM, 28.0) * 0.26 + pow(cosM, 6.0) * 0.08);
    return (moonCol * disk * maria * 3.4 + glow) * nightFactor;
}

void main() {
    OutRayDist = 1e6;

    vec2 ndc = vUV * 2.0 - 1.0;
    vec4 viewPos = u_Camera.invProjection * vec4(ndc, 1.0, 1.0);
    vec3 rayView = normalize(viewPos.xyz / max(abs(viewPos.w), 1e-6));
    vec3 rayDir = normalize((u_Camera.invView * vec4(rayView, 0.0)).xyz);

    float intensity = max(u_SkyZenithIntensity.a, 0.0);
    vec3 sky;
    if (u_SkyHorizonType.a > 0.5) {
        sky = u_SkyHorizonType.rgb * intensity;
    } else if (rayDir.y >= 0.0) {
        float t = pow(clamp(rayDir.y, 0.0, 1.0), 0.55);
        sky = mix(u_SkyHorizonType.rgb, u_SkyZenithIntensity.rgb, t) * intensity;

        if (u_Solar.waterParams.w > 0.5) {
            float nightFactor = clamp(u_Solar.moonDir_nightFactor.w, 0.0, 1.0);
            float dayVis = 1.0 - nightFactor;
            float dustBand = exp(-rayDir.y * 5.5);
            sky = mix(sky, u_Solar.hazeColor_density.rgb * intensity, dustBand * (0.48 * dayVis + 0.22 * nightFactor));

            if (u_Solar.sunColor_elevation.w > -0.06 && dayVis > 0.01) {
                vec3 sunDir = normalize(u_Solar.sunDir_intensity.xyz);
                float cosTheta = max(dot(rayDir, sunDir), 0.0);
                sky += u_Solar.sunColor_elevation.rgb * pow(cosTheta, 12.0) * 0.30 * u_Solar.sunDir_intensity.w * 0.25 * dayVis;
                sky += u_Solar.sunColor_elevation.rgb * smoothstep(0.99945, 0.99985, cosTheta) * u_Solar.sunDir_intensity.w * 4.5 * dayVis;
            }

            vec3 moonDir = normalize(u_Solar.moonDir_nightFactor.xyz);
            sky += EvalMoonDiskAndHalo(rayDir, moonDir, u_Solar.moonColor_lampFactor.rgb, nightFactor);
            float stars = EvalNightStarfield(rayDir, nightFactor) * (1.0 - smoothstep(0.996, 0.9996, max(dot(rayDir, moonDir), 0.0)));
            sky += vec3(0.84, 0.90, 1.00) * stars;
        }
    } else {
        float t = clamp(-rayDir.y * 2.5, 0.0, 1.0);
        sky = mix(u_SkyHorizonType.rgb, u_GroundColor.rgb, t) * intensity;
    }

    FragColor = vec4(max(sky, vec3(0.0)), 1.0);
}
