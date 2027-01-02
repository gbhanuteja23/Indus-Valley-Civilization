#version 460 core

#define RT_USE_CAMERA_UBO
#include "../common/gpu_structs.glsl"

in vec2 vUV;

uniform sampler2D u_ColorTex;
uniform sampler2D u_RayDistTex;
uniform vec4 u_ViewportDims; // .xy = width,height, .zw = 1/width, 1/height

layout(location = 0) out vec4 FragColor;
layout(location = 1) out float OutRayDist;

vec3 ReconstructViewPos(vec2 uv, float rayDist) {
    vec2 ndc = uv * 2.0 - 1.0;
    vec4 vp = u_Camera.invProjection * vec4(ndc, -1.0, 1.0);
    vp /= max(abs(vp.w), 1e-6);
    vec3 rayDirView = normalize(vp.xyz);
    // World ray length equals view-space ray length because u_Camera.view is rigid orthonormal
    return rayDirView * rayDist;
}

void main() {
    vec4 baseColor = texture(u_ColorTex, vUV);
    float centerDist = texture(u_RayDistTex, vUV).r;
    OutRayDist = centerDist;

    // Leave background sky untouched
    if (centerDist > 9.0e5 || centerDist <= 1e-4) {
        FragColor = baseColor;
        return;
    }

    vec3 P = ReconstructViewPos(vUV, centerDist);
    vec3 dPdx = dFdx(P);
    vec3 dPdy = dFdy(P);
    vec3 N = cross(dPdx, dPdy);
    float nLenSq = dot(N, N);
    if (nLenSq < 1e-12) {
        FragColor = baseColor;
        return;
    }
    N *= inversesqrt(nLenSq);
    if (dot(N, -P) < 0.0) {
        N = -N;
    }

    // Build view-space tangent basis + per-pixel interleaved gradient noise rotation
    vec3 upRef = (abs(N.z) < 0.92) ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 T = normalize(cross(upRef, N));
    vec3 B = cross(N, T);

    float ign = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float rotBase = ign * 6.2831853;

    float radius = clamp(0.045 * centerDist, 0.22, 1.15);
    float bias = clamp(0.004 * centerDist, 0.015, 0.06);
    float occ = 0.0;

    for (int i = 0; i < 8; ++i) {
        float fi = (float(i) + 0.5) / 8.0;
        float ang = rotBase + float(i) * 2.3999632; // Golden angle
        float r = radius * sqrt(fi);
        float h = sqrt(max(0.06, 1.0 - fi * 0.88));
        vec3 offsetView = (T * cos(ang) + B * sin(ang)) * (r * 0.78) + N * (r * h * 0.55);
        vec3 sampleP = P + offsetView;

        vec4 clip = u_Camera.projection * vec4(sampleP, 1.0);
        if (clip.w <= 1e-4) {
            continue;
        }
        vec2 sUV = (clip.xy / clip.w) * 0.5 + 0.5;
        if (sUV.x < 0.001 || sUV.x > 0.999 || sUV.y < 0.001 || sUV.y > 0.999) {
            continue;
        }

        float hitDist = texture(u_RayDistTex, sUV).r;
        if (hitDist > 9.0e5) {
            continue;
        }
        vec3 hitP = ReconstructViewPos(sUV, hitDist);
        // In OpenGL view space, camera looks down -Z, so closer geometry has LARGER (less negative) Z
        float dz = hitP.z - sampleP.z;
        if (dz > bias) {
            float rangeCheck = smoothstep(0.0, 1.0, radius / max(abs(P.z - hitP.z), 1e-3));
            occ += rangeCheck;
        }
    }

    float ao = 1.0 - clamp(occ / 8.0, 0.0, 1.0);
    ao = pow(ao, 1.25);
    // Ground corners, staircase risers, pier plinths, doorways, and character feet without crushing sunlit surfaces
    float shade = mix(0.50, 1.0, ao);
    FragColor = vec4(baseColor.rgb * shade, baseColor.a);
}
