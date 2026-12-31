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
            vec3 sunDir = normalize(u_Solar.sunDir_intensity.xyz);
            float cosTheta = max(dot(rayDir, sunDir), 0.0);
            // Warm Sindh alluvial dust-haze horizon band & Mie forward-scatter solar aureole
            float dustBand = exp(-rayDir.y * 5.5);
            sky = mix(sky, u_Solar.hazeColor_density.rgb * intensity, dustBand * 0.52);
            sky += u_Solar.sunColor_elevation.rgb * pow(cosTheta, 12.0) * 0.30 * u_Solar.sunDir_intensity.w * 0.25;
            sky += u_Solar.sunColor_elevation.rgb * smoothstep(0.99945, 0.99985, cosTheta) * u_Solar.sunDir_intensity.w * 4.5;
        }
    } else {
        float t = clamp(-rayDir.y * 2.5, 0.0, 1.0);
        sky = mix(u_SkyHorizonType.rgb, u_GroundColor.rgb, t) * intensity;
    }

    FragColor = vec4(max(sky, vec3(0.0)), 1.0);
}
