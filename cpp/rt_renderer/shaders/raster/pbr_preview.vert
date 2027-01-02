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

// Rotate local point & normal around +X axis centered at `pivot` (right-handed: +angle swings downward limb forward +Y!)
void RotateAroundX(inout vec3 p, inout vec3 n, vec3 pivot, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    vec3 d = p - pivot;
    p = pivot + vec3(d.x, d.y * c - d.z * s, d.y * s + d.z * c);
    n = vec3(n.x, n.y * c - n.z * s, n.y * s + n.z * c);
}

// Rotate local point & normal around +Z (vertical up in Blender mesh space) for subtle torso counter-twist
void RotateAroundZ(inout vec3 p, inout vec3 n, float angle) {
    float c = cos(angle);
    float s = sin(angle);
    p = vec3(p.x * c - p.y * s, p.x * s + p.y * c, p.z);
    n = vec3(n.x * c - n.y * s, n.x * s + n.y * c, n.z);
}

void ApplyHumanoidSkeletalRig(inout vec3 p, inout vec3 n, vec4 anim, float timeSec) {
    float ph = anim.x;
    float spd = clamp(anim.y, 0.0, 1.6);
    float strideAmt = min(spd, 1.35);
    float jogFactor = clamp((spd - 1.0) * 1.6, 0.0, 1.0);
    float idleWeight = 1.0 - clamp(spd * 2.2, 0.0, 1.0);
    float breath = sin(timeSec * 2.15 + anim.w * 1.7) * idleWeight;

    vec3 restP = p;
    vec3 restN = n;

    // 1. Articulated Left & Right Legs + Knees + Flowing Lower Dhoti Cloth Hem (Z < 0.84 m, keeping upper shawl hem seamless!)
    float legRegion = (1.0 - smoothstep(0.60, 0.82, restP.z)) * (1.0 - smoothstep(0.195, 0.225, abs(restP.x)));
    if (legRegion > 0.001) {
        float hipSwingAmp = (0.48 + 0.24 * jogFactor) * strideAmt;
        float kneeFlexAmp = (0.66 + 0.34 * jogFactor) * strideAmt;

        // Left leg (-X) & Right leg (+X) in opposite gait phase
        float hipAngL  =  sin(ph) * hipSwingAmp;
        float hipAngR  = -sin(ph) * hipSwingAmp;
        float kneeAngL = -max(0.0, -cos(ph)) * kneeFlexAmp;
        float kneeAngR = -max(0.0,  cos(ph)) * kneeFlexAmp;

        float shinW = 1.0 - smoothstep(0.41, 0.55, restP.z);

        // Compute Left-leg skinned pose
        vec3 pL = restP;
        vec3 nL = restN;
        if (shinW > 0.001) {
            RotateAroundX(pL, nL, vec3(-0.098, 0.0, 0.48), kneeAngL * shinW);
        }
        RotateAroundX(pL, nL, vec3(-0.098, 0.0, 0.88), hipAngL);

        // Compute Right-leg skinned pose
        vec3 pR = restP;
        vec3 nR = restN;
        if (shinW > 0.001) {
            RotateAroundX(pR, nR, vec3(+0.098, 0.0, 0.48), kneeAngR * shinW);
        }
        RotateAroundX(pR, nR, vec3(+0.098, 0.0, 0.88), hipAngR);

        // Smooth cloth blend across dhoti center seam so pleated skirt stretches naturally without tearing
        float rightBlend = smoothstep(-0.055, 0.055, restP.x);
        vec3 legP = mix(pL, pR, rightBlend);
        vec3 legN = normalize(mix(nL, nR, rightBlend));

        p = mix(p, legP, legRegion);
        n = normalize(mix(n, legN, legRegion));
    }

    // 2. Articulated Counter-Swinging Arms & Bending Elbows (|X| > 0.188 m, Z in [0.74 .. 1.36 m])
    float armRegion = smoothstep(0.185, 0.212, abs(restP.x)) *
                      smoothstep(0.72, 0.78, restP.z) *
                      (1.0 - smoothstep(1.29, 1.37, restP.z));
    if (armRegion > 0.001) {
        float sideSign = (restP.x < 0.0) ? -1.0 : 1.0; // -1 = Left arm, +1 = Right arm
        // Opposite phase to ipsilateral leg: Left arm swings forward when Right leg swings forward!
        float shAngle = -sideSign * sin(ph) * (0.46 + 0.28 * jogFactor) * strideAmt + 0.045 * breath;
        float foreSwing = max(0.0, -sideSign * sin(ph));
        float elbowAngle = (0.14 + (0.36 + 0.48 * jogFactor) * (0.35 + 0.65 * foreSwing)) * strideAmt + 0.06 * idleWeight;

        float forearmW = 1.0 - smoothstep(1.03, 1.15, restP.z);
        vec3 pA = restP;
        vec3 nA = restN;
        if (forearmW > 0.001) {
            RotateAroundX(pA, nA, vec3(sideSign * 0.242, 0.0, 1.09), elbowAngle * forearmW);
        }
        RotateAroundX(pA, nA, vec3(sideSign * 0.232, 0.0, 1.30), shAngle);

        p = mix(p, pA, armRegion);
        n = normalize(mix(n, nA, armRegion));
    }

    // 3. Spine Counter-Twist, Forward Jog Lean, Pelvic Stride Bounce & Idle Chest Breathing
    float upperW = smoothstep(0.84, 1.24, restP.z);
    if (upperW > 0.001) {
        float torsoTwist = -sin(ph) * 0.085 * strideAmt * upperW;
        RotateAroundZ(p, n, torsoTwist);

        float jogLean = -(0.095 * jogFactor + 0.025 * strideAmt) * upperW;
        RotateAroundX(p, n, vec3(0.0, 0.0, 0.90), jogLean);

        // Gentle idle chest breathing expansion
        p.y += breath * 0.011 * upperW * (1.0 - smoothstep(1.36, 1.50, restP.z));
    }

    // Keep stance foot firmly planted while pelvis rises gently at mid-stride
    float bounceZ = abs(sin(ph)) * (0.036 + 0.024 * jogFactor) * strideAmt;
    p.z += bounceZ * smoothstep(0.06, 0.55, restP.z);
}

