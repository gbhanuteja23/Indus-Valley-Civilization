"""Clean normals, apply 1.0 scale, cube-project world-meter UVs, and export canonical Y-up .usda kits."""

from __future__ import annotations

import os
import re
import bpy
import bmesh


def clear_scene_meshes_and_unused() -> None:
    """Clear objects from current scene without calling read_factory_settings() (preserves MCP add-on!)."""
    if bpy.context.active_object and bpy.context.active_object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")

    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)

    for mesh in list(bpy.data.meshes):
        if mesh.users == 0:
            bpy.data.meshes.remove(mesh)


def prepare_and_unwrap_meshes(
    objects: list[bpy.types.Object],
    uv_cube_size_m: float = 1.12,
    preserve_existing_uvs: bool = False,
    preserve_uv_prefixes: tuple[str, ...] = ("TreePipal_Canopy", "TreeNeem_Canopy", "Harappan_LeafCluster"),
) -> int:
    """Apply transforms (scale=1.0), recalculate outward normals, ensure UVMap, and return total triangles."""
    if bpy.context.active_object and bpy.context.active_object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")

    bpy.ops.object.select_all(action="DESELECT")
    mesh_objs = [o for o in objects if o.type == "MESH"]
    for o in mesh_objs:
        o.select_set(True)

    if not mesh_objs:
        return 0

    bpy.context.view_layer.objects.active = mesh_objs[0]
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)

    total_tris = 0
    for obj in mesh_objs:
        me = obj.data
        keep_uv = preserve_existing_uvs or any(obj.name.startswith(p) for p in preserve_uv_prefixes)
        if not keep_uv:
            bm = bmesh.new()
            bm.from_mesh(me)
            bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-4)
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            bm.to_mesh(me)
            bm.free()

        if not me.uv_layers:
            me.uv_layers.new(name="st")

        if not keep_uv:
            bpy.ops.object.select_all(action="DESELECT")
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            # Cube projection at 1.12 m tile scale preserves exact 1:2:4 Harappan brick size (16 courses = 1.12 m)!
            bpy.ops.uv.cube_project(cube_size=uv_cube_size_m, correct_aspect=True)
            bpy.ops.object.mode_set(mode="OBJECT")

        me.calc_loop_triangles()
        total_tris += len(me.loop_triangles)

    return total_tris


def frame_viewport_on_objects(
    objects: list[bpy.types.Object],
    azimuth_deg: float = -42.0,
    elevation_deg: float = 32.0,
    distance_scale: float = 1.55,
    target_offset: tuple[float, float, float] = (0.0, 0.0, 0.0),
) -> None:
    """Aim Blender's live VIEW_3D viewport cleanly at `objects` in MATERIAL shading mode for milestone verification."""
    import math
    from mathutils import Euler, Vector

    mins = Vector((1e9, 1e9, 1e9))
    maxs = Vector((-1e9, -1e9, -1e9))
    has_any = False
    for o in objects:
        if o.type != "MESH":
            continue
        for corner in o.bound_box:
            wc = o.matrix_world @ Vector(corner)
            mins.x = min(mins.x, wc.x)
            mins.y = min(mins.y, wc.y)
            mins.z = min(mins.z, wc.z)
            maxs.x = max(maxs.x, wc.x)
            maxs.y = max(maxs.y, wc.y)
            maxs.z = max(maxs.z, wc.z)
            has_any = True

    center = ((mins + maxs) * 0.5 + Vector(target_offset)) if has_any else Vector((0.0, 0.0, 1.0))
    radius = max((maxs - mins).length * 0.5, 0.06) if has_any else 5.0

    for window in bpy.context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == "VIEW_3D":
                for space in area.spaces:
                    if space.type == "VIEW_3D":
                        space.shading.type = "MATERIAL"
                        space.overlay.show_floor = True
                        space.overlay.show_ortho_grid = False
                        space.clip_start = max(0.002, radius * 0.005)
                        space.clip_end = max(500.0, radius * 40.0)
                        rv3d = space.region_3d
                        if rv3d is not None:
                            rv3d.view_perspective = "PERSP"
                            rv3d.view_location = center
                            rv3d.view_distance = radius * distance_scale
                            rot = Euler((math.radians(90.0 - elevation_deg), 0.0, math.radians(azimuth_deg)), "XYZ")
                            rv3d.view_rotation = rot.to_quaternion()


