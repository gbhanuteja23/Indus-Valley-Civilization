#version 460 core

#define RT_USE_CAMERA_UBO
#define RT_USE_RASTER_OBJECT_UBO
#define RT_USE_SOLAR_UBO
#include "../common/gpu_structs.glsl"

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vTexUV;
flat in uint vObjectFlags;

uniform vec4 u_SkyZenithIntensity;
uniform vec4 u_SkyHorizonType;
uniform vec4 u_GroundColor;
uniform vec4 u_KeyLightPosInt;
uniform vec4 u_KeyLightColor;
uniform vec4 u_ViewportDims;      // .xy = width,height, .zw = 1/width, 1/height
uniform vec4 u_WaterTintDensity;  // .rgb = shallow water tint, .w = absorption density
uniform sampler2D u_SceneColorTex;
uniform sampler2D u_SceneRayDistTex;

layout(location = 0) out vec4 FragColor;
layout(location = 1) out float OutRayDist;

const float PI = 3.14159265359;

// Multi-directional capillary micro-ripple height & gradient for the sheltered Great Bath basin
vec3 SynthesizeGreatBathRippleNormal(vec2 xz, float timeSec, float amp) {
    vec2 k1 = vec2(3.4, 1.9);
    vec2 k2 = vec2(-2.3, 4.1);
    vec2 k3 = vec2(5.7, -3.2);
    vec2 k4 = vec2(-6.8, -4.9);

    float p1 = dot(xz, k1) - timeSec * 1.65;
    float p2 = dot(xz, k2) + timeSec * 1.35;
    float p3 = dot(xz, k3) - timeSec * 2.40;
    float p4 = dot(xz, k4) + timeSec * 2.95;

    vec2 grad =
        k1 * cos(p1) * 0.42 +
        k2 * cos(p2) * 0.34 +
        k3 * cos(p3) * 0.16 +
        k4 * cos(p4) * 0.08;

    return normalize(vec3(-grad.x * amp, 1.0, -grad.y * amp));
}

float FresnelDielectricSchlick(float cosTheta, float ior) {
    float r0 = (1.0 - ior) / (1.0 + ior);
    r0 = r0 * r0;
    float x = clamp(1.0 - cosTheta, 0.0, 1.0);
    float x2 = x * x;
    return r0 + (1.0 - r0) * (x2 * x2 * x);
}

vec3 SampleSkyReflection(vec3 dir, vec3 worldPos) {
    float intensity = max(u_SkyZenithIntensity.a, 0.25);
    vec3 sky;
    if (dir.y >= 0.0) {
        float t = pow(clamp(dir.y, 0.0, 1.0), 0.55);
        sky = mix(u_SkyHorizonType.rgb, u_SkyZenithIntensity.rgb, t) * intensity;
    } else {
        sky = mix(u_SkyHorizonType.rgb, u_GroundColor.rgb, clamp(-dir.y * 2.0, 0.0, 1.0)) * intensity;
    }
    if (u_Solar.waterParams.w > 0.5) {
        float nightFactor = clamp(u_Solar.moonDir_nightFactor.w, 0.0, 1.0);
        float dayVis = 1.0 - nightFactor;
        if (u_Solar.sunColor_elevation.w > -0.06 && dayVis > 0.01) {
            vec3 sunDir = normalize(u_Solar.sunDir_intensity.xyz);
            float sunCos = max(dot(dir, sunDir), 0.0);
            sky += u_Solar.sunColor_elevation.rgb * pow(sunCos, 180.0) * u_Solar.sunDir_intensity.w * 2.2 * dayVis;
            sky += u_Solar.hazeColor_density.rgb * pow(sunCos, 8.0) * 0.22 * dayVis;
        }
        if (nightFactor > 0.01) {
            vec3 moonDir = normalize(u_Solar.moonDir_nightFactor.xyz);
            float moonCos = max(dot(dir, moonDir), 0.0);
            float moonDisk = smoothstep(0.99945, 0.99982, moonCos);
            sky += u_Solar.moonColor_lampFactor.rgb * (moonDisk * 3.8 + pow(moonCos, 110.0) * 1.45 + pow(moonCos, 14.0) * 0.28) * nightFactor;
        }
        // Subtle warm colonnade brick & dusk oil-lamp reflection around the Great Bath tank rim
        if (abs(worldPos.x - (-118.0)) < 9.0 && abs(worldPos.z - (-46.0)) < 14.0) {
            float galleryMask = smoothstep(0.55, 0.08, max(dir.y, 0.0));
            vec3 colonnadeRefl = vec3(0.42, 0.22, 0.14) * max(u_Solar.sunDir_intensity.w * 0.18, 0.08);
            colonnadeRefl += vec3(1.0, 0.54, 0.18) * u_Solar.moonColor_lampFactor.w * 0.55;
            sky = mix(sky, colonnadeRefl, galleryMask * 0.42);
        }
    }
    return sky;
}