void ApplyZebuQuadrupedRig(inout vec3 p, inout vec3 n, vec4 anim, float timeSec) {
    float ph = anim.x;
    float spd = clamp(anim.y, 0.0, 1.5);
    vec3 restP = p;
    vec3 restN = n;

    // 4-Beat Diagonal Quadruped Gait on all 8 legs of the yoked Zebu pair (bullocks at X = +/- 0.56 m)
    float legRegion = 1.0 - smoothstep(0.70, 0.88, restP.z);
    if (legRegion > 0.001 && spd > 0.02) {
        bool isRightBullock = (restP.x >= 0.0);
        float localX = restP.x - (isRightBullock ? 0.56 : -0.56);
        bool isRightLeg = (localX >= 0.0);
        bool isFrontLeg = (restP.y >= 0.0);

        // Diagonal pairs move together; right bullock phase-offset slightly so the pair walks organically
        float pairOffset = (isFrontLeg == isRightLeg) ? 0.0 : 3.14159265;
        float bullockOffset = isRightBullock ? 0.65 : 0.0;
        float legPh = ph + pairOffset + bullockOffset;

        float hipAng = sin(legPh) * 0.34 * spd;
        float kneeAng = -max(0.0, -cos(legPh)) * 0.42 * spd;
        float shinW = 1.0 - smoothstep(0.38, 0.52, restP.z);
        float pivotY = isFrontLeg ? 0.50 : -0.52;
        float pivotX = (isRightBullock ? 0.56 : -0.56) + (isRightLeg ? 0.165 : -0.165);

        vec3 pL = restP;
        vec3 nL = restN;
        if (shinW > 0.001) {
            RotateAroundX(pL, nL, vec3(pivotX, pivotY, 0.45), kneeAng * shinW);
        }
        RotateAroundX(pL, nL, vec3(pivotX, pivotY, 0.84), hipAng);

        p = mix(p, pL, legRegion);
        n = normalize(mix(n, nL, legRegion));
    }

    // Subtle heavy draft-ox neck & horned head nod synchronized to stride + breathing idle
    float headW = smoothstep(0.68, 1.15, restP.y) * smoothstep(0.74, 1.02, restP.z);
    if (headW > 0.001) {
        float nod = (sin(ph * 2.0) * 0.042 * spd + sin(timeSec * 1.4 + anim.w) * 0.015) * headW;
        p.z += nod;
    }
}

void main() {
    mat4 modelMat = u_Object.model;
    mat4 normMat = u_Object.normalMatrix;
    uint flags = u_Object.objectMeta.z;
    vec4 anim = vec4(0.0);

    if (u_UseInstancing != 0) {
        int idx = u_InstanceBaseOffset + gl_InstanceID;
        modelMat = instances[idx].model;
        normMat = instances[idx].normalMatrix;
        flags = instances[idx].objectMeta.z;
        anim = instances[idx].animParams;
    }

    vec3 localPos = aPos;
    vec3 localNrm = aNormal;

    // GPU Hardware-Instanced Skeletal Limb Skinning (1 = Humanoid Avatar/Citizen, 2 = Yoked Zebu Pair)
    if (anim.z > 0.5 && anim.z < 1.5) {
        ApplyHumanoidSkeletalRig(localPos, localNrm, anim, u_Solar.waterAbsorption_time.w);
    } else if (anim.z >= 1.5 && anim.z < 2.5) {
        ApplyZebuQuadrupedRig(localPos, localNrm, anim, u_Solar.waterAbsorption_time.w);
    }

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
