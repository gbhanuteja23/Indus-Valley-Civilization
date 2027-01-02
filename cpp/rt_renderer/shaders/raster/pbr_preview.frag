#version 460 core

#define RT_USE_CAMERA_UBO
#define RT_USE_RASTER_OBJECT_UBO
#define RT_USE_SOLAR_UBO
#include "../common/gpu_structs.glsl"

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vTexUV;
flat in uint vObjectFlags;

uniform vec4 u_AlbedoRoughness;   // .rgb = albedo, .a = roughness
uniform vec4 u_EmissionStrength;  // .rgb = emissionColor, .a = emissionStrength
uniform vec4 u_PBRParams;         // .x = metallic, .y = ior, .z = transmission, .w = hasAlbedoTex
uniform vec4 u_TexMapFlags;       // .x = hasNormalTex, .y = hasRoughnessTex
uniform vec4 u_SkyZenithIntensity;
uniform vec4 u_SkyHorizonType;    // .w = envType (0 = sky, 1 = solid)
uniform vec4 u_GroundColor;
uniform vec4 u_KeyLightPosInt;    // .xyz = lightPos, .w = intensity
uniform vec4 u_KeyLightColor;     // .rgb = color
uniform sampler2D u_AlbedoTex;
uniform sampler2D u_NormalTex;
uniform sampler2D u_RoughnessTex;

layout(location = 0) out vec4 FragColor;
layout(location = 1) out float OutRayDist;

const float PI = 3.14159265359;

float DistributionGGX(float NdotH, float alpha) {
    float a2 = alpha * alpha;
    float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / max(PI * d * d, 1e-6);
}

float GeometrySchlickGGX(float NdotV, float k) {
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-6);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    float x = clamp(1.0 - cosTheta, 0.0, 1.0);
    float x2 = x * x;
    return F0 + (1.0 - F0) * (x2 * x2 * x);
}

// Oren-Nayar high-roughness diffuse lobe for kiln-fired Harappan brick & alluvial mud plaster
vec3 EvalOrenNayarDiffuse(vec3 albedo, float roughness, vec3 N, vec3 V, vec3 L) {
    float NdotL = clamp(dot(N, L), 0.0, 1.0);
    float NdotV = clamp(dot(N, V), 0.0, 1.0);
    float sigma = roughness * (PI * 0.5);
    float sigma2 = sigma * sigma;
    float A = 1.0 - 0.5 * (sigma2 / (sigma2 + 0.33));
    float B = 0.45 * (sigma2 / (sigma2 + 0.09));

    float sinThetaI = sqrt(max(0.0, 1.0 - NdotL * NdotL));
    float sinThetaO = sqrt(max(0.0, 1.0 - NdotV * NdotV));
    float cosPhiDiff = 0.0;
    if (sinThetaI > 1e-4 && sinThetaO > 1e-4) {
        vec3 lProj = normalize(L - N * NdotL);
        vec3 vProj = normalize(V - N * NdotV);
        cosPhiDiff = max(0.0, dot(lProj, vProj));
    }
    float maxCos = max(max(NdotL, NdotV), 1e-4);
    return (albedo / PI) * (A + B * cosPhiDiff * (sinThetaI * sinThetaO / maxCos));
}

vec3 PerturbNormalCotangent(vec3 N, vec3 worldPos, vec2 uv, vec3 mapN) {
    vec3 dp1 = dFdx(worldPos);
    vec3 dp2 = dFdy(worldPos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);

    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;

    float invmax = inversesqrt(max(dot(T, T), dot(B, B)));
    if (!isnan(invmax) && !isinf(invmax) && invmax < 1e6) {
        mat3 TBN = mat3(T * invmax, B * invmax, N);
        return normalize(TBN * mapN);
    }
    return N;
}

vec3 EvalDirectLight(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness, float metallic, vec3 F0) {
    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 1e-4);
    if (NdotL <= 0.0) {
        return vec3(0.0);
    }
    vec3 H = normalize(V + L);
    float NdotH = max(dot(N, H), 0.0);
    float VdotH = max(dot(V, H), 0.0);

    float alpha = max(roughness * roughness, 0.002);
    float D = DistributionGGX(NdotH, alpha);
    float k = (roughness + 1.0) * (roughness + 1.0) * 0.125;
    float G = GeometrySchlickGGX(NdotV, k) * GeometrySchlickGGX(NdotL, k);
    vec3 F = FresnelSchlick(VdotH, F0);

    vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 1e-5);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    vec3 diff = kD * EvalOrenNayarDiffuse(albedo, roughness, N, V, L);
    return (diff + spec) * radiance * NdotL;
}