void main() {
    float keep = float((u_Object.objectMeta.x ^ vObjectFlags) & 1u) * 0.0;

    vec3 camToWater = vWorldPos - u_Camera.position_fov.xyz;
    float waterRayDist = length(camToWater);
    OutRayDist = waterRayDist;
    vec3 V = (waterRayDist > 1e-5) ? (-camToWater / waterRayDist) : vec3(0.0, 1.0, 0.0);

    float timeSec = u_Solar.waterAbsorption_time.w;
    float rippleAmp = max(u_Solar.waterParams.y, 0.015);
    float waterIOR = max(u_Solar.waterParams.z, 1.333);
    float siltTurbidity = clamp(u_Solar.waterParams.x, 0.05, 0.95);

    vec3 N = SynthesizeGreatBathRippleNormal(vWorldPos.xz, timeSec, rippleAmp);
    if (dot(N, V) < 0.0) {
        N = normalize(vec3(N.x, abs(N.y), N.z));
    }

    vec2 screenUV = gl_FragCoord.xy * u_ViewportDims.zw;
    float rawBgDist = texture(u_SceneRayDistTex, screenUV).r;
    float prelimColumn = clamp(rawBgDist - waterRayDist, 0.0, 8.0);

    // Refract screen-space lookup over submerged brick staircase treads (guarded against above-water edge bleeding)
    vec2 refractOffset = N.xz * min(0.018 * prelimColumn, 0.022);
    vec2 refrUV = clamp(screenUV + refractOffset, vec2(0.001), vec2(0.999));
    float refrBgDist = texture(u_SceneRayDistTex, refrUV).r;
    if (refrBgDist < waterRayDist) {
        refrUV = screenUV;
        refrBgDist = rawBgDist;
    }

    float waterPath = clamp(refrBgDist - waterRayDist, 0.02, 12.0);
    float verticalDepthEst = waterPath * max(abs(V.y), 0.25);

    vec3 submergedBrick = texture(u_SceneColorTex, refrUV).rgb;

    // Subtle shallow-water solar caustic shimmer across submerged Harappan brick steps
    vec3 Lsun = (u_Solar.waterParams.w > 0.5)
        ? normalize(u_Solar.sunDir_intensity.xyz)
        : normalize(u_KeyLightPosInt.xyz - vWorldPos);
    vec3 sunLightRad = (u_Solar.waterParams.w > 0.5)
        ? (u_Solar.sunColor_elevation.rgb * u_Solar.sunDir_intensity.w)
        : (u_KeyLightColor.rgb * 1.5);

    float causticWave = 0.5 + 0.5 * sin(vWorldPos.x * 7.5 + timeSec * 2.1) * cos(vWorldPos.z * 6.8 - timeSec * 1.8);
    float shallowFade = exp(-verticalDepthEst * 1.15) * smoothstep(0.02, 0.25, verticalDepthEst);
    submergedBrick *= (1.0 + 0.22 * causticWave * shallowFade * max(Lsun.y, 0.0));

    // Beer-Lambert wavelength absorption + suspended mineral/alluvial silt in-scattering
    float densityScale = max(u_WaterTintDensity.w, 0.45);
    vec3 sigmaA = max(u_Solar.waterAbsorption_time.rgb, vec3(0.42, 0.15, 0.12)) * densityScale;
    vec3 transmittance = exp(-sigmaA * waterPath);

    vec3 siltScatterTint = mix(vec3(0.11, 0.30, 0.29), vec3(0.32, 0.35, 0.26), siltTurbidity);
    vec3 inScatter = siltScatterTint * (sunLightRad * 0.22 + u_SkyHorizonType.rgb * 0.28) *
                     (1.0 - exp(-waterPath * (0.45 + 1.35 * siltTurbidity)));

    vec3 underwaterRad = submergedBrick * transmittance + inScatter;

    // Schlick Fresnel reflection + crisp solar GGX micro-glint + shoreline masonry meniscus foam/wetness
    float NdotV = clamp(dot(N, V), 0.001, 1.0);
    float Fr = FresnelDielectricSchlick(NdotV, waterIOR);
    vec3 reflDir = reflect(-V, N);
    vec3 reflRad = SampleSkyReflection(reflDir, vWorldPos);

    vec3 H = normalize(V + Lsun);
    float NdotH = max(dot(N, H), 0.0);
    float alpha = 0.032;
    float a2 = alpha * alpha;
    float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
    float D = a2 / max(PI * denom * denom, 1e-6);
    vec3 sunGlint = sunLightRad * D * Fr * 0.18 * max(dot(N, Lsun), 0.0);

    vec3 waterColor = mix(underwaterRad, reflRad, clamp(Fr, 0.02, 0.96)) + sunGlint;

    // Shallow brick-edge contact rim (< 6 cm depth on staircase treads)
    float edgeHighlight = 1.0 - smoothstep(0.0, 0.06, verticalDepthEst);
    waterColor = mix(waterColor, submergedBrick * 0.92 + reflRad * 0.08, edgeHighlight * 0.45);

    // Dust-haze aerial perspective
    if (u_Solar.waterParams.w > 0.5 && u_Solar.hazeColor_density.w > 0.0) {
        float fogFactor = 1.0 - exp(-u_Solar.hazeColor_density.w * waterRayDist * 0.75);
        waterColor = mix(waterColor, u_Solar.hazeColor_density.rgb, clamp(fogFactor, 0.0, 0.90));
    }

    FragColor = vec4(max(waterColor + vec3(keep), vec3(0.0)), 1.0);
}
