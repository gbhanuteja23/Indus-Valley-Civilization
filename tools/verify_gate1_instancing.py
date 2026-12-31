#!/usr/bin/env python3
"""Generate a synthetic 500-instance + Great Bath water Gate 1 .usda stage to benchmark Phase 1."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_KIT = ROOT / "build" / "gate1_bench" / "kit_brick_pillar.usda"
OUT_STAGE = ROOT / "build" / "gate1_bench" / "gate1_500_instances.usda"


def main() -> None:
    OUT_KIT.parent.mkdir(parents=True, exist_ok=True)

    # 1. Canonical external kit .usda with indexed primvars:st UVs & KilnBrick_124 material
    OUT_KIT.write_text(
        """#usda 1.0
(
    defaultPrim = "root"
    metersPerUnit = 1.0
    upAxis = "Y"
)

def Xform "root"
{
    def Scope "Materials"
    {
        def Material "KilnBrick_124" (
            prepend apiSchemas = ["PhysicsMaterialAPI"]
        )
        {
            float physics:staticFriction = 0.70
            float physics:dynamicFriction = 0.60
            float physics:restitution = 0.05
            token outputs:surface.connect = </root/Materials/KilnBrick_124/PreviewSurface.outputs:surface>

            def Shader "PreviewSurface"
            {
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor = (0.64, 0.34, 0.22)
                float inputs:roughness = 0.85
                float inputs:metallic = 0.0
                float inputs:ior = 1.52
                float inputs:opacity = 1.0
                token outputs:surface
            }
        }
    }

    def Mesh "BrickPillar" (
        prepend apiSchemas = ["MaterialBindingAPI", "PhysicsCollisionAPI"]
    )
    {
        bool physics:collisionEnabled = true
        rel material:binding = </root/Materials/KilnBrick_124>
        rel material:binding:physics = </root/Materials/KilnBrick_124>
        int[] faceVertexCounts = [4, 4, 4, 4, 4, 4]
        int[] faceVertexIndices = [0,1,2,3, 4,7,6,5, 0,4,5,1, 1,5,6,2, 2,6,7,3, 3,7,4,0]
        point3f[] points = [
            (-0.35, 0.0, -0.35), (0.35, 0.0, -0.35), (0.35, 0.0, 0.35), (-0.35, 0.0, 0.35),
            (-0.30, 2.6, -0.30), (0.30, 2.6, -0.30), (0.30, 2.6, 0.30), (-0.30, 2.6, 0.30)
        ]
        normal3f[] normals = [
            (0,-1,0), (0,1,0), (0,0.02,-1), (1,0.02,0), (0,0.02,1), (-1,0.02,0)
        ] (
            interpolation = "uniform"
        )
        texCoord2f[] primvars:st = [(0,0), (1,0), (1,2), (0,2)] (
            interpolation = "faceVarying"
        )
        int[] primvars:st:indices = [
            0,1,2,3, 0,1,2,3, 0,1,2,3, 0,1,2,3, 0,1,2,3, 0,1,2,3
        ]
    }
}
""",
        encoding="utf-8",
    )

    # 2. 25 x 20 = 500-instance PointInstancer grid + central shallow-water test basin
    positions = []
    orientations = []
    scales = []
    proto_indices = []
    for ix in range(25):
        for iz in range(20):
            x = (ix - 12.0) * 2.2
            z = (iz - 9.5) * 2.2
            # Leave central Great Bath water basin clear
            if abs(x) < 7.0 and abs(z) < 4.5:
                x += 28.0 if x >= 0 else -28.0
            positions.append(f"({x:.2f}, 0.0, {z:.2f})")
            orientations.append("(1.0, 0.0, 0.0, 0.0)")
            scales.append("(1.0, 1.0, 1.0)")
            proto_indices.append("0")

    OUT_STAGE.write_text(
        f"""#usda 1.0
(
    defaultPrim = "World"
    metersPerUnit = 1.0
    upAxis = "Y"
)

def Xform "World"
{{
    def Scope "Materials"
    {{
        def Material "AlluvialGround"
        {{
            token outputs:surface.connect = </World/Materials/AlluvialGround/PreviewSurface.outputs:surface>
            def Shader "PreviewSurface"
            {{
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor = (0.72, 0.60, 0.44)
                float inputs:roughness = 0.90
                float inputs:metallic = 0.0
                float inputs:ior = 1.5
                float inputs:opacity = 1.0
                token outputs:surface
            }}
        }}

        def Material "GreatBath_Water"
        {{
            token outputs:surface.connect = </World/Materials/GreatBath_Water/PreviewSurface.outputs:surface>
            def Shader "PreviewSurface"
            {{
                uniform token info:id = "UsdPreviewSurface"
                color3f inputs:diffuseColor = (0.24, 0.56, 0.52)
                float inputs:roughness = 0.03
                float inputs:metallic = 0.0
                float inputs:ior = 1.333
                float inputs:opacity = 0.08
                float inputs:absorptionDensity = 0.85
                bool inputs:shallowWater = 1
                token outputs:surface
            }}
        }}
    }}

    def Cube "Floodplain" (
        prepend apiSchemas = ["MaterialBindingAPI", "PhysicsCollisionAPI"]
    )
    {{
        double size = 2.0
        bool physics:collisionEnabled = true
        rel material:binding = </World/Materials/AlluvialGround>
        double3 xformOp:translate = (0.0, -0.25, 0.0)
        quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
        float3 xformOp:scale = (60.0, 0.25, 50.0)
        uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
    }}

    def Cube "TestWaterSurface" (
        prepend apiSchemas = ["MaterialBindingAPI"]
    )
    {{
        double size = 2.0
        rel material:binding = </World/Materials/GreatBath_Water>
        double3 xformOp:translate = (0.0, 0.35, 0.0)
        quatf xformOp:orient = (1.0, 0.0, 0.0, 0.0)
        float3 xformOp:scale = (6.0, 0.02, 3.5)
        uniform token[] xformOpOrder = ["xformOp:translate", "xformOp:orient", "xformOp:scale"]
    }}

    def Scope "Prototypes"
    {{
        def Xform "PillarProto" (
            prepend references = @./kit_brick_pillar.usda@
        )
        {{
        }}
    }}

    def PointInstancer "PillarGrid500"
    {{
        rel prototypes = [</World/Prototypes/PillarProto>]
        int[] protoIndices = [{", ".join(proto_indices)}]
        point3f[] positions = [{", ".join(positions)}]
        quatf[] orientations = [{", ".join(orientations)}]
        float3[] scales = [{", ".join(scales)}]
    }}
}}
""",
        encoding="utf-8",
    )
    print(f"Generated {len(positions)}-instance benchmark stage: {OUT_STAGE}")


if __name__ == "__main__":
    main()
