#include "stage/StageManager.h"

#include "core/Logger.h"
#include "scene/ModelLoader.h"
#include "rt_usd/frame_transform.hpp"
#include "rt_usd/usda_io.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <unordered_set>

namespace RealityTransformer {

namespace {

std::string SanitizePrimName(const std::string& raw, const std::string& fallback) {
    std::string out;
    out.reserve(raw.size() + 2);
    for (char c : raw) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') {
            out.push_back(c);
        } else {
            out.push_back('_');
        }
    }
    if (out.empty()) {
        return fallback;
    }
    if (std::isdigit(static_cast<unsigned char>(out[0]))) {
        out.insert(out.begin(), '_');
    }
    return out;
}

Mesh MakeUnitBoxMesh(const std::string& name = "USD_Cube") {
    Mesh m;
    m.name = name;
    struct Face {
        glm::vec3 n;
        glm::vec3 p[4];
    };
    const std::array<Face, 6> faces = {{
        { { 0,  0,  1}, { {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1} } },
        { { 0,  0, -1}, { { 1,-1,-1}, {-1,-1,-1}, {-1, 1,-1}, { 1, 1,-1} } },
        { { 1,  0,  0}, { { 1,-1, 1}, { 1,-1,-1}, { 1, 1,-1}, { 1, 1, 1} } },
        { {-1,  0,  0}, { {-1,-1,-1}, {-1,-1, 1}, {-1, 1, 1}, {-1, 1,-1} } },
        { { 0,  1,  0}, { {-1, 1, 1}, { 1, 1, 1}, { 1, 1,-1}, {-1, 1,-1} } },
        { { 0, -1,  0}, { {-1,-1,-1}, { 1,-1,-1}, { 1,-1, 1}, {-1,-1, 1} } },
    }};
    const glm::vec2 uvs[4] = { {0,0}, {1,0}, {1,1}, {0,1} };
    for (const auto& f : faces) {
        const uint32_t base = static_cast<uint32_t>(m.vertices.size());
        for (int i = 0; i < 4; ++i) {
            m.vertices.push_back(Vertex{ f.p[i], f.n, uvs[i] });
        }
        m.indices.push_back(base + 0);
        m.indices.push_back(base + 1);
        m.indices.push_back(base + 2);
        m.indices.push_back(base + 0);
        m.indices.push_back(base + 2);
        m.indices.push_back(base + 3);
    }
    m.sourceDesc.type = MeshSourceType::ProceduralBox;
    m.ComputeBounds();
    return m;
}

Mesh MakeUnitCylinderMesh(uint32_t segments = 28u, const std::string& name = "USD_Cylinder") {
    Mesh m;
    m.name = name;
    constexpr float kTwoPi = 6.28318530718f;

    for (uint32_t i = 0; i <= segments; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(segments);
        const float a = u * kTwoPi;
        const float c = std::cos(a);
        const float s = std::sin(a);
        m.vertices.push_back(Vertex{ {c, -1.0f, s}, {c, 0.0f, s}, {u, 0.0f} });
        m.vertices.push_back(Vertex{ {c,  1.0f, s}, {c, 0.0f, s}, {u, 1.0f} });
    }
    for (uint32_t i = 0; i < segments; ++i) {
        const uint32_t b = i * 2u;
        m.indices.push_back(b + 0);
        m.indices.push_back(b + 1);
        m.indices.push_back(b + 3);
        m.indices.push_back(b + 0);
        m.indices.push_back(b + 3);
        m.indices.push_back(b + 2);
    }

    const uint32_t topCenter = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back(Vertex{ {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.5f, 0.5f} });
    for (uint32_t i = 0; i <= segments; ++i) {
        const float a = (static_cast<float>(i) / static_cast<float>(segments)) * kTwoPi;
        const float c = std::cos(a);
        const float s = std::sin(a);
        m.vertices.push_back(Vertex{ {c, 1.0f, s}, {0.0f, 1.0f, 0.0f}, {c * 0.5f + 0.5f, s * 0.5f + 0.5f} });
    }
    for (uint32_t i = 0; i < segments; ++i) {
        m.indices.push_back(topCenter);
        m.indices.push_back(topCenter + 1u + i + 1u);
        m.indices.push_back(topCenter + 1u + i);
    }

    const uint32_t botCenter = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back(Vertex{ {0.0f, -1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.5f, 0.5f} });
    for (uint32_t i = 0; i <= segments; ++i) {
        const float a = (static_cast<float>(i) / static_cast<float>(segments)) * kTwoPi;
        const float c = std::cos(a);
        const float s = std::sin(a);
        m.vertices.push_back(Vertex{ {c, -1.0f, s}, {0.0f, -1.0f, 0.0f}, {c * 0.5f + 0.5f, s * 0.5f + 0.5f} });
    }
    for (uint32_t i = 0; i < segments; ++i) {
        m.indices.push_back(botCenter);
        m.indices.push_back(botCenter + 1u + i);
        m.indices.push_back(botCenter + 1u + i + 1u);
    }

    m.ComputeBounds();
    return m;
}

Mesh MakeUsdMeshTriangulated(
    const rt::usd::UsdPrim& prim,
    rt::usd::UpAxis stageAxis,
    float metersPerUnit)
{
    Mesh m;
    m.name = "USD_Mesh_" + prim.name;
    const auto& src = prim.mesh;
    if (src.points.empty() || src.face_vertex_counts.empty()) {
        return m;
    }

    auto toPoint = [&](const std::array<float, 3>& p) -> glm::vec3 {
        const auto c = rt::usd::FrameTransform::ToCanonicalPos(p, stageAxis, metersPerUnit);
        return glm::vec3(c[0], c[1], c[2]);
    };

    auto toNormal = [&](const std::array<float, 3>& n) -> glm::vec3 {
        const auto c = rt::usd::FrameTransform::ToCanonicalPos(n, stageAxis, 1.0f);
        glm::vec3 v(c[0], c[1], c[2]);
        const float len = glm::length(v);
        return (len > 1e-6f) ? (v / len) : glm::vec3(0.0f, 1.0f, 0.0f);
    };

    // Guardrail 3: handle faceVarying, vertex, uniform, and constant normals accurately during fan triangulation
    size_t idxCursor = 0;
    for (size_t faceIdx = 0; faceIdx < src.face_vertex_counts.size(); ++faceIdx) {
        const int32_t count = src.face_vertex_counts[faceIdx];
        if (count < 3 || idxCursor + static_cast<size_t>(count) > src.face_vertex_indices.size()) {
            idxCursor += static_cast<size_t>(std::max(0, count));
            continue;
        }

        // Compute flat face normal fallback
        const int32_t i0 = src.face_vertex_indices[idxCursor + 0];
        const int32_t i1 = src.face_vertex_indices[idxCursor + 1];
        const int32_t i2 = src.face_vertex_indices[idxCursor + 2];
        if (i0 < 0 || i1 < 0 || i2 < 0 ||
            static_cast<size_t>(i0) >= src.points.size() ||
            static_cast<size_t>(i1) >= src.points.size() ||
            static_cast<size_t>(i2) >= src.points.size()) {
            idxCursor += static_cast<size_t>(count);
            continue;
        }
        const glm::vec3 p0 = toPoint(src.points[static_cast<size_t>(i0)]);
        const glm::vec3 p1 = toPoint(src.points[static_cast<size_t>(i1)]);
        const glm::vec3 p2 = toPoint(src.points[static_cast<size_t>(i2)]);
        glm::vec3 faceN = glm::cross(p1 - p0, p2 - p0);
        const float faceLen = glm::length(faceN);
        faceN = (faceLen > 1e-6f) ? (faceN / faceLen) : glm::vec3(0.0f, 1.0f, 0.0f);

        auto fetchCornerNormal = [&](size_t cornerOffset, int32_t ptIdx) -> glm::vec3 {
            if (src.normals.empty()) {
                return faceN;
            }
            switch (src.normal_interpolation) {
                case rt::usd::UsdNormalInterpolation::FaceVarying:
                    if (idxCursor + cornerOffset < src.normals.size()) {
                        return toNormal(src.normals[idxCursor + cornerOffset]);
                    }
                    break;
                case rt::usd::UsdNormalInterpolation::Uniform:
                    if (faceIdx < src.normals.size()) {
                        return toNormal(src.normals[faceIdx]);
                    }
                    break;
                case rt::usd::UsdNormalInterpolation::Constant:
                    return toNormal(src.normals[0]);
                case rt::usd::UsdNormalInterpolation::Vertex:
                default:
                    if (ptIdx >= 0 && static_cast<size_t>(ptIdx) < src.normals.size()) {
                        return toNormal(src.normals[static_cast<size_t>(ptIdx)]);
                    }
                    break;
            }
            return faceN;
        };

        auto fetchCornerUV = [&](size_t cornerOffset, int32_t ptIdx) -> glm::vec2 {
            if (src.uvs.empty()) {
                return glm::vec2(0.0f, 0.0f);
            }
            auto getUVByIndex = [&](int32_t rawIdx) -> glm::vec2 {
                if (rawIdx >= 0 && static_cast<size_t>(rawIdx) < src.uvs.size()) {
                    const auto& uv = src.uvs[static_cast<size_t>(rawIdx)];
                    return glm::vec2(uv[0], uv[1]);
                }
                return glm::vec2(0.0f, 0.0f);
            };
            const size_t globalCorner = idxCursor + cornerOffset;
            if (!src.uv_indices.empty()) {
                if (src.uv_interpolation == rt::usd::UsdNormalInterpolation::Vertex) {
                    if (ptIdx >= 0 && static_cast<size_t>(ptIdx) < src.uv_indices.size()) {
                        return getUVByIndex(src.uv_indices[static_cast<size_t>(ptIdx)]);
                    }
                } else {
                    if (globalCorner < src.uv_indices.size()) {
                        return getUVByIndex(src.uv_indices[globalCorner]);
                    }
                }
            } else {
                if (src.uv_interpolation == rt::usd::UsdNormalInterpolation::Vertex) {
                    return getUVByIndex(ptIdx);
                }
                return getUVByIndex(static_cast<int32_t>(globalCorner));
            }
            return glm::vec2(0.0f, 0.0f);
        };

        // Fan triangulate: (0, k, k+1) emitting per-corner vertices so faceVarying normals & UVs stay exact
        const uint32_t baseVert = static_cast<uint32_t>(m.vertices.size());
        for (int32_t k = 0; k < count; ++k) {
            const int32_t ptIdx = src.face_vertex_indices[idxCursor + static_cast<size_t>(k)];
            const glm::vec3 pt = (ptIdx >= 0 && static_cast<size_t>(ptIdx) < src.points.size())
                ? toPoint(src.points[static_cast<size_t>(ptIdx)])
                : glm::vec3(0.0f);
            const glm::vec3 n = fetchCornerNormal(static_cast<size_t>(k), ptIdx);
            const glm::vec2 uv = fetchCornerUV(static_cast<size_t>(k), ptIdx);
            m.vertices.push_back(Vertex{ pt, n, uv });
        }
        for (int32_t k = 1; k + 1 < count; ++k) {
            m.indices.push_back(baseVert);
            m.indices.push_back(baseVert + static_cast<uint32_t>(k));
            m.indices.push_back(baseVert + static_cast<uint32_t>(k + 1));
        }

        idxCursor += static_cast<size_t>(count);
    }

    m.ComputeBounds();
    return m;
}