void main() {
    float metaKeep = float((u_Object.objectMeta.x ^ vObjectFlags) & 1u) * 0.0;

    vec3 camToPos = vWorldPos - u_Camera.position_fov.xyz;
    float rayDist = length(camToPos);
    OutRayDist = rayDist;

    vec3 N = normalize(vWorldNormal);
    if (!gl_FrontFacing) {
        N = -N;
    }
    vec3 V = (rayDist > 1e-5) ? (-camToPos / rayDist) : vec3(0.0, 1.0, 0.0);

    bool isAlphaCutout = (vObjectFlags & RT_MAT_FLAG_ALPHA_CUTOUT) != 0u;
    bool isNightEmissive = (vObjectFlags & RT_MAT_FLAG_NIGHT_EMISSIVE) != 0u;

    // Extinguish & hide oil-lamp flames cleanly during bright daytime (when solar atmosphere is active)
    if (isNightEmissive && u_Solar.waterParams.w > 0.5 && u_Solar.moonColor_lampFactor.w < 0.025) {
        discard;
    }

    vec3 albedo = u_AlbedoRoughness.rgb;
    if (u_PBRParams.w > 0.5) {
        vec4 texRGBA = texture(u_AlbedoTex, vTexUV);
        if (isAlphaCutout && texRGBA.a < 0.42) {
            discard;
        }
        albedo *= texRGBA.rgb;
    }
    float roughness = clamp(u_AlbedoRoughness.a, 0.04, 1.0);
    if (u_TexMapFlags.y > 0.5) {
        float texR = texture(u_RoughnessTex, vTexUV).g;
        roughness = clamp(mix(roughness, texR, 0.85), 0.04, 1.0);
    }
    if (u_TexMapFlags.x > 0.5) {
        vec3 mapN = texture(u_NormalTex, vTexUV).xyz * 2.0 - 1.0;
        N = PerturbNormalCotangent(N, vWorldPos, vTexUV, mapN);
    }

    // World-Y Waterline Capillary Wetness Darkening inside the Great Bath sunken tank (waterline Y = 7.07 m)
    if (u_Solar.waterParams.w > 0.5 &&
        abs(vWorldPos.x - (-118.0)) < 4.18 &&
        abs(vWorldPos.z - (-46.0)) < 6.68 &&
        vWorldPos.y < 7.50) {
        float wetness = 1.0 - smoothstep(7.06, 7.48, vWorldPos.y);
        albedo *= mix(1.0, 0.60, wetness);
        roughness = mix(roughness, 0.22, wetness);
    }

    float metallic = clamp(u_PBRParams.x, 0.0, 1.0);
    float ior = max(u_PBRParams.y, 1.01);
    float transmission = clamp(u_PBRParams.z, 0.0, 1.0);

    float f0Diel = (1.0 - ior) / (1.0 + ior);
    vec3 F0 = mix(vec3(f0Diel * f0Diel), albedo, metallic);

    vec3 color = vec3(0.0);
    if (u_Solar.waterParams.w > 0.5) {
        // 27.32°N Mohenjo-daro directional sun + sky bounce fill
        vec3 Lsun = normalize(u_Solar.sunDir_intensity.xyz);
        vec3 sunRad = u_Solar.sunColor_elevation.rgb * u_Solar.sunDir_intensity.w;
        color += EvalDirectLight(N, V, Lsun, sunRad, albedo, roughness, metallic, F0);
        if (isAlphaCutout) {
            // Warm botanical subsurface backlit leaf translucency so sunlit Pipal/Neem canopies glow naturally
            float backLit = max(dot(-N, Lsun), 0.0) * 0.34 + pow(max(dot(V, -Lsun), 0.0), 3.0) * 0.28;
            color += albedo * vec3(1.12, 1.18, 0.72) * sunRad * (backLit * 0.24);
        }

        vec3 Lbounce = normalize(vec3(-Lsun.x, 0.45, -Lsun.z));
        vec3 bounceRad = mix(u_GroundColor.rgb, u_SkyHorizonType.rgb, 0.55) * max(u_Solar.sunDir_intensity.w * 0.24, 0.34);
        color += EvalDirectLight(N, V, Lbounce, bounceRad, albedo, roughness, metallic, F0);

        // 12 Dusk & Night Physical Harappan Hanging & Pedestal Terracotta Oil Lamps (~2200 K warm amber pools)
        float lampStrength = u_Solar.moonColor_lampFactor.w;
        if (lampStrength > 0.01) {
            const vec3 kLampPositions[12] = vec3[12](
                vec3(-124.3, 9.80, -53.4), // 0: Great Bath NW hanging colonnade lamp
                vec3(-111.7, 9.80, -53.4), // 1: Great Bath NE hanging colonnade lamp
                vec3(-124.3, 9.80, -46.0), // 2: Great Bath W mid-verandah hanging lamp
                vec3(-111.7, 9.80, -46.0), // 3: Great Bath E mid-verandah hanging lamp
                vec3(-124.3, 9.80, -38.6), // 4: Great Bath SW hanging colonnade lamp
                vec3(-111.7, 9.80, -38.6), // 5: Great Bath SE hanging colonnade lamp
                vec3( -64.8, 9.72,  -9.8), // 6: Citadel East Gate North bastion pedestal lamp
                vec3( -64.8, 9.72,  +9.8), // 7: Citadel East Gate South bastion pedestal lamp
                vec3( -22.2, 2.02,  -4.8), // 8: Citadel Ramp Foot North plaza pedestal lamp
                vec3( -22.2, 2.02,  +4.8), // 9: Citadel Ramp Foot South plaza pedestal lamp
                vec3(  41.6, 2.05,  -4.8), // 10: First Street x Central Ave NW market pedestal lamp
                vec3(  50.4, 2.05,  +4.8)  // 11: First Street x Central Ave SE market pedestal lamp
            );
            const vec3 kLampColor = vec3(1.00, 0.56, 0.20);
            for (int li = 0; li < 12; ++li) {
                vec3 toLamp = kLampPositions[li] - vWorldPos;
                float d2 = dot(toLamp, toLamp);
                if (d2 < 784.0) { // 28 m cull radius
                    vec3 Llamp = toLamp * inversesqrt(max(d2, 0.28));
                    float atten = (24.0 * lampStrength) / (1.0 + 0.12 * d2 + 0.0028 * d2 * d2);
                    color += EvalDirectLight(N, V, Llamp, kLampColor * atten, albedo, roughness, metallic, F0);
                }
            }
        }
    } else {
        // Legacy studio key + fill light for CornellBox / PBRShowcase
        vec3 toLight = u_KeyLightPosInt.xyz - vWorldPos;
        float distSq = max(dot(toLight, toLight), 0.25);
        vec3 Lkey = normalize(toLight);
        vec3 keyRad = u_KeyLightColor.rgb * (u_KeyLightPosInt.w / (1.0 + 0.12 * distSq));

        vec3 Lfill = normalize(vec3(0.45, 0.80, 0.40));
        vec3 fillRad = mix(u_SkyHorizonType.rgb, u_SkyZenithIntensity.rgb, 0.5) * max(u_SkyZenithIntensity.a, 0.35) * 0.85;

        color += EvalDirectLight(N, V, Lkey, keyRad, albedo, roughness, metallic, F0);
        color += EvalDirectLight(N, V, Lfill, fillRad, albedo, roughness, metallic, F0);
    }

    // Hemisphere sky-ground ambient + warm courtyard brick bounce approximation
    float hemi = clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 skyAmb = mix(u_GroundColor.rgb, mix(u_SkyHorizonType.rgb, u_SkyZenithIntensity.rgb, 0.45), hemi);
    float envInt = max(u_SkyZenithIntensity.a, 0.25);
    vec3 F_amb = FresnelSchlick(max(dot(N, V), 0.0), F0);
    vec3 kD_amb = (vec3(1.0) - F_amb) * (1.0 - metallic);
    color += (kD_amb * albedo * 0.38 + F_amb * 0.22 * (1.0 - 0.6 * roughness)) * skyAmb * envInt;

    if (transmission > 0.05) {
        float rim = pow(1.0 - max(dot(N, V), 0.0), 2.2);
        color = mix(color, color * 0.45 + albedo * (0.35 + 0.9 * rim), transmission * 0.75);
    }

    float emissiveScale = (isNightEmissive && u_Solar.waterParams.w > 0.5) ? u_Solar.moonColor_lampFactor.w : 1.0;
    color += u_EmissionStrength.rgb * (u_EmissionStrength.a * emissiveScale);

    // Warm suspended Sindh alluvial dust-haze aerial perspective when solar atmosphere is active
    if (u_Solar.waterParams.w > 0.5 && u_Solar.hazeColor_density.w > 0.0) {
        float heightAtten = exp(-max(vWorldPos.y, 0.0) * 0.035);
        float opticalDepth = u_Solar.hazeColor_density.w * rayDist * (0.45 + 0.55 * heightAtten);
        float fogFactor = 1.0 - exp(-opticalDepth);
        vec3 viewDir = -V;
        float sunForward = pow(max(dot(viewDir, normalize(u_Solar.sunDir_intensity.xyz)), 0.0), 6.0);
        vec3 dustInscatter = mix(u_Solar.hazeColor_density.rgb, u_Solar.sunColor_elevation.rgb * 1.15, sunForward * 0.35);
        color = mix(color, dustInscatter, clamp(fogFactor, 0.0, 0.92));
    }

    color += vec3(metaKeep);
    FragColor = vec4(max(color, vec3(0.0)), 1.0);
}
