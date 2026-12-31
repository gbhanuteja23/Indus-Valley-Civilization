#version 460 core

#define RT_USE_CAMERA_UBO
#define RT_USE_RASTER_OBJECT_UBO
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

    vec4 worldPos = modelMat * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vWorldNormal = normalize(mat3(normMat) * aNormal);
    vTexUV = aTexUV;
    vObjectFlags = flags;
    gl_Position = u_Camera.projection * u_Camera.view * worldPos;
}
