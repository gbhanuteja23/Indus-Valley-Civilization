#pragma once

#include "rt_usd/frame_transform.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace rt::usd {

enum class UsdPrimType : uint8_t {
    Xform = 0,
    Cube = 1,
    Sphere = 2,
    Cylinder = 3,
    Capsule = 4,
    Mesh = 5,
    Material = 6,
    Shader = 7,
    Scope = 8,
    PhysicsScene = 9,
    PointInstancer = 10
};

enum class UsdNormalInterpolation : uint8_t {
    Vertex = 0,
    FaceVarying = 1,
    Uniform = 2,
    Constant = 3
};

struct UsdPhysicsMaterial {
    bool has_physics_material = false;
    float static_friction = 0.6f;
    float dynamic_friction = 0.5f;
    float restitution = 0.05f;
};

struct UsdMaterial {
    std::string path; // e.g. /World/Materials/ArenaFloor
    std::string name; // e.g. ArenaFloor

    // UsdPreviewSurface shader inputs
    std::array<float, 3> diffuse_color{ 0.8f, 0.8f, 0.8f };
    float roughness = 0.5f;
    float metallic = 0.0f;
    float ior = 1.5f;
    float opacity = 1.0f;
    std::array<float, 3> emissive_color{ 0.0f, 0.0f, 0.0f };
    float emissive_intensity = 0.0f;
    float absorption_density = 0.0f;
    bool is_shallow_water = false;
    bool double_sided = false;
    bool alpha_cutout = false;
    bool night_emissive = false;

    // Connected UsdUVTexture relative or absolute asset paths
    std::string albedo_texture_path;
    std::string normal_texture_path;
    std::string roughness_texture_path;

    // UsdPhysics PhysicsMaterialAPI authored on the Material prim
    UsdPhysicsMaterial physics_material{};
};

struct UsdPhysicsProps {
    bool has_rigid_body = false;
    bool is_static = true;
    bool kinematic = false;
    bool has_collider = false;
    float mass = 1.0f;
    std::array<float, 3> linear_velocity{ 0.0f, 0.0f, 0.0f };
    std::array<float, 3> angular_velocity{ 0.0f, 0.0f, 0.0f };

    // Spec-compliant UsdPhysics link: rel material:binding:physics = </World/Materials/...>
    std::string physics_material_binding;

    // Optional inline fallback values (populated if a legacy file lacks PhysicsMaterialAPI binding)
    bool has_inline_friction_fallback = false;
    float static_friction = 0.6f;
    float dynamic_friction = 0.5f;
    float restitution = 0.05f;
};

struct UsdMeshData {
    std::vector<std::array<float, 3>> points;
    std::vector<std::array<float, 3>> normals;
    UsdNormalInterpolation normal_interpolation = UsdNormalInterpolation::Vertex;
    std::vector<int32_t> face_vertex_counts;
    std::vector<int32_t> face_vertex_indices;

    // UV primvar (`primvars:st` + optional `primvars:st:indices`)
    std::vector<std::array<float, 2>> uvs;
    std::vector<int32_t> uv_indices;
    UsdNormalInterpolation uv_interpolation = UsdNormalInterpolation::FaceVarying;
    bool double_sided = false;
};

struct UsdReference {
    std::string asset_path;       // e.g. ../assets/ivc/kits_usda/house_small_1f.usda (empty for internal ref)
    std::string target_prim_path; // e.g. /World or /Prototypes/HouseA (empty = defaultPrim)
};

struct UsdPointInstancerData {
    std::vector<std::string> prototypes;
    std::vector<int32_t> proto_indices;
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 4>> orientations_xyzw;
    std::vector<std::array<float, 3>> scales;
};

struct UsdPrim {
    std::string path;        // e.g. /World/Rover
    std::string name;        // e.g. Rover
    std::string parent_path; // e.g. /World (empty for root)
    UsdPrimType type = UsdPrimType::Xform;

    bool visible = true;
    // Stored in the stage's authored coordinate convention (up_axis / meters_per_unit)
    std::array<float, 3> translate{ 0.0f, 0.0f, 0.0f };
    std::array<float, 4> orient_xyzw{ 0.0f, 0.0f, 0.0f, 1.0f };
    std::array<float, 3> scale{ 1.0f, 1.0f, 1.0f };

    // UsdGeom primitive parameters
    float size = 2.0f;      // Cube default in OpenUSD is side length 2.0 (extents [-1, +1])
    float radius = 1.0f;    // Sphere/Cylinder/Capsule default radius 1.0
    float height = 2.0f;    // Cylinder/Capsule default height 2.0
    char axis = 'Y';        // Cylinder/Capsule axis ('X', 'Y', 'Z')

