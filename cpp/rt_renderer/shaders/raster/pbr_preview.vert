#version 460 core

#define RT_USE_CAMERA_UBO
#define RT_USE_RASTER_OBJECT_UBO
#define RT_USE_SOLAR_UBO
#define RT_USE_INSTANCE_SSBO
#include "../common/gpu_structs.glsl"

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexUV;

uniform int u_UseInstancing;
uniform int u_InstanceBaseOffset;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vTexUV;
flat out uint vObjectFlags;

void main() {
    mat4 modelMat = u_Object.model;
    mat4 normMat = u_Object.normalMatrix;
    uint flags = u_Object.objectMeta.z;

    if (u_UseInstancing != 0) {
        int idx = u_InstanceBaseOffset + gl_InstanceID;
        modelMat = instances[idx].model;
        normMat = instances[idx].normalMatrix;
        flags = instances[idx].objectMeta.z;
    }

    vec3 localPos = aPos;
    vec3 localNrm = aNormal;

    // Gentle animated flame flicker for dusk/night Harappan oil-lamp wicks
    if ((flags & RT_MAT_FLAG_NIGHT_EMISSIVE) != 0u) {
        float t = u_Solar.waterAbsorption_time.w;
        float seed = modelMat[3].x * 1.7 + modelMat[3].z * 2.3;
        float tipWeight = clamp(aPos.z * 3.5 + 0.35, 0.0, 1.0);
        localPos.x += sin(t * 9.5 + seed) * 0.008 * tipWeight;
        localPos.y += cos(t * 7.8 - seed * 1.3) * 0.008 * tipWeight;
        localPos.z *= 0.92 + 0.14 * sin(t * 11.2 + seed * 0.7);
    }

    vec4 worldPos = modelMat * vec4(localPos, 1.0);

    // Subtle Sindh river-breeze leaf rustle on alpha-cutout Pipal & Neem foliage cards
    if ((flags & RT_MAT_FLAG_ALPHA_CUTOUT) != 0u) {
        float t = u_Solar.waterAbsorption_time.w;
        float tip = clamp(aTexUV.y, 0.0, 1.0);
        float sway = sin(t * 2.1 + worldPos.x * 0.45 + worldPos.z * 0.37) * 0.055 * tip;
        float flutter = cos(t * 4.3 + worldPos.x * 1.1 - worldPos.z * 0.9) * 0.022 * tip;
        worldPos.x += sway;
        worldPos.z += flutter;
        worldPos.y += sway * 0.25;
    }

    vWorldPos = worldPos.xyz;
    vWorldNormal = normalize(mat3(normMat) * localNrm);
    vTexUV = aTexUV;
    vObjectFlags = flags;
    gl_Position = u_Camera.projection * u_Camera.view * worldPos;
}