def export_kit_usda(
    objects: list[bpy.types.Object],
    win_usda_path: str,
    max_tris_budget: int,
    uv_cube_size_m: float = 1.12,
    preserve_existing_uvs: bool = False,
    add_static_collider: bool = True,
) -> dict:
    """Validate, unwrap, export canonical Y-up ASCII .usda, and post-normalize portable relative texture paths."""
    total_tris = prepare_and_unwrap_meshes(
        objects,
        uv_cube_size_m=uv_cube_size_m,
        preserve_existing_uvs=preserve_existing_uvs,
    )
    if total_tris > max_tris_budget:
        raise RuntimeError(
            f"Triangle budget exceeded for {os.path.basename(win_usda_path)}: {total_tris} > {max_tris_budget}"
        )

    os.makedirs(os.path.dirname(win_usda_path), exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    if objects:
        bpy.context.view_layer.objects.active = objects[0]

    res = bpy.ops.wm.usd_export(
        filepath=win_usda_path,
        selected_objects_only=True,
        export_animation=False,
        export_hair=False,
        export_uvmaps=True,
        rename_uvmaps=True,
        export_normals=True,
        export_materials=True,
        generate_preview_surface=True,
        generate_materialx_network=False,
        convert_orientation=True,
        export_global_forward_selection="NEGATIVE_Z",
        export_global_up_selection="Y",
        export_textures_mode="KEEP",
        relative_paths=True,
        xform_op_mode="TRS",
        export_meshes=True,
        export_lights=False,
        export_cameras=False,
        convert_world_material=False,
        triangulate_meshes=True,
        meters_per_unit=1.0,
    )

    # Normalize any Windows drive/backslash texture paths to portable @../textures/<file>.png@
    # and annotate PhysicsCollisionAPI on architectural static kit meshes + ShallowWater flag on GreatBath_Water.
    with open(win_usda_path, "r", encoding="utf-8") as f:
        usda_txt = f.read()

    def _norm_tex(match: re.Match[str]) -> str:
        raw = match.group(1).replace("\\", "/")
        fname = raw.split("/")[-1]
        if fname.lower().endswith((".png", ".jpg", ".jpeg")):
            return f"@../textures/{fname}@"
        return match.group(0)

    usda_txt = re.sub(r"@([^@\n]+textures[\\/][^@\n]+)@", _norm_tex, usda_txt)

    if add_static_collider:
        # Add PhysicsCollisionAPI onto solid architectural meshes, excluding GreatBath_WaterSurface
        def _inject_collider(m: re.Match[str]) -> str:
            mesh_name = m.group(1)
            header = m.group(0)
            if "WaterSurface" in mesh_name:
                return header
            return header.replace(
                'prepend apiSchemas = ["MaterialBindingAPI"]',
                'prepend apiSchemas = ["MaterialBindingAPI", "PhysicsCollisionAPI"]',
            )

        usda_txt = re.sub(
            r'def Mesh "([^"]+)" \([\s\S]*?\)',
            _inject_collider,
            usda_txt,
        )

    # Ensure GreatBath_Water UsdPreviewSurface explicitly carries shallowWater, dielectric opacity & calm GGX roughness
    if 'def Material "GreatBath_Water"' in usda_txt:
        usda_txt = re.sub(
            r'(def Material "GreatBath_Water"[\s\S]*?uniform token info:id = "UsdPreviewSurface"[\s\S]*?)float inputs:opacity = [0-9.]+([\s\S]*?)float inputs:roughness = [0-9.]+',
            r'\1float inputs:opacity = 0.06\n                float inputs:absorptionDensity = 0.95\n                bool inputs:shallowWater = 1\2float inputs:roughness = 0.062',
            usda_txt,
            count=1,
        )

    # Ensure Alpha-Cutout Foliage UsdPreviewSurface materials carry explicit opacityThreshold & alphaCutout
    for mat_name in ("Foliage_Pipal_Cards", "Foliage_Neem_Cards"):
        if f'def Material "{mat_name}"' in usda_txt:
            usda_txt = re.sub(
                rf'(def Material "{mat_name}"[\s\S]*?uniform token info:id = "UsdPreviewSurface")',
                r'\1\n                float inputs:opacityThreshold = 0.42\n                bool inputs:alphaCutout = 1\n                bool inputs:doubleSided = 1',
                usda_txt,
                count=1,
            )

    # Ensure Harappan_Lamp_Flame carries explicit dusk/night emissive color & nightEmissive flag
    if 'def Material "Harappan_Lamp_Flame"' in usda_txt:
        usda_txt = re.sub(
            r'(def Material "Harappan_Lamp_Flame"[\s\S]*?uniform token info:id = "UsdPreviewSurface")',
            r'\1\n                color3f inputs:emissiveColor = (1.0, 0.58, 0.16)\n                float inputs:emissiveIntensity = 9.5\n                bool inputs:nightEmissive = 1',
            usda_txt,
            count=1,
        )

    with open(win_usda_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(usda_txt)

    return {
        "op": list(res),
        "path": win_usda_path,
        "triangles": total_tris,
        "budget": max_tris_budget,
        "bytes": os.path.getsize(win_usda_path),
    }