    // Visual material binding: rel material:binding = </World/Materials/...>
    std::string material_binding;

    // External/internal composition references & PointInstancer arrays
    std::vector<UsdReference> references;
    UsdPointInstancerData instancer{};

    UsdPhysicsProps physics{};
    UsdMeshData mesh{};

    int32_t parent_index = -1;
    std::vector<uint32_t> children;
};

struct UsdStage {
    UpAxis up_axis = UpAxis::Y;
    float meters_per_unit = 1.0f;
    std::string default_prim = "World";
    std::string source_path;
    std::vector<std::string> warnings;

    std::vector<UsdPrim> prims;
    std::vector<UsdMaterial> materials;
    std::unordered_map<std::string, uint32_t> path_to_prim;
    std::unordered_map<std::string, uint32_t> path_to_material;

    void Clear() {
        up_axis = UpAxis::Y;
        meters_per_unit = 1.0f;
        default_prim = "World";
        source_path.clear();
        warnings.clear();
        prims.clear();
        materials.clear();
        path_to_prim.clear();
        path_to_material.clear();
    }

    uint32_t AddPrim(UsdPrim prim) {
        const uint32_t idx = static_cast<uint32_t>(prims.size());
        if (!prim.parent_path.empty()) {
            const auto it = path_to_prim.find(prim.parent_path);
            if (it != path_to_prim.end()) {
                prim.parent_index = static_cast<int32_t>(it->second);
                prims[it->second].children.push_back(idx);
            }
        }
        path_to_prim[prim.path] = idx;
        prims.push_back(std::move(prim));
        return idx;
    }

    uint32_t AddMaterial(UsdMaterial mat) {
        const auto existing = path_to_material.find(mat.path);
        if (existing != path_to_material.end()) {
            materials[existing->second] = std::move(mat);
            return existing->second;
        }
        const uint32_t idx = static_cast<uint32_t>(materials.size());
        path_to_material[mat.path] = idx;
        materials.push_back(std::move(mat));
        return idx;
    }

    UsdPrim* FindPrim(const std::string& path) {
        const auto it = path_to_prim.find(path);
        return (it != path_to_prim.end()) ? &prims[it->second] : nullptr;
    }

    const UsdPrim* FindPrim(const std::string& path) const {
        const auto it = path_to_prim.find(path);
        return (it != path_to_prim.end()) ? &prims[it->second] : nullptr;
    }

    const UsdMaterial* FindMaterial(const std::string& path) const {
        const auto it = path_to_material.find(path);
        return (it != path_to_material.end()) ? &materials[it->second] : nullptr;
    }

    UsdPhysicsMaterial ResolvePhysicsMaterial(const UsdPrim& prim) const {
        if (!prim.physics.physics_material_binding.empty()) {
            if (const auto* mat = FindMaterial(prim.physics.physics_material_binding)) {
                if (mat->physics_material.has_physics_material) {
                    return mat->physics_material;
                }
            }
        }
        if (!prim.material_binding.empty()) {
            if (const auto* mat = FindMaterial(prim.material_binding)) {
                if (mat->physics_material.has_physics_material) {
                    return mat->physics_material;
                }
            }
        }
        UsdPhysicsMaterial fallback{};
        if (prim.physics.has_inline_friction_fallback) {
            fallback.has_physics_material = true;
            fallback.static_friction = prim.physics.static_friction;
            fallback.dynamic_friction = prim.physics.dynamic_friction;
            fallback.restitution = prim.physics.restitution;
        }
        return fallback;
    }
};

inline const char* UsdPrimTypeToString(UsdPrimType type) noexcept {
    switch (type) {
        case UsdPrimType::Xform:          return "Xform";
        case UsdPrimType::Cube:           return "Cube";
        case UsdPrimType::Sphere:         return "Sphere";
        case UsdPrimType::Cylinder:       return "Cylinder";
        case UsdPrimType::Capsule:        return "Capsule";
        case UsdPrimType::Mesh:           return "Mesh";
        case UsdPrimType::Material:       return "Material";
        case UsdPrimType::Shader:         return "Shader";
        case UsdPrimType::Scope:          return "Scope";
        case UsdPrimType::PhysicsScene:   return "PhysicsScene";
        case UsdPrimType::PointInstancer: return "PointInstancer";
    }
    return "Xform";
}

} // namespace rt::usd