rt::usd::UsdPrimType InferPrimTypeFromSceneEntity(const Scene& scene, const Entity& ent) {
    if (ent.meshIndex < 0 || static_cast<size_t>(ent.meshIndex) >= scene.meshes.size()) {
        return rt::usd::UsdPrimType::Xform;
    }
    const Mesh& mesh = scene.meshes[static_cast<size_t>(ent.meshIndex)];
    if (mesh.sourceDesc.type == MeshSourceType::ProceduralBox ||
        mesh.name.find("Box") != std::string::npos ||
        mesh.name.find("Cube") != std::string::npos) {
        return rt::usd::UsdPrimType::Cube;
    }
    if (mesh.sourceDesc.type == MeshSourceType::ProceduralSphere ||
        mesh.name.find("Sphere") != std::string::npos) {
        return rt::usd::UsdPrimType::Sphere;
    }
    if (mesh.name.find("Cylinder") != std::string::npos) {
        return rt::usd::UsdPrimType::Cylinder;
    }
    return rt::usd::UsdPrimType::Mesh;
}

glm::quat AxisAlignRotationForCanonicalY(char authoredAxis, rt::usd::UpAxis stageAxis) {
    // Our procedural Cylinder/Capsule mesh is oriented along canonical +Y.
    // Determine which canonical axis the authored axis maps to:
    char canonicalAxis = authoredAxis;
    if (stageAxis == rt::usd::UpAxis::Z) {
        if (authoredAxis == 'Z') canonicalAxis = 'Y';
        else if (authoredAxis == 'Y') canonicalAxis = 'Z';
        else canonicalAxis = 'X';
    }
    if (canonicalAxis == 'X') {
        return glm::angleAxis(glm::radians(-90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    }
    if (canonicalAxis == 'Z') {
        return glm::angleAxis(glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    }
    return glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
}

glm::vec3 ComputePrimShapeScale(const rt::usd::UsdPrim& prim, const glm::vec3& canonicalScale) {
    switch (prim.type) {
        case rt::usd::UsdPrimType::Cube: {
            const float halfSide = prim.size * 0.5f;
            return canonicalScale * halfSide;
        }
        case rt::usd::UsdPrimType::Sphere:
            return canonicalScale * prim.radius;
        case rt::usd::UsdPrimType::Cylinder:
        case rt::usd::UsdPrimType::Capsule:
            return glm::vec3(
                canonicalScale.x * prim.radius,
                canonicalScale.y * (prim.height * 0.5f),
                canonicalScale.z * prim.radius);
        default:
            return canonicalScale;
    }
}

void FrameCameraOnSceneBounds(Scene& scene) {
    scene.UpdateTransforms();
    AABB bounds;
    bool hasAny = false;
    for (const auto& ent : scene.entities) {
        if (!ent.visible || ent.meshIndex < 0 || static_cast<size_t>(ent.meshIndex) >= scene.meshes.size()) {
            continue;
        }
        const Mesh& m = scene.meshes[static_cast<size_t>(ent.meshIndex)];
        if (!m.localBounds.IsValid()) {
            continue;
        }
        const glm::mat4& w = ent.transform.GetWorldMatrix();
        const glm::vec3 mn = m.localBounds.min;
        const glm::vec3 mx = m.localBounds.max;
        for (int ix = 0; ix < 2; ++ix) {
            for (int iy = 0; iy < 2; ++iy) {
                for (int iz = 0; iz < 2; ++iz) {
                    const glm::vec3 corner(ix ? mx.x : mn.x, iy ? mx.y : mn.y, iz ? mx.z : mn.z);
                    bounds.Expand(glm::vec3(w * glm::vec4(corner, 1.0f)));
                    hasAny = true;
                }
            }
        }
    }
    if (!hasAny || !bounds.IsValid()) {
        scene.camera.LookAt(glm::vec3(0.0f, 3.0f, 6.0f), glm::vec3(0.0f, 0.5f, 0.0f));
        return;
    }
    const glm::vec3 center = bounds.Center();
    const float radius = std::max(1.5f, glm::length(bounds.Extent()) * 0.5f);
    scene.camera.LookAt(center + glm::vec3(0.0f, radius * 0.65f, radius * 1.15f), center);
}

} // namespace

void StageManager::CaptureStageFromScene(const Scene& scene, const std::string& stageLabel) {
    m_Stage.Clear();
    m_Stage.up_axis = rt::usd::UpAxis::Y;
    m_Stage.meters_per_unit = 1.0f;
    m_Stage.default_prim = "World";
    m_StageLabel = stageLabel;
    m_ExternalUsdaActive = false;

    m_PrimToEntity.clear();
    m_PrimToGhostEntity.clear();
    m_MatPathToSceneIdx.clear();
    m_BridgeGhostMatIdx = -1;

    rt::usd::UsdPrim world;
    world.name = "World";
    world.path = "/World";
    world.type = rt::usd::UsdPrimType::Xform;
    m_Stage.AddPrim(std::move(world));

    // Export Scene materials into /World/Materials/* with spec-compliant PhysicsMaterialAPI
    std::vector<std::string> matPaths(scene.materials.size());
    std::unordered_set<std::string> usedMatNames;
    for (size_t i = 0; i < scene.materials.size(); ++i) {
        const Material& sm = scene.materials[i];
        std::string base = SanitizePrimName(sm.name, "Material_" + std::to_string(i));
        std::string unique = base;
        int suffix = 1;
        while (usedMatNames.count(unique)) {
            unique = base + "_" + std::to_string(suffix++);
        }
        usedMatNames.insert(unique);

        rt::usd::UsdMaterial um;
        um.name = unique;
        um.path = "/World/Materials/" + unique;
        um.diffuse_color = { sm.albedo.x, sm.albedo.y, sm.albedo.z };
        um.roughness = sm.roughness;
        um.metallic = sm.metallic;
        um.ior = sm.ior;
        um.opacity = std::clamp(1.0f - sm.transmission, 0.0f, 1.0f);
        um.emissive_color = { sm.emissionColor.x, sm.emissionColor.y, sm.emissionColor.z };
        um.emissive_intensity = sm.emissionStrength;
        um.physics_material.has_physics_material = true;
        um.physics_material.static_friction = 0.60f;
        um.physics_material.dynamic_friction = 0.50f;
        um.physics_material.restitution = 0.05f;

        matPaths[i] = um.path;
        m_MatPathToSceneIdx[um.path] = static_cast<int32_t>(i);
        m_Stage.AddMaterial(std::move(um));
    }

    // Export Scene entities hierarchically under /World/...
    std::vector<std::string> entityPaths(scene.entities.size());
    std::unordered_set<std::string> usedPaths;
    auto buildEntityPath = [&](auto&& self, uint32_t entIdx) -> std::string {
        if (!entityPaths[entIdx].empty()) {
            return entityPaths[entIdx];
        }
        const Entity& ent = scene.entities[entIdx];
        std::string parentPath = "/World";
        if (ent.parentIndex >= 0 && static_cast<size_t>(ent.parentIndex) < scene.entities.size()) {
            parentPath = self(self, static_cast<uint32_t>(ent.parentIndex));
        }
        std::string base = SanitizePrimName(ent.name, "Entity_" + std::to_string(entIdx));
        std::string candidate = parentPath + "/" + base;
        int suffix = 1;
        while (usedPaths.count(candidate)) {
            candidate = parentPath + "/" + base + "_" + std::to_string(suffix++);
        }
        usedPaths.insert(candidate);
        entityPaths[entIdx] = candidate;
        return candidate;
    };

    for (uint32_t i = 0; i < static_cast<uint32_t>(scene.entities.size()); ++i) {
        const Entity& ent = scene.entities[i];
        const std::string fullPath = buildEntityPath(buildEntityPath, i);
        const size_t slash = fullPath.find_last_of('/');
        const std::string parentPath = (slash != std::string::npos && slash > 0) ? fullPath.substr(0, slash) : "/World";
        const std::string primName = (slash != std::string::npos) ? fullPath.substr(slash + 1) : fullPath;

        rt::usd::UsdPrim prim;
        prim.path = fullPath;
        prim.name = primName;
        prim.parent_path = parentPath;
        prim.type = InferPrimTypeFromSceneEntity(scene, ent);
        prim.visible = ent.visible;

        const glm::vec3 p = ent.transform.GetPosition();
        const glm::quat q = ent.transform.GetRotation();
        const glm::vec3 s = ent.transform.GetScale();
        prim.translate = { p.x, p.y, p.z };
        prim.orient_xyzw = rt::usd::FrameTransform::CanonicalizeQuatXYZW({ q.x, q.y, q.z, q.w });
        prim.scale = { s.x, s.y, s.z };
        prim.size = 2.0f;
        prim.radius = 1.0f;
        prim.height = 2.0f;
        prim.axis = 'Y';

        if (ent.materialIndex >= 0 && static_cast<size_t>(ent.materialIndex) < matPaths.size()) {
            prim.material_binding = matPaths[static_cast<size_t>(ent.materialIndex)];
        }

        // Tag known World-Model dynamic bodies cleanly as UsdPhysics rigid bodies
        const bool isGhost = (ent.name.find("Ghost") != std::string::npos);
        const bool isDynamic = !isGhost && (ent.name.find("Rover") != std::string::npos ||
                                            ent.name.find("Block") != std::string::npos ||
                                            ent.name.find("Cart") != std::string::npos ||
                                            ent.name.find("Pole") != std::string::npos);
        if (!isGhost && ent.meshIndex >= 0) {
            prim.physics.has_collider = true;
            if (!prim.material_binding.empty()) {
                prim.physics.physics_material_binding = prim.material_binding;
            }
            if (isDynamic) {
                prim.physics.has_rigid_body = true;
                prim.physics.is_static = false;
                prim.physics.mass = (ent.name.find("Rover") != std::string::npos) ? 4.2f : 2.0f;
            }
        }

        if (prim.type == rt::usd::UsdPrimType::Mesh &&
            ent.meshIndex >= 0 && static_cast<size_t>(ent.meshIndex) < scene.meshes.size()) {
            const Mesh& mesh = scene.meshes[static_cast<size_t>(ent.meshIndex)];
            prim.mesh.points.reserve(mesh.vertices.size());
            prim.mesh.normals.reserve(mesh.vertices.size());
            prim.mesh.normal_interpolation = rt::usd::UsdNormalInterpolation::Vertex;
            for (const auto& v : mesh.vertices) {
                prim.mesh.points.push_back({ v.position.x, v.position.y, v.position.z });
                prim.mesh.normals.push_back({ v.normal.x, v.normal.y, v.normal.z });
            }
            const size_t triCount = mesh.indices.size() / 3;
            prim.mesh.face_vertex_counts.assign(triCount, 3);
            prim.mesh.face_vertex_indices.reserve(triCount * 3);
            for (size_t k = 0; k < triCount * 3; ++k) {
                prim.mesh.face_vertex_indices.push_back(static_cast<int32_t>(mesh.indices[k]));
            }
        }

        m_PrimToEntity[prim.path] = i;
        m_Stage.AddPrim(std::move(prim));
    }
}

void StageManager::SyncLiveTransformsFromScene(const Scene& scene) {
    if (m_ExternalUsdaActive) {
        return;
    }
    // If entity count changed (e.g. new bodies spawned by WorldModelBridge), refresh stage graph cleanly
    if (m_PrimToEntity.size() != scene.entities.size()) {
        CaptureStageFromScene(scene, m_StageLabel);
        return;
    }

    for (auto& prim : m_Stage.prims) {
        const auto it = m_PrimToEntity.find(prim.path);
        if (it == m_PrimToEntity.end() || it->second >= scene.entities.size()) {
            continue;
        }
        const Entity& ent = scene.entities[it->second];
        const glm::vec3 p = ent.transform.GetPosition();
        const glm::quat q = ent.transform.GetRotation();
        const glm::vec3 s = ent.transform.GetScale();
        prim.translate = { p.x, p.y, p.z };
        prim.orient_xyzw = rt::usd::FrameTransform::CanonicalizeQuatXYZW({ q.x, q.y, q.z, q.w });
        prim.scale = { s.x, s.y, s.z };
        prim.visible = ent.visible;
    }
}

bool StageManager::LoadStageFromUsda(Scene& scene, const std::filesystem::path& path, std::string* outError) {
    const auto tStart = std::chrono::steady_clock::now();

    rt::usd::UsdStage loaded;
    const auto res = rt::usd::LoadUsdaFile(path, loaded);
    if (!res.success) {
        Logger::Error("StageManager", res.error);
        if (outError) *outError = res.error;
        return false;
    }

    for (const auto& warn : loaded.warnings) {
        Logger::Warn("StageManager", warn);
    }

    scene.Clear();
    scene.environment.type = EnvironmentType::ProceduralSky;
    scene.environment.skyZenithColor = glm::vec3(0.14f, 0.24f, 0.44f);
    scene.environment.skyHorizonColor = glm::vec3(0.68f, 0.76f, 0.86f);
    scene.environment.groundColor = glm::vec3(0.14f, 0.15f, 0.18f);
    scene.environment.intensity = 1.1f;

    m_PrimToEntity.clear();
    m_PrimToGhostEntity.clear();
    m_MatPathToSceneIdx.clear();
    m_StaticColliders.clear();
    m_LastLoadInstanceCount = 0;
    m_BridgeGhostMatIdx = -1;

    std::error_code fsEc;
    const std::filesystem::path stageBaseDir = path.has_parent_path()
        ? std::filesystem::weakly_canonical(path.parent_path(), fsEc)
        : std::filesystem::current_path(fsEc);

    // Texture deduplication cache (canonical path + srgb flag -> scene.textures index)
    std::unordered_map<std::string, int32_t> texPathToIdx;
    auto loadCachedTexture = [&](const std::filesystem::path& baseDir, const std::string& rawTexPath, bool srgb) -> int32_t {
        if (rawTexPath.empty()) {
            return -1;
        }
        const std::filesystem::path resolved = ModelLoader::ResolvePortablePath(baseDir, rawTexPath);
        if (resolved.empty() || !std::filesystem::exists(resolved, fsEc)) {
            return -1;
        }
        const std::string key = resolved.string() + (srgb ? "|srgb" : "|lin");
        const auto it = texPathToIdx.find(key);
        if (it != texPathToIdx.end()) {
            return it->second;
        }
        auto tex = ModelLoader::LoadTextureSafe(resolved, srgb, /*flipVertically=*/true);
        if (!tex.has_value() || !tex->IsValid()) {
            texPathToIdx[key] = -1;
            return -1;
        }
        const int32_t idx = static_cast<int32_t>(scene.textures.size());
        scene.textures.push_back(std::move(*tex));
        texPathToIdx[key] = idx;
        return idx;
    };

    auto buildSceneMaterial = [&](const rt::usd::UsdMaterial& um, const std::filesystem::path& matBaseDir) -> int32_t {
        Material m;
        m.name = um.name;
        m.albedo = glm::vec3(um.diffuse_color[0], um.diffuse_color[1], um.diffuse_color[2]);
        m.roughness = std::clamp(um.roughness, 0.02f, 1.0f);
        m.metallic = std::clamp(um.metallic, 0.0f, 1.0f);
        m.ior = std::clamp(um.ior, 1.0f, 3.0f);
        m.transmission = std::clamp(1.0f - um.opacity, 0.0f, 1.0f);
        m.emissionColor = glm::vec3(um.emissive_color[0], um.emissive_color[1], um.emissive_color[2]);
        m.emissionStrength = std::max(0.0f, um.emissive_intensity);
        m.absorptionDensity = std::max(0.0f, um.absorption_density);
        if (um.double_sided) {
            m.flags |= MaterialFlags::DoubleSided;
        }
        if (um.alpha_cutout) {
            m.flags |= (MaterialFlags::AlphaCutout | MaterialFlags::DoubleSided);
            m.transmission = 0.0f; // Cutout foliage uses alpha discard, never glass/water transmission
        }
        if (um.night_emissive) {
            m.flags |= MaterialFlags::NightEmissive;
        }
        if (um.is_shallow_water) {
            m.flags |= MaterialFlags::ShallowWater;
            if (m.transmission < 0.5f) {
                m.transmission = 0.92f;
            }
            if (m.absorptionDensity <= 0.0f) {
                m.absorptionDensity = 0.85f;
            }
        }
        m.albedoTexturePath = um.albedo_texture_path;
        m.normalTexturePath = um.normal_texture_path;
        m.metallicRoughnessTexturePath = um.roughness_texture_path;

        m.albedoTextureIndex = loadCachedTexture(matBaseDir, um.albedo_texture_path, /*srgb=*/true);
        m.normalTextureIndex = loadCachedTexture(matBaseDir, um.normal_texture_path, /*srgb=*/false);
        m.metallicRoughnessTextureIndex = loadCachedTexture(matBaseDir, um.roughness_texture_path, /*srgb=*/false);
        if (m.albedoTextureIndex >= 0) m.flags |= MaterialFlags::HasAlbedoTexture;
        if (m.normalTextureIndex >= 0) m.flags |= MaterialFlags::HasNormalTexture;
        if (m.metallicRoughnessTextureIndex >= 0) m.flags |= MaterialFlags::HasMetallicRoughnessTex;

        return static_cast<int32_t>(scene.AddMaterial(std::move(m)));
    };

    // 1. Default material fallback + root stage UsdPreviewSurface materials
    Material defaultMat;
    defaultMat.name = "DefaultUsdMaterial";
    defaultMat.albedo = glm::vec3(0.72f, 0.74f, 0.78f);
    defaultMat.roughness = 0.50f;
    const int32_t defaultMatIdx = static_cast<int32_t>(scene.AddMaterial(std::move(defaultMat)));

    for (const auto& um : loaded.materials) {
        m_MatPathToSceneIdx[um.path] = buildSceneMaterial(um, stageBaseDir);
    }

    // 2. Shared procedural primitive meshes
    const int32_t cubeMeshIdx = static_cast<int32_t>(scene.AddMesh(MakeUnitBoxMesh("USD_UnitCube")));
    const int32_t sphereMeshIdx = static_cast<int32_t>(scene.AddMesh(Mesh::CreateUVSphere(1.0f, 24u, 36u, "USD_UnitSphere")));
    const int32_t cylMeshIdx = static_cast<int32_t>(scene.AddMesh(MakeUnitCylinderMesh(28u, "USD_UnitCylinder")));

    // Helper: canonical Y-up local matrix for any UsdPrim in a given stage
    auto computePrimLocalMatrixY = [&](const rt::usd::UsdPrim& p, rt::usd::UpAxis axis, float mpu, bool includeShapeScale) -> glm::mat4 {
        const auto posC = rt::usd::FrameTransform::ToCanonicalPos(p.translate, axis, mpu);
        const auto quatC = rt::usd::FrameTransform::ToCanonicalQuat(p.orient_xyzw, axis);
        const auto scaleC = rt::usd::FrameTransform::ToCanonicalScale(p.scale, axis, 1.0f);

        glm::quat finalRot(quatC[3], quatC[0], quatC[1], quatC[2]);
        if (includeShapeScale && (p.type == rt::usd::UsdPrimType::Cylinder || p.type == rt::usd::UsdPrimType::Capsule)) {
            finalRot = glm::normalize(finalRot * AxisAlignRotationForCanonicalY(p.axis, axis));
        }

        glm::vec3 finalScale = glm::vec3(scaleC[0], scaleC[1], scaleC[2]);
        if (includeShapeScale) {
            finalScale = ComputePrimShapeScale(p, finalScale * mpu);
        }

        glm::mat4 mat(1.0f);
        mat = glm::translate(mat, glm::vec3(posC[0], posC[1], posC[2]));
        mat *= glm::mat4_cast(finalRot);
        mat = glm::scale(mat, finalScale);
        return mat;
    };

    auto decomposeTRSPositive = [](const glm::mat4& m, glm::vec3& outPos, glm::quat& outRot, glm::vec3& outScale) {
        outPos = glm::vec3(m[3]);
        glm::vec3 c0 = glm::vec3(m[0]);
        glm::vec3 c1 = glm::vec3(m[1]);
        glm::vec3 c2 = glm::vec3(m[2]);
        outScale.x = std::max(glm::length(c0), 1e-5f);
        outScale.y = std::max(glm::length(c1), 1e-5f);
        outScale.z = std::max(glm::length(c2), 1e-5f);
        glm::mat3 rotM(c0 / outScale.x, c1 / outScale.y, c2 / outScale.z);
        if (glm::determinant(rotM) < 0.0f) {
            outScale.x = -outScale.x;
            rotM[0] = -rotM[0];
        }
        outRot = glm::normalize(glm::quat_cast(rotM));
    };

    // Cached prototype draw part (shared across external .usda kit references and PointInstancer prototypes!)
    struct PrototypePart {
        std::string partName;
        int32_t meshIdx = Entity::kInvalidIndex;
        int32_t matIdx = Entity::kInvalidIndex;
        glm::mat4 localMatrix{ 1.0f };
        bool hasCollider = false;
        float friction = 0.6f;
        float restitution = 0.05f;
    };

    struct CachedPrototype {
        std::vector<PrototypePart> parts;
        AABB boundsY{};
        bool hasAnyCollider = false;
        float friction = 0.6f;
        float restitution = 0.05f;
    };

    std::unordered_map<std::string, CachedPrototype> externalKitCache;
    std::unordered_map<std::string, int32_t> inlineMeshCache;

    auto resolvePrimMeshIdx = [&](const std::string& cacheKey, const rt::usd::UsdPrim& p, rt::usd::UpAxis axis, float mpu) -> int32_t {
        if (p.type == rt::usd::UsdPrimType::Cube) return cubeMeshIdx;
        if (p.type == rt::usd::UsdPrimType::Sphere) return sphereMeshIdx;
        if (p.type == rt::usd::UsdPrimType::Cylinder || p.type == rt::usd::UsdPrimType::Capsule) return cylMeshIdx;
        if (p.type == rt::usd::UsdPrimType::Mesh) {
            const auto it = inlineMeshCache.find(cacheKey);
            if (it != inlineMeshCache.end()) {
                return it->second;
            }
            Mesh customMesh = MakeUsdMeshTriangulated(p, axis, mpu);
            if (customMesh.vertices.empty()) {
                return Entity::kInvalidIndex;
            }
            const int32_t idx = static_cast<int32_t>(scene.AddMesh(std::move(customMesh)));
            inlineMeshCache[cacheKey] = idx;
            return idx;
        }
        return Entity::kInvalidIndex;
    };

    auto expandPrototypeBounds = [&](CachedPrototype& proto) {
        proto.boundsY.Reset();
        for (const auto& part : proto.parts) {
            if (part.meshIdx < 0 || static_cast<size_t>(part.meshIdx) >= scene.meshes.size()) {
                continue;
            }
            const AABB& lb = scene.meshes[static_cast<size_t>(part.meshIdx)].localBounds;
            if (!lb.IsValid()) {
                continue;
            }
            for (int ix = 0; ix < 2; ++ix) {
                for (int iy = 0; iy < 2; ++iy) {
                    for (int iz = 0; iz < 2; ++iz) {
                        const glm::vec3 c(
                            ix ? lb.max.x : lb.min.x,
                            iy ? lb.max.y : lb.min.y,
                            iz ? lb.max.z : lb.min.z);
                        proto.boundsY.Expand(glm::vec3(part.localMatrix * glm::vec4(c, 1.0f)));
                    }
                }
            }
        }
    };

    // Load & cache an external .usda kit file once
    auto getOrLoadExternalKit = [&](const std::filesystem::path& refBaseDir, const rt::usd::UsdReference& ref) -> const CachedPrototype* {
        const std::filesystem::path resolvedFile = ModelLoader::ResolvePortablePath(refBaseDir, ref.asset_path);
        if (resolvedFile.empty() || !std::filesystem::exists(resolvedFile, fsEc)) {
            Logger::Warn("StageManager", "Referenced external USD asset not found: " + ref.asset_path);
            return nullptr;
        }
        const std::string cacheKey = resolvedFile.string() + "#" + ref.target_prim_path;
        const auto existing = externalKitCache.find(cacheKey);
        if (existing != externalKitCache.end()) {
            return &existing->second;
        }

        rt::usd::UsdStage kitStage;
        const auto kres = rt::usd::LoadUsdaFile(resolvedFile, kitStage);
        if (!kres.success) {
            Logger::Warn("StageManager", "Failed parsing referenced USD kit '" + resolvedFile.string() + "': " + kres.error);
            return nullptr;
        }

        const std::filesystem::path kitDir = resolvedFile.parent_path();
        std::unordered_map<std::string, int32_t> kitMatMap;
        for (const auto& um : kitStage.materials) {
            kitMatMap[um.path] = buildSceneMaterial(um, kitDir);
        }

        // Determine root subtree in kitStage
        std::string rootFilter = ref.target_prim_path;
        if (rootFilter.empty() && !kitStage.default_prim.empty()) {
            const std::string cand = "/" + kitStage.default_prim;
            if (kitStage.FindPrim(cand) != nullptr) {
                rootFilter = cand;
            }
        }

        std::vector<glm::mat4> kitWorldMats(kitStage.prims.size(), glm::mat4(1.0f));
        std::vector<int32_t> kitInheritedMat(kitStage.prims.size(), defaultMatIdx);
        for (size_t i = 0; i < kitStage.prims.size(); ++i) {
            const auto& kp = kitStage.prims[i];
            if (kp.type == rt::usd::UsdPrimType::Material ||
                kp.type == rt::usd::UsdPrimType::Shader ||
                kp.type == rt::usd::UsdPrimType::Scope ||
                kp.type == rt::usd::UsdPrimType::PhysicsScene) {
                continue;
            }
            const bool hasGeom = (kp.type == rt::usd::UsdPrimType::Mesh ||
                                  kp.type == rt::usd::UsdPrimType::Cube ||
                                  kp.type == rt::usd::UsdPrimType::Sphere ||
                                  kp.type == rt::usd::UsdPrimType::Cylinder ||
                                  kp.type == rt::usd::UsdPrimType::Capsule);
            const glm::mat4 localM = computePrimLocalMatrixY(kp, kitStage.up_axis, kitStage.meters_per_unit, hasGeom);
            if (kp.parent_index >= 0 && static_cast<size_t>(kp.parent_index) < i) {
                kitWorldMats[i] = kitWorldMats[static_cast<size_t>(kp.parent_index)] * localM;
                kitInheritedMat[i] = kitInheritedMat[static_cast<size_t>(kp.parent_index)];
            } else {
                kitWorldMats[i] = localM;
            }
            if (!kp.material_binding.empty()) {
                const auto mit = kitMatMap.find(kp.material_binding);
                if (mit != kitMatMap.end()) {
                    kitInheritedMat[i] = mit->second;
                }
            }
            if (kp.mesh.double_sided && kitInheritedMat[i] >= 0 &&
                static_cast<size_t>(kitInheritedMat[i]) < scene.materials.size()) {
                scene.materials[static_cast<size_t>(kitInheritedMat[i])].flags |= MaterialFlags::DoubleSided;
            }
        }

        CachedPrototype proto;
        for (size_t i = 0; i < kitStage.prims.size(); ++i) {
            const auto& kp = kitStage.prims[i];
            if (!kp.visible) {
                continue;
            }
            if (!rootFilter.empty() && kp.path != rootFilter &&
                kp.path.rfind(rootFilter + "/", 0) != 0) {
                continue;
            }
            const int32_t mIdx = resolvePrimMeshIdx(resolvedFile.string() + "::" + kp.path, kp, kitStage.up_axis, kitStage.meters_per_unit);
            if (mIdx == Entity::kInvalidIndex) {
                continue;
            }
            PrototypePart part;
            part.partName = kp.name;
            part.meshIdx = mIdx;
            part.matIdx = kitInheritedMat[i];
            part.localMatrix = kitWorldMats[i];
            part.hasCollider = kp.physics.has_collider;
            const auto pm = kitStage.ResolvePhysicsMaterial(kp);
            if (pm.has_physics_material) {
                part.friction = pm.dynamic_friction;
                part.restitution = pm.restitution;
                proto.friction = pm.dynamic_friction;
                proto.restitution = pm.restitution;
            }
            if (part.hasCollider) {
                proto.hasAnyCollider = true;
            }
            proto.parts.push_back(std::move(part));
        }

        expandPrototypeBounds(proto);
        auto [insIt, _] = externalKitCache.emplace(cacheKey, std::move(proto));
        return &insIt->second;
    };

    // Identify all internal prototype subtrees targeted by PointInstancers so prototype definitions stay hidden at origin
    std::unordered_set<std::string> instancerProtoRoots;
    for (const auto& p : loaded.prims) {
        if (p.type == rt::usd::UsdPrimType::PointInstancer) {
            for (const auto& protoPath : p.instancer.prototypes) {
                if (!protoPath.empty()) {
                    instancerProtoRoots.insert(protoPath);
                }
            }
        }
    }
    auto isInsidePrototypeDef = [&](const std::string& primPath) -> bool {
        for (const auto& rootPath : instancerProtoRoots) {
            if (primPath == rootPath || primPath.rfind(rootPath + "/", 0) == 0) {
                return true;
            }
        }
        return false;
    };

    auto registerColliderFromBounds = [&](const AABB& localB, const glm::mat4& instanceWorldM, float friction, float restitution, const std::string& label) {
        if (!localB.IsValid()) {
            return;
        }
        const glm::vec3 localCenter = localB.Center();
        const glm::vec3 localHalf = glm::max(localB.Extent() * 0.5f, glm::vec3(0.02f));
        glm::vec3 wPos{}, wScale{};
        glm::quat wRot{};
        decomposeTRSPositive(instanceWorldM, wPos, wRot, wScale);
        const glm::vec3 absScale = glm::abs(wScale);

        StaticColliderDesc col;
        col.center = glm::vec3(instanceWorldM * glm::vec4(localCenter, 1.0f));
        col.rotation = wRot;
        col.halfExtents = localHalf * absScale;
        col.friction = friction;
        col.restitution = restitution;
        col.label = label;
        m_StaticColliders.push_back(std::move(col));
    };

    // 3. Instantiate entities for every UsdPrim (skipping Material/Shader/Scope/PhysicsScene & hidden prototype defs)
    std::vector<glm::mat4> stagePrimWorldMats(loaded.prims.size(), glm::mat4(1.0f));

    for (size_t primIdx = 0; primIdx < loaded.prims.size(); ++primIdx) {
        const auto& prim = loaded.prims[primIdx];
        if (prim.type == rt::usd::UsdPrimType::Material ||
            prim.type == rt::usd::UsdPrimType::Shader ||
            prim.type == rt::usd::UsdPrimType::Scope ||
            prim.type == rt::usd::UsdPrimType::PhysicsScene) {
            if (prim.parent_index >= 0 && static_cast<size_t>(prim.parent_index) < primIdx) {
                stagePrimWorldMats[primIdx] = stagePrimWorldMats[static_cast<size_t>(prim.parent_index)];
            }
            continue;
        }

        const bool hasDirectGeom = (prim.type == rt::usd::UsdPrimType::Cube ||
                                    prim.type == rt::usd::UsdPrimType::Sphere ||
                                    prim.type == rt::usd::UsdPrimType::Cylinder ||
                                    prim.type == rt::usd::UsdPrimType::Capsule ||
                                    prim.type == rt::usd::UsdPrimType::Mesh);
        const glm::mat4 primLocalM = computePrimLocalMatrixY(prim, loaded.up_axis, loaded.meters_per_unit, hasDirectGeom);
        const glm::mat4 parentWorldM = (prim.parent_index >= 0 && static_cast<size_t>(prim.parent_index) < primIdx)
            ? stagePrimWorldMats[static_cast<size_t>(prim.parent_index)]
            : glm::mat4(1.0f);
        stagePrimWorldMats[primIdx] = parentWorldM * primLocalM;

        if (isInsidePrototypeDef(prim.path)) {
            continue;
        }

        int32_t meshIdx = resolvePrimMeshIdx(path.string() + "::" + prim.path, prim, loaded.up_axis, loaded.meters_per_unit);
        int32_t matIdx = (meshIdx != Entity::kInvalidIndex) ? defaultMatIdx : Entity::kInvalidIndex;
        int32_t explicitMatOverride = Entity::kInvalidIndex;
        if (!prim.material_binding.empty()) {
            const auto it = m_MatPathToSceneIdx.find(prim.material_binding);
            if (it != m_MatPathToSceneIdx.end()) {
                explicitMatOverride = it->second;
                matIdx = it->second;
            }
        }
        if (prim.mesh.double_sided && matIdx >= 0 && static_cast<size_t>(matIdx) < scene.materials.size()) {
            scene.materials[static_cast<size_t>(matIdx)].flags |= MaterialFlags::DoubleSided;
        }

        const uint32_t entIdx = scene.CreateEntity(prim.name, meshIdx, matIdx);
        Entity& ent = scene.entities[entIdx];
        ent.visible = prim.visible;

        glm::vec3 decPos{}, decScale{};
        glm::quat decRot{};
        decomposeTRSPositive(primLocalM, decPos, decRot, decScale);
        ent.transform.SetPosition(decPos);
        ent.transform.SetRotation(decRot);
        ent.transform.SetScale(decScale);

        if (!prim.parent_path.empty()) {
            const auto pit = m_PrimToEntity.find(prim.parent_path);
            if (pit != m_PrimToEntity.end()) {
                scene.SetEntityParent(entIdx, static_cast<int32_t>(pit->second));
            }
        }
        m_PrimToEntity[prim.path] = entIdx;

        // Direct static collider extraction
        if (prim.visible && prim.physics.has_collider && prim.physics.is_static && meshIdx != Entity::kInvalidIndex) {
            const auto pm = loaded.ResolvePhysicsMaterial(prim);
            registerColliderFromBounds(
                scene.meshes[static_cast<size_t>(meshIdx)].localBounds,
                stagePrimWorldMats[primIdx],
                pm.has_physics_material ? pm.dynamic_friction : 0.6f,
                pm.has_physics_material ? pm.restitution : 0.05f,
                prim.path);
        }

        // Expand external/internal `references` attached to this prim
        if (!prim.references.empty()) {
            for (const auto& ref : prim.references) {
                if (!ref.asset_path.empty()) {
                    const CachedPrototype* kitProto = getOrLoadExternalKit(stageBaseDir, ref);
                    if (kitProto == nullptr) {
                        continue;
                    }
                    for (const auto& part : kitProto->parts) {
                        const int32_t useMat = (explicitMatOverride != Entity::kInvalidIndex) ? explicitMatOverride : part.matIdx;
                        const uint32_t childEnt = scene.CreateEntity(prim.name + "_" + part.partName, part.meshIdx, useMat);
                        scene.entities[childEnt].visible = prim.visible;
                        glm::vec3 pPos{}, pScale{};
                        glm::quat pRot{};
                        decomposeTRSPositive(part.localMatrix, pPos, pRot, pScale);
                        scene.entities[childEnt].transform.SetPosition(pPos);
                        scene.entities[childEnt].transform.SetRotation(pRot);
                        scene.entities[childEnt].transform.SetScale(pScale);
                        scene.SetEntityParent(childEnt, static_cast<int32_t>(entIdx));
                        ++m_LastLoadInstanceCount;
                    }
                    if (prim.visible && (prim.physics.has_collider || kitProto->hasAnyCollider) && prim.physics.is_static) {
                        const auto pm = loaded.ResolvePhysicsMaterial(prim);
                        registerColliderFromBounds(
                            kitProto->boundsY,
                            stagePrimWorldMats[primIdx],
                            pm.has_physics_material ? pm.dynamic_friction : kitProto->friction,
                            pm.has_physics_material ? pm.restitution : kitProto->restitution,
                            prim.path);
                    }
                }
            }
        }
    }

    // 4. Expand `PointInstancer` blocks into hardware-instanced shared-mesh entities + static Jolt colliders
    auto buildInternalPrototype = [&](const std::string& protoRootPath) -> CachedPrototype {
        CachedPrototype proto;
        const rt::usd::UsdPrim* protoRoot = loaded.FindPrim(protoRootPath);
        if (protoRoot == nullptr) {
            return proto;
        }
        const auto rootIdxIt = loaded.path_to_prim.find(protoRootPath);
        const glm::mat4 invProtoParentM = (protoRoot->parent_index >= 0)
            ? glm::inverse(stagePrimWorldMats[static_cast<size_t>(protoRoot->parent_index)])
            : glm::mat4(1.0f);

        for (size_t i = (rootIdxIt != loaded.path_to_prim.end() ? rootIdxIt->second : 0u); i < loaded.prims.size(); ++i) {
            const auto& pp = loaded.prims[i];
            if (pp.path != protoRootPath && pp.path.rfind(protoRootPath + "/", 0) != 0) {
                continue;
            }
            if (!pp.visible) {
                continue;
            }
            const glm::mat4 relM = invProtoParentM * stagePrimWorldMats[i];
            int32_t ovrMat = Entity::kInvalidIndex;
            if (!pp.material_binding.empty()) {
                const auto mit = m_MatPathToSceneIdx.find(pp.material_binding);
                if (mit != m_MatPathToSceneIdx.end()) ovrMat = mit->second;
            }
            if (pp.physics.has_collider) {
                proto.hasAnyCollider = true;
            }
            const auto pm = loaded.ResolvePhysicsMaterial(pp);
            if (pm.has_physics_material) {
                proto.friction = pm.dynamic_friction;
                proto.restitution = pm.restitution;
            }

            // Direct geometry inside prototype
            const int32_t directMesh = resolvePrimMeshIdx(path.string() + "::" + pp.path, pp, loaded.up_axis, loaded.meters_per_unit);
            if (directMesh != Entity::kInvalidIndex) {
                PrototypePart part;
                part.partName = pp.name;
                part.meshIdx = directMesh;
                part.matIdx = (ovrMat != Entity::kInvalidIndex) ? ovrMat : defaultMatIdx;
                part.localMatrix = relM;
                part.hasCollider = pp.physics.has_collider;
                proto.parts.push_back(std::move(part));
            }

            // External kit references inside prototype
            for (const auto& ref : pp.references) {
                if (!ref.asset_path.empty()) {
                    if (const CachedPrototype* ext = getOrLoadExternalKit(stageBaseDir, ref)) {
                        if (ext->hasAnyCollider) proto.hasAnyCollider = true;
                        for (const auto& ep : ext->parts) {
                            PrototypePart part = ep;
                            if (ovrMat != Entity::kInvalidIndex) part.matIdx = ovrMat;
                            part.localMatrix = relM * ep.localMatrix;
                            proto.parts.push_back(std::move(part));
                        }
                    }
                }
            }
        }
        expandPrototypeBounds(proto);
        return proto;
    };

    for (size_t primIdx = 0; primIdx < loaded.prims.size(); ++primIdx) {
        const auto& prim = loaded.prims[primIdx];
        if (prim.type != rt::usd::UsdPrimType::PointInstancer || !prim.visible) {
            continue;
        }
        const auto& inst = prim.instancer;
        if (inst.prototypes.empty() || inst.positions.empty()) {
            continue;
        }

        std::vector<CachedPrototype> resolvedProtos;
        resolvedProtos.reserve(inst.prototypes.size());
        for (const auto& protoPath : inst.prototypes) {
            resolvedProtos.push_back(buildInternalPrototype(protoPath));
        }

        const auto parentEntIt = m_PrimToEntity.find(prim.path);
        const int32_t instancerParentEnt = (parentEntIt != m_PrimToEntity.end())
            ? static_cast<int32_t>(parentEntIt->second)
            : Entity::kInvalidIndex;
        const glm::mat4 instancerWorldM = stagePrimWorldMats[primIdx];

        const size_t count = inst.positions.size();
        for (size_t k = 0; k < count; ++k) {
            const int32_t pIdx = (k < inst.proto_indices.size()) ? inst.proto_indices[k] : 0;
            if (pIdx < 0 || static_cast<size_t>(pIdx) >= resolvedProtos.size()) {
                continue;
            }
            const CachedPrototype& proto = resolvedProtos[static_cast<size_t>(pIdx)];
            if (proto.parts.empty()) {
                continue;
            }

            const auto posC = rt::usd::FrameTransform::ToCanonicalPos(inst.positions[k], loaded.up_axis, loaded.meters_per_unit);
            const std::array<float, 4> rawQ = (k < inst.orientations_xyzw.size())
                ? inst.orientations_xyzw[k]
                : std::array<float, 4>{ 0.0f, 0.0f, 0.0f, 1.0f };
            const auto quatC = rt::usd::FrameTransform::ToCanonicalQuat(rawQ, loaded.up_axis);
            const std::array<float, 3> rawS = (k < inst.scales.size())
                ? inst.scales[k]
                : std::array<float, 3>{ 1.0f, 1.0f, 1.0f };
            const auto scaleC = rt::usd::FrameTransform::ToCanonicalScale(rawS, loaded.up_axis, 1.0f);

            glm::mat4 pointM(1.0f);
            pointM = glm::translate(pointM, glm::vec3(posC[0], posC[1], posC[2]));
            pointM *= glm::mat4_cast(glm::quat(quatC[3], quatC[0], quatC[1], quatC[2]));
            pointM = glm::scale(pointM, glm::vec3(scaleC[0], scaleC[1], scaleC[2]));

            for (const auto& part : proto.parts) {
                const glm::mat4 combinedLocalM = pointM * part.localMatrix;
                glm::vec3 iPos{}, iScale{};
                glm::quat iRot{};
                decomposeTRSPositive(combinedLocalM, iPos, iRot, iScale);

                const uint32_t iEnt = scene.CreateEntity(
                    prim.name + "_" + std::to_string(k) + "_" + part.partName,
                    part.meshIdx,
                    part.matIdx);
                scene.entities[iEnt].visible = true;
                scene.entities[iEnt].transform.SetPosition(iPos);
                scene.entities[iEnt].transform.SetRotation(iRot);
                scene.entities[iEnt].transform.SetScale(iScale);
                if (instancerParentEnt != Entity::kInvalidIndex) {
                    scene.SetEntityParent(iEnt, instancerParentEnt);
                }
            }
            ++m_LastLoadInstanceCount;

            if (prim.physics.has_collider || proto.hasAnyCollider) {
                registerColliderFromBounds(
                    proto.boundsY,
                    instancerWorldM * pointM,
                    proto.friction,
                    proto.restitution,
                    prim.path + "[" + std::to_string(k) + "]");
            }
        }
    }

    m_Stage = std::move(loaded);
    m_StageLabel = path.filename().string();
    m_ExternalUsdaActive = true;

    FrameCameraOnSceneBounds(scene);
    const std::string lowerPath = path.string();
    if (lowerPath.find("mohenjo") != std::string::npos ||
        lowerPath.find("ivc") != std::string::npos ||
        lowerPath.find("great_bath") != std::string::npos ||
        lowerPath.find("gate1") != std::string::npos) {
        scene.environment.solar.enabled = true;
    }
    if (lowerPath.find("mohenjo") != std::string::npos) {
        scene.camera.SetNearFar(0.02f, 2500.0f);
        scene.camera.SetFovDegrees(48.0f);
        scene.camera.LookAt(glm::vec3(-28.0f, 54.0f, 138.0f), glm::vec3(-34.0f, 5.0f, -18.0f));
    }
    scene.MarkGeometryDirty();
    scene.MarkMaterialsDirty();
    scene.MarkEnvironmentDirty();

    const auto tEnd = std::chrono::steady_clock::now();
    m_LastLoadElapsedMs = std::chrono::duration<double, std::milli>(tEnd - tStart).count();

    Logger::Info("StageManager", "Loaded OpenUSD stage '" + path.string() + "' (" +
        std::to_string(m_Stage.prims.size()) + " authored prims, " +
        std::to_string(scene.meshes.size()) + " unique GPU meshes, " +
        std::to_string(scene.entities.size()) + " scene entities, " +
        std::to_string(m_StaticColliders.size()) + " static colliders in " +
        std::to_string(m_LastLoadElapsedMs) + " ms)");
    return true;
}

bool StageManager::SaveStageToUsda(const Scene& scene, const std::filesystem::path& path, std::string* outError) {
    // Sync any MaterialEditorPanel edits back into m_Stage.materials before exporting
    for (auto& um : m_Stage.materials) {
        const auto it = m_MatPathToSceneIdx.find(um.path);
        if (it == m_MatPathToSceneIdx.end() ||
            it->second < 0 || static_cast<size_t>(it->second) >= scene.materials.size()) {
            continue;
        }
        const Material& sm = scene.materials[static_cast<size_t>(it->second)];
        um.diffuse_color = { sm.albedo.x, sm.albedo.y, sm.albedo.z };
        um.roughness = sm.roughness;
        um.metallic = sm.metallic;
        um.ior = sm.ior;
        um.opacity = std::clamp(1.0f - sm.transmission, 0.0f, 1.0f);
        um.emissive_color = { sm.emissionColor.x, sm.emissionColor.y, sm.emissionColor.z };
        um.emissive_intensity = sm.emissionStrength;
    }

    if (!m_ExternalUsdaActive) {
        SyncLiveTransformsFromScene(scene);
    }

    const auto res = rt::usd::SaveUsdaFile(m_Stage, path);
    if (!res.success) {
        Logger::Error("StageManager", res.error);
        if (outError) *outError = res.error;
        return false;
    }
    m_Stage.source_path = path.string();
    m_StageLabel = path.filename().string();
    Logger::Info("StageManager", "Exported OpenUSD stage -> " + path.string());
    return true;
}

void StageManager::NewEmptyStage(Scene& scene) {
    scene.Clear();
    m_Stage.Clear();
    m_Stage.up_axis = rt::usd::UpAxis::Y;
    m_Stage.meters_per_unit = 1.0f;
    m_Stage.default_prim = "World";
    m_StageLabel = "Untitled.usda";
    m_ExternalUsdaActive = true;

    m_PrimToEntity.clear();
    m_PrimToGhostEntity.clear();
    m_MatPathToSceneIdx.clear();
    m_BridgeGhostMatIdx = -1;

    rt::usd::UsdPrim world;
    world.name = "World";
    world.path = "/World";
    world.type = rt::usd::UsdPrimType::Xform;
    m_Stage.AddPrim(std::move(world));

    const uint32_t rootEnt = scene.CreateEntity("World", Entity::kInvalidIndex, Entity::kInvalidIndex);
    m_PrimToEntity["/World"] = rootEnt;

    scene.camera.LookAt(glm::vec3(0.0f, 3.0f, 6.0f), glm::vec3(0.0f, 0.5f, 0.0f));
    scene.MarkGeometryDirty();
    scene.MarkMaterialsDirty();
    scene.MarkEnvironmentDirty();
}

void StageManager::SetPrimVisible(Scene& scene, uint32_t primIdx, bool visible) {
    if (primIdx >= m_Stage.prims.size()) {
        return;
    }
    auto& prim = m_Stage.prims[primIdx];
    prim.visible = visible;
    const auto it = m_PrimToEntity.find(prim.path);
    if (it != m_PrimToEntity.end() && it->second < scene.entities.size()) {
        scene.entities[it->second].visible = visible;
        scene.MarkGeometryDirty();
    }
}

bool StageManager::GetPrimLocalTransformCanonical(
    const Scene& scene,
    uint32_t primIdx,
    glm::vec3& outPosY,
    glm::vec3& outEulerDegY,
    glm::vec3& outScaleY) const
{
    if (primIdx >= m_Stage.prims.size()) {
        return false;
    }
    const auto& prim = m_Stage.prims[primIdx];
    const auto it = m_PrimToEntity.find(prim.path);
    if (it != m_PrimToEntity.end() && it->second < scene.entities.size()) {
        const Entity& ent = scene.entities[it->second];
        outPosY = ent.transform.GetPosition();
        outEulerDegY = ent.transform.GetEulerDegrees();
        outScaleY = ent.transform.GetScale();
        return true;
    }
    const auto p = rt::usd::FrameTransform::ToCanonicalPos(prim.translate, m_Stage.up_axis, m_Stage.meters_per_unit);
    const auto q = rt::usd::FrameTransform::ToCanonicalQuat(prim.orient_xyzw, m_Stage.up_axis);
    const auto s = rt::usd::FrameTransform::ToCanonicalScale(prim.scale, m_Stage.up_axis, m_Stage.meters_per_unit);
    const auto e = rt::usd::FrameTransform::QuatXYZWToEulerXYZDegrees(q);
    outPosY = glm::vec3(p[0], p[1], p[2]);
    outEulerDegY = glm::vec3(e[0], e[1], e[2]);
    outScaleY = glm::vec3(s[0], s[1], s[2]);
    return true;
}

void StageManager::SetPrimLocalTransformCanonical(
    Scene& scene,
    uint32_t primIdx,
    const glm::vec3& posY,
    const glm::vec3& eulerDegY,
    const glm::vec3& scaleY)
{
    if (primIdx >= m_Stage.prims.size()) {
        return;
    }
    auto& prim = m_Stage.prims[primIdx];
    const glm::vec3 safeScale(
        std::max(0.001f, scaleY.x),
        std::max(0.001f, scaleY.y),
        std::max(0.001f, scaleY.z));
    const glm::quat qY = glm::normalize(glm::quat(glm::radians(eulerDegY)));

    const auto it = m_PrimToEntity.find(prim.path);
    if (it != m_PrimToEntity.end() && it->second < scene.entities.size()) {
        Entity& ent = scene.entities[it->second];
        ent.transform.SetPosition(posY);
        ent.transform.SetRotation(qY);
        ent.transform.SetScale(safeScale);
        scene.MarkGeometryDirty();
    }

    // Write back into UsdPrim in the stage's authored coordinate convention
    const std::array<float, 3> pY{ posY.x, posY.y, posY.z };
    const std::array<float, 4> qYArr = rt::usd::FrameTransform::CanonicalizeQuatXYZW({ qY.x, qY.y, qY.z, qY.w });
    const std::array<float, 3> sY{ safeScale.x, safeScale.y, safeScale.z };

    if (m_Stage.up_axis == rt::usd::UpAxis::Z) {
        prim.translate = rt::usd::FrameTransform::PosYToZ(pY, m_Stage.meters_per_unit);
        prim.orient_xyzw = rt::usd::FrameTransform::QuatYToZ(qYArr);
        prim.scale = rt::usd::FrameTransform::ScaleYToZ(sY, m_Stage.meters_per_unit);
    } else {
        const float inv = (m_Stage.meters_per_unit > 0.0f) ? (1.0f / m_Stage.meters_per_unit) : 1.0f;
        prim.translate = { pY[0] * inv, pY[1] * inv, pY[2] * inv };
        prim.orient_xyzw = qYArr;
        prim.scale = { sY[0] * inv, sY[1] * inv, sY[2] * inv };
    }
}

int32_t StageManager::FindSceneMaterialIndexForPrim(uint32_t primIdx) const {
    if (primIdx >= m_Stage.prims.size()) {
        return -1;
    }
    const auto& prim = m_Stage.prims[primIdx];
    const auto it = m_MatPathToSceneIdx.find(prim.material_binding);
    return (it != m_MatPathToSceneIdx.end()) ? it->second : -1;
}

int32_t StageManager::FindSceneEntityIndexForPrim(uint32_t primIdx) const {
    if (primIdx >= m_Stage.prims.size()) {
        return -1;
    }
    const auto it = m_PrimToEntity.find(m_Stage.prims[primIdx].path);
    return (it != m_PrimToEntity.end()) ? static_cast<int32_t>(it->second) : -1;
}

bool StageManager::StartStateBridge(const std::string& bindHost, uint16_t port, std::string* outError) {
    std::string err;
    if (!m_BridgeServer.Start(bindHost, port, &err)) {
        m_BridgeStatus.running = false;
        m_BridgeStatus.lastError = err;
        Logger::Error("StageManager", "State Bridge start failed: " + err);
        if (outError) *outError = err;
        return false;
    }
    m_BridgeStatus.running = true;
    m_BridgeStatus.activeStream = false;
    m_BridgeStatus.bindHost = m_BridgeServer.GetBindHost();
    m_BridgeStatus.port = m_BridgeServer.GetPort();
    m_BridgeStatus.packetsReceived = 0;
    m_BridgeStatus.lastError.clear();
    Logger::Info("StageManager", "Python State Bridge listening on UDP " +
        m_BridgeStatus.bindHost + ":" + std::to_string(m_BridgeStatus.port));
    return true;
}

void StageManager::StopStateBridge() {
    m_BridgeServer.Stop();
    m_BridgeStatus.running = false;
    m_BridgeStatus.activeStream = false;
}

void StageManager::UpdateBridgeGhostTint(Scene& scene, float epistemicStd) {
    if (m_BridgeGhostMatIdx < 0 || static_cast<size_t>(m_BridgeGhostMatIdx) >= scene.materials.size()) {
        return;
    }
    const float t = std::clamp((epistemicStd - 0.04f) / 0.30f, 0.0f, 1.0f);
    glm::vec3 tint;
    if (t < 0.5f) {
        const float u = t * 2.0f;
        tint = glm::mix(glm::vec3(0.18f, 0.85f, 0.98f), glm::vec3(0.96f, 0.72f, 0.16f), u);
    } else {
        const float u = (t - 0.5f) * 2.0f;
        tint = glm::mix(glm::vec3(0.96f, 0.72f, 0.16f), glm::vec3(0.96f, 0.35f, 0.72f), u);
    }
    Material& gm = scene.materials[static_cast<size_t>(m_BridgeGhostMatIdx)];
    gm.albedo = tint;
    gm.emissionColor = tint;
    gm.emissionStrength = 0.65f + 0.85f * t;
    scene.MarkMaterialsDirty();
}

bool StageManager::PollStateBridge(Scene& scene, double nowSec) {
    if (!m_BridgeServer.IsRunning()) {
        m_BridgeStatus.activeStream = false;
        return false;
    }

    rt::usd::StateBridgeFrame frame;
    if (!m_BridgeServer.PollLatest(frame)) {
        m_BridgeStatus.activeStream = (nowSec - m_LastBridgePacketWallSec) <= 1.5;
        return false;
    }

    m_LastBridgePacketWallSec = nowSec;
    m_BridgeStatus.activeStream = true;
    m_BridgeStatus.packetsReceived = m_BridgeServer.GetPacketsReceived();
    m_BridgeStatus.lastStepIndex = frame.step_index;
    m_BridgeStatus.lastSimTimeSec = frame.sim_time_sec;
    m_BridgeStatus.lastSourceName = frame.source_name;

    bool mutated = false;
    for (const auto& bp : frame.prims) {
        const auto it = m_PrimToEntity.find(bp.prim_path);
        if (it == m_PrimToEntity.end() || it->second >= scene.entities.size()) {
            continue;
        }
        Entity& ent = scene.entities[it->second];
        ent.visible = bp.visible;
        ent.transform.SetPosition(glm::vec3(bp.pos[0], bp.pos[1], bp.pos[2]));
        ent.transform.SetRotation(glm::quat(bp.quat[3], bp.quat[0], bp.quat[1], bp.quat[2]));

        if (rt::usd::UsdPrim* prim = m_Stage.FindPrim(bp.prim_path)) {
            const glm::vec3 shapeScale = ComputePrimShapeScale(
                *prim, glm::vec3(bp.scale[0], bp.scale[1], bp.scale[2]));
            ent.transform.SetScale(shapeScale);
            if (m_Stage.up_axis == rt::usd::UpAxis::Z) {
                prim->translate = rt::usd::FrameTransform::PosYToZ(bp.pos, m_Stage.meters_per_unit);
                prim->orient_xyzw = rt::usd::FrameTransform::QuatYToZ(bp.quat);
                prim->scale = rt::usd::FrameTransform::ScaleYToZ(bp.scale, m_Stage.meters_per_unit);
            } else {
                prim->translate = bp.pos;
                prim->orient_xyzw = bp.quat;
                prim->scale = bp.scale;
            }
            prim->visible = bp.visible;
        } else {
            ent.transform.SetScale(glm::vec3(bp.scale[0], bp.scale[1], bp.scale[2]));
        }
        mutated = true;
    }

    if (!frame.ghosts.empty()) {
        if (m_BridgeGhostMatIdx < 0 || static_cast<size_t>(m_BridgeGhostMatIdx) >= scene.materials.size()) {
            Material gm;
            gm.name = "BridgeGhostMaterial";
            gm.albedo = glm::vec3(0.22f, 0.85f, 0.98f);
            gm.roughness = 0.25f;
            gm.transmission = 0.55f;
            gm.emissionColor = glm::vec3(0.22f, 0.85f, 0.98f);
            gm.emissionStrength = 0.9f;
            m_BridgeGhostMatIdx = static_cast<int32_t>(scene.AddMaterial(std::move(gm)));
            scene.MarkMaterialsDirty();
        }

        float maxEpistemic = 0.0f;
        for (const auto& bg : frame.ghosts) {
            maxEpistemic = std::max(maxEpistemic, bg.epistemic_std);
            const auto targetIt = m_PrimToEntity.find(bg.prim_path);
            if (targetIt == m_PrimToEntity.end() || targetIt->second >= scene.entities.size()) {
                continue;
            }
            const Entity& targetEnt = scene.entities[targetIt->second];
            if (targetEnt.meshIndex < 0) {
                continue;
            }

            uint32_t ghostEntIdx = 0;
            const auto git = m_PrimToGhostEntity.find(bg.prim_path);
            if (git == m_PrimToGhostEntity.end() || git->second >= scene.entities.size()) {
                ghostEntIdx = scene.CreateEntity(targetEnt.name + "_BridgeGhost", targetEnt.meshIndex, m_BridgeGhostMatIdx);
                m_PrimToGhostEntity[bg.prim_path] = ghostEntIdx;
            } else {
                ghostEntIdx = git->second;
            }

            Entity& ghostEnt = scene.entities[ghostEntIdx];
            ghostEnt.visible = true;
            ghostEnt.transform.SetPosition(glm::vec3(bg.pred_pos[0], bg.pred_pos[1], bg.pred_pos[2]));
            ghostEnt.transform.SetRotation(glm::quat(bg.pred_quat[3], bg.pred_quat[0], bg.pred_quat[1], bg.pred_quat[2]));
            ghostEnt.transform.SetScale(targetEnt.transform.GetScale() * 1.02f);
            mutated = true;
        }
        UpdateBridgeGhostTint(scene, maxEpistemic);
    }

    if (mutated) {
        scene.MarkGeometryDirty();
    }
    return mutated;
}

} // namespace RealityTransformer
