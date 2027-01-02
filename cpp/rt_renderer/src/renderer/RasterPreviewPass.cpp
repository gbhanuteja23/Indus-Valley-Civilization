#include "renderer/RasterPreviewPass.h"

#include "core/Logger.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace RealityTransformer {

std::optional<RasterPreviewPass> RasterPreviewPass::Create(
    uint32_t width,
    uint32_t height,
    const std::filesystem::path& shadersDir)
{
    const uint32_t safeW = std::max(width, 1u);
    const uint32_t safeH = std::max(height, 1u);

    const std::filesystem::path rasterDir = shadersDir / "raster";
    ShaderPreprocessOptions opts;
    opts.includeDirs = { shadersDir, shadersDir / "common" };
    std::string err;

    auto pbr = Shader::CreateFromFiles(rasterDir / "pbr_preview.vert", rasterDir / "pbr_preview.frag", opts, &err);
    if (!pbr || !pbr->IsValid()) {
        Logger::Error("RasterPreviewPass", "Failed to compile pbr_preview shader: " + err);
        return std::nullopt;
    }

    auto water = Shader::CreateFromFiles(rasterDir / "pbr_preview.vert", rasterDir / "water_great_bath.frag", opts, &err);
    if (!water || !water->IsValid()) {
        Logger::Error("RasterPreviewPass", "Failed to compile water_great_bath shader: " + err);
        return std::nullopt;
    }

    auto sky = Shader::CreateFromFiles(rasterDir / "sky_gradient.vert", rasterDir / "sky_gradient.frag", opts, &err);
    if (!sky || !sky->IsValid()) {
        Logger::Error("RasterPreviewPass", "Failed to compile sky_gradient shader: " + err);
        return std::nullopt;
    }

    auto wire = Shader::CreateFromFiles(rasterDir / "pbr_preview.vert", rasterDir / "wireframe.frag", opts, &err);
    if (!wire || !wire->IsValid()) {
        Logger::Error("RasterPreviewPass", "Failed to compile wireframe shader: " + err);
        return std::nullopt;
    }

    const std::filesystem::path postDir = shadersDir / "post";
    auto ssao = Shader::CreateFromFiles(postDir / "fullscreen.vert", postDir / "ssao_apply.frag", opts, &err);
    if (!ssao || !ssao->IsValid()) {
        Logger::Error("RasterPreviewPass", "Failed to compile ssao_apply shader: " + err);
        return std::nullopt;
    }

    // Attachment 0: HDR scene radiance (RGBA32F); Attachment 1: world-ray distance (R32F) for Great Bath water absorption
    FramebufferSpec fbSpec;
    fbSpec.width = safeW;
    fbSpec.height = safeH;
    fbSpec.colorAttachments = {
        { TextureFormat::RGBA32F, TextureFilter::Linear },
        { TextureFormat::R32F,    TextureFilter::Nearest }
    };
    fbSpec.hasDepthStencil = true;
    fbSpec.depthFormat = TextureFormat::Depth24Stencil8;

    auto fbo = Framebuffer::Create(fbSpec);
    FramebufferSpec snapSpec = fbSpec;
    snapSpec.hasDepthStencil = false;
    auto refractFBO = Framebuffer::Create(snapSpec);

    const std::array<uint8_t, 4> whitePx = { 255u, 255u, 255u, 255u };
    const std::array<uint8_t, 4> flatNormPx = { 128u, 128u, 255u, 255u };
    TextureSpec pxSpec;
    pxSpec.width = 1;
    pxSpec.height = 1;
    pxSpec.format = TextureFormat::RGBA8;
    pxSpec.minFilter = TextureFilter::Nearest;
    pxSpec.magFilter = TextureFilter::Nearest;
    pxSpec.wrap = TextureWrap::Repeat;
    auto whiteTex = Texture2D::Create(pxSpec, whitePx.data());
    auto normTex = Texture2D::Create(pxSpec, flatNormPx.data());

    auto camUBO = UBO::Create(sizeof(CameraUBO), nullptr);
    auto objUBO = UBO::Create(sizeof(RasterObjectUBO), nullptr);
    auto solarUBO = UBO::Create(sizeof(SolarAtmosphereUBO), nullptr);
    RasterInstanceGPU dummyInst{};
    auto instSSBO = SSBO::Create(sizeof(RasterInstanceGPU), &dummyInst, BufferUsage::Dynamic);
    auto emptyVAO = VertexArray::Create();

    if (!fbo || !fbo->IsComplete() || !refractFBO || !refractFBO->IsComplete() || !whiteTex || !normTex ||
        !camUBO || !objUBO || !solarUBO || !instSSBO || !emptyVAO) {
        Logger::Error("RasterPreviewPass", "Failed to allocate GPU resources");
        return std::nullopt;
    }

    RasterPreviewPass pass;
    pass.m_PBRShader = std::move(*pbr);
    pass.m_WaterShader = std::move(*water);
    pass.m_SkyShader = std::move(*sky);
    pass.m_WireShader = std::move(*wire);
    pass.m_SSAOShader = std::move(*ssao);
    pass.m_Framebuffer = std::move(*fbo);
    pass.m_RefractSnapshotFBO = std::move(*refractFBO);
    pass.m_FallbackWhiteTex = std::move(*whiteTex);
    pass.m_FallbackNormalTex = std::move(*normTex);
    pass.m_CameraUBO = std::move(*camUBO);
    pass.m_ObjectUBO = std::move(*objUBO);
    pass.m_SolarUBO = std::move(*solarUBO);
    pass.m_InstanceSSBO = std::move(*instSSBO);
    pass.m_EmptyVAO = std::move(*emptyVAO);
    pass.m_Width = safeW;
    pass.m_Height = safeH;
    pass.m_ZeroSized = (width == 0u || height == 0u);
    return pass;
}

void RasterPreviewPass::Resize(uint32_t width, uint32_t height) {
    if (width == 0u || height == 0u) {
        m_ZeroSized = true;
        return;
    }
    m_ZeroSized = false;
    if (width == m_Width && height == m_Height) {
        return;
    }
    m_Framebuffer.Resize(width, height);
    m_RefractSnapshotFBO.Resize(width, height);
    m_Width = width;
    m_Height = height;
}

void RasterPreviewPass::Render(Scene& scene, bool wireframe) {
    if (!IsValid() || m_ZeroSized) {
        return;
    }

    scene.UpdateTransforms();

    CameraUBO camData{};
    camData.view = scene.camera.GetView();
    camData.projection = scene.camera.GetProjection();
    camData.invView = scene.camera.GetInvView();
    camData.invProjection = scene.camera.GetInvProjection();
    const glm::vec3 camPos = scene.camera.GetPosition();
    camData.position_fov = glm::vec4(camPos, glm::radians(scene.camera.GetFovDegrees()));
    camData.near_far_aspect_pad = glm::vec4(
        scene.camera.GetNearPlane(),
        scene.camera.GetFarPlane(),
        scene.camera.GetAspectRatio(),
        0.0f);
    m_CameraUBO.Upload(camData);

    // Evaluate 27.32°N Mohenjo-daro solar ephemeris when enabled on Scene environment
    const SolarEphemerisState solarState = SolarEphemeris::Evaluate(scene.environment.solar);
    const SolarAtmosphereUBO solarUBOData = SolarEphemeris::PackUBO(scene.environment.solar, solarState);
    m_SolarUBO.Upload(solarUBOData);

    glm::vec3 activeZenith = scene.environment.skyZenithColor;
    glm::vec3 activeHorizon = scene.environment.skyHorizonColor;
    glm::vec3 activeGround = scene.environment.groundColor;
    if (scene.environment.solar.enabled) {
        activeZenith = solarState.skyZenithColor;
        activeHorizon = solarState.skyHorizonColor;
        activeGround = solarState.groundBounceColor;
    }

    // Find an emissive entity to serve as a scene-aware key light, else fallback upper-right studio light
    glm::vec3 keyLightPos(2.5f, 4.5f, 3.0f);
    glm::vec3 keyLightColor(1.0f, 0.98f, 0.94f);
    float keyLightInt = 5.0f;
    for (const auto& ent : scene.entities) {
        if (!ent.visible || ent.materialIndex < 0 ||
            static_cast<size_t>(ent.materialIndex) >= scene.materials.size()) {
            continue;
        }
        const Material& mat = scene.materials[static_cast<size_t>(ent.materialIndex)];
        if (mat.IsEmissive()) {
            glm::vec3 worldPos(ent.transform.GetWorldMatrix()[3]);
            if (ent.meshIndex >= 0 && static_cast<size_t>(ent.meshIndex) < scene.meshes.size()) {
                const glm::vec3 localCenter = scene.meshes[static_cast<size_t>(ent.meshIndex)].localBounds.Center();
                worldPos = glm::vec3(ent.transform.GetWorldMatrix() * glm::vec4(localCenter, 1.0f));
            }
            keyLightPos = worldPos;
            keyLightColor = mat.emissionColor;
            keyLightInt = std::clamp(mat.emissionStrength * 0.45f, 1.5f, 12.0f);
            break;
        }
    }

    const glm::vec4 skyZenithInt(activeZenith, scene.environment.intensity);
    const glm::vec4 skyHorizonType(
        activeHorizon,
        scene.environment.type == EnvironmentType::SolidColor ? 1.0f : 0.0f);
    const glm::vec4 groundColor(activeGround, 1.0f);

    m_Framebuffer.Bind();
    glViewport(0, 0, static_cast<GLsizei>(m_Width), static_cast<GLsizei>(m_Height));
    const float clearColor0[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const float clearRayDist[4] = { 1e6f, 0.0f, 0.0f, 0.0f };
    glClearBufferfv(GL_COLOR, 0, clearColor0);
    glClearBufferfv(GL_COLOR, 1, clearRayDist);
    glClear(GL_DEPTH_BUFFER_BIT);

    m_CameraUBO.BindBase(0);
    m_SolarUBO.BindBase(4);

    // 1. Background sky/solid fullscreen pass
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    m_SkyShader.Bind();
    m_SkyShader.SetVec4("u_SkyZenithIntensity", skyZenithInt);
    m_SkyShader.SetVec4("u_SkyHorizonType", skyHorizonType);
    m_SkyShader.SetVec4("u_GroundColor", groundColor);
    m_EmptyVAO.Bind();
    glDrawArrays(GL_TRIANGLES, 0, 3);
    VertexArray::Unbind();
    Shader::Unbind();

    // 2. Partition visible entities into hardware-instanced opaque batches and Great Bath shallow-water entities
    struct EntitySortItem {
        int32_t meshIdx;
        int32_t matIdx;
        uint32_t entityIdx;
    };
    std::vector<EntitySortItem> opaqueItems;
    std::vector<uint32_t> waterEntities;
    opaqueItems.reserve(scene.entities.size());

    for (uint32_t entityIdx = 0; entityIdx < static_cast<uint32_t>(scene.entities.size()); ++entityIdx) {
        const Entity& ent = scene.entities[entityIdx];
        if (!ent.visible || ent.meshIndex < 0 || static_cast<size_t>(ent.meshIndex) >= scene.meshes.size()) {
            continue;
        }
        Mesh& mesh = scene.meshes[static_cast<size_t>(ent.meshIndex)];
        if (mesh.vertices.empty() || mesh.indices.empty()) {
            continue;
        }
        if (!mesh.EnsureGPUUploaded() || mesh.GetVAO() == nullptr) {
            continue;
        }
        const int32_t effMatIdx = (ent.materialIndex >= 0 && static_cast<size_t>(ent.materialIndex) < scene.materials.size())
            ? ent.materialIndex
            : -1;
        if (!wireframe && effMatIdx >= 0 &&
            (scene.materials[static_cast<size_t>(effMatIdx)].flags & MaterialFlags::ShallowWater) != 0u) {
            waterEntities.push_back(entityIdx);
            continue;
        }
        opaqueItems.push_back(EntitySortItem{ ent.meshIndex, effMatIdx, entityIdx });
    }

    std::sort(opaqueItems.begin(), opaqueItems.end(), [](const EntitySortItem& a, const EntitySortItem& b) {
        if (a.matIdx != b.matIdx) return a.matIdx < b.matIdx;
        if (a.meshIdx != b.meshIdx) return a.meshIdx < b.meshIdx;
        return a.entityIdx < b.entityIdx;
    });

    m_InstanceScratch.clear();
    m_InstanceScratch.reserve(opaqueItems.size() + waterEntities.size());
    for (const auto& item : opaqueItems) {
        const Entity& ent = scene.entities[item.entityIdx];
        const uint32_t matFlags = (item.matIdx >= 0)
            ? scene.materials[static_cast<size_t>(item.matIdx)].flags
            : 0u;
        RasterInstanceGPU inst{};
        inst.model = ent.transform.GetWorldMatrix();
        inst.normalMatrix = glm::mat4(ent.transform.GetNormalMatrix());
        inst.objectMeta = glm::uvec4(
            static_cast<uint32_t>(std::max(0, item.matIdx)),
            ent.id,
            matFlags,
            0u);
        // Inherit skeletal rig animation parameters from root agent entity (Citizen / Playable Avatar / Zebu)
        glm::vec4 anim = ent.animParams;
        int32_t pIdx = ent.parentIndex;
        int guard = 0;
        while (anim.z < 0.5f && pIdx >= 0 && static_cast<size_t>(pIdx) < scene.entities.size() && guard++ < 4) {
            const Entity& pEnt = scene.entities[static_cast<size_t>(pIdx)];
            if (pEnt.animParams.z >= 0.5f) {
                anim = pEnt.animParams;
                break;
            }
            pIdx = pEnt.parentIndex;
        }
        inst.animParams = anim;
        m_InstanceScratch.push_back(inst);
    }

    if (!m_InstanceScratch.empty()) {
        m_InstanceSSBO.Upload(std::span<const RasterInstanceGPU>(m_InstanceScratch));
    }

    // 3. Opaque hardware-instanced PBR geometry pass (`glDrawElementsInstanced`)
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);

    if (wireframe) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        m_WireShader.Bind();
        m_WireShader.SetVec4("u_WireColor", glm::vec4(0.25f, 0.92f, 0.88f, 1.0f));
        m_WireShader.SetInt("u_UseInstancing", 1);
    } else {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        m_PBRShader.Bind();
        m_PBRShader.SetVec4("u_SkyZenithIntensity", skyZenithInt);
        m_PBRShader.SetVec4("u_SkyHorizonType", skyHorizonType);
        m_PBRShader.SetVec4("u_GroundColor", groundColor);
        m_PBRShader.SetVec4("u_KeyLightPosInt", glm::vec4(keyLightPos, keyLightInt));
        m_PBRShader.SetVec4("u_KeyLightColor", glm::vec4(keyLightColor, 1.0f));
        m_PBRShader.SetInt("u_AlbedoTex", 0);
        m_PBRShader.SetInt("u_NormalTex", 1);
        m_PBRShader.SetInt("u_RoughnessTex", 2);
        m_PBRShader.SetInt("u_UseInstancing", 1);
    }

    m_ObjectUBO.BindBase(3);
    m_InstanceSSBO.BindBase(5);

    m_LastDrawCalls = 0;
    m_LastInstanceCount = static_cast<uint32_t>(opaqueItems.size());

    const Material defaultMat{};
    size_t cursor = 0;
    while (cursor < opaqueItems.size()) {
        const int32_t batchMeshIdx = opaqueItems[cursor].meshIdx;
        const int32_t batchMatIdx = opaqueItems[cursor].matIdx;
        size_t batchEnd = cursor + 1;
        while (batchEnd < opaqueItems.size() &&
               opaqueItems[batchEnd].meshIdx == batchMeshIdx &&
               opaqueItems[batchEnd].matIdx == batchMatIdx) {
            ++batchEnd;
        }
        const GLsizei instanceCount = static_cast<GLsizei>(batchEnd - cursor);
        const int baseOffset = static_cast<int>(cursor);

        // Upload first instance into UBO binding 3 to keep legacy RasterObjectUBO valid
        RasterObjectUBO firstObj{};
        firstObj.model = m_InstanceScratch[cursor].model;
        firstObj.normalMatrix = m_InstanceScratch[cursor].normalMatrix;
        firstObj.objectMeta = m_InstanceScratch[cursor].objectMeta;
        m_ObjectUBO.Upload(firstObj);

        if (wireframe) {
            m_WireShader.SetInt("u_InstanceBaseOffset", baseOffset);
        } else {
            const Material& mat = (batchMatIdx >= 0 && static_cast<size_t>(batchMatIdx) < scene.materials.size())
                ? scene.materials[static_cast<size_t>(batchMatIdx)]
                : defaultMat;

            float hasAlbedoTex = 0.0f;
            if (mat.albedoTextureIndex >= 0 &&
                static_cast<size_t>(mat.albedoTextureIndex) < scene.textures.size() &&
                scene.textures[static_cast<size_t>(mat.albedoTextureIndex)].IsValid()) {
                scene.textures[static_cast<size_t>(mat.albedoTextureIndex)].Bind(0);
                hasAlbedoTex = 1.0f;
            } else {
                m_FallbackWhiteTex.Bind(0);
            }

            float hasNormalTex = 0.0f;
            if (mat.normalTextureIndex >= 0 &&
                static_cast<size_t>(mat.normalTextureIndex) < scene.textures.size() &&
                scene.textures[static_cast<size_t>(mat.normalTextureIndex)].IsValid()) {
                scene.textures[static_cast<size_t>(mat.normalTextureIndex)].Bind(1);
                hasNormalTex = 1.0f;
            } else {
                m_FallbackNormalTex.Bind(1);
            }

            float hasRoughTex = 0.0f;
            if (mat.metallicRoughnessTextureIndex >= 0 &&
                static_cast<size_t>(mat.metallicRoughnessTextureIndex) < scene.textures.size() &&
                scene.textures[static_cast<size_t>(mat.metallicRoughnessTextureIndex)].IsValid()) {
                scene.textures[static_cast<size_t>(mat.metallicRoughnessTextureIndex)].Bind(2);
                hasRoughTex = 1.0f;
            } else {
                m_FallbackWhiteTex.Bind(2);
            }

            m_PBRShader.SetInt("u_InstanceBaseOffset", baseOffset);
            m_PBRShader.SetVec4("u_AlbedoRoughness", glm::vec4(mat.albedo, mat.roughness));
            m_PBRShader.SetVec4("u_EmissionStrength", glm::vec4(mat.emissionColor, mat.emissionStrength));
            m_PBRShader.SetVec4("u_PBRParams", glm::vec4(mat.metallic, mat.ior, mat.transmission, hasAlbedoTex));
            m_PBRShader.SetVec4("u_TexMapFlags", glm::vec4(hasNormalTex, hasRoughTex, 0.0f, 0.0f));
        }

        const Mesh& mesh = scene.meshes[static_cast<size_t>(batchMeshIdx)];
        mesh.GetVAO()->Bind();
        glDrawElementsInstanced(
            GL_TRIANGLES,
            static_cast<GLsizei>(mesh.GetIndexCount()),
            GL_UNSIGNED_INT,
            nullptr,
            instanceCount);
        ++m_LastDrawCalls;
        cursor = batchEnd;
    }

    // 3.5. Fast 8-Tap Screen-Space Ambient Occlusion (SSAO) Contact-Shadow Pass
    if (!wireframe && !opaqueItems.empty()) {
        const GLint bw = static_cast<GLint>(m_Width);
        const GLint bh = static_cast<GLint>(m_Height);
        const GLuint srcFbo = m_Framebuffer.GetID();
        const GLuint dstFbo = m_RefractSnapshotFBO.GetID();

        glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT0);
        glNamedFramebufferDrawBuffer(dstFbo, GL_COLOR_ATTACHMENT0);
        glBlitNamedFramebuffer(srcFbo, dstFbo, 0, 0, bw, bh, 0, 0, bw, bh, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT1);
        glNamedFramebufferDrawBuffer(dstFbo, GL_COLOR_ATTACHMENT1);
        glBlitNamedFramebuffer(srcFbo, dstFbo, 0, 0, bw, bh, 0, 0, bw, bh, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT0);
        const GLenum mainDrawBufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glNamedFramebufferDrawBuffers(srcFbo, 2, mainDrawBufs);

        m_Framebuffer.Bind();
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        m_SSAOShader.Bind();
        m_SSAOShader.SetInt("u_ColorTex", 0);
        m_SSAOShader.SetInt("u_RayDistTex", 1);
        m_SSAOShader.SetVec4("u_ViewportDims", glm::vec4(
            static_cast<float>(m_Width),
            static_cast<float>(m_Height),
            1.0f / static_cast<float>(m_Width),
            1.0f / static_cast<float>(m_Height)));
        m_RefractSnapshotFBO.GetColorAttachment(0).Bind(0);
        m_RefractSnapshotFBO.GetColorAttachment(1).Bind(1);
        m_EmptyVAO.Bind();
        glDrawArrays(GL_TRIANGLES, 0, 3);
        VertexArray::Unbind();
        Shader::Unbind();
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
    }

    // 4. Great Bath Shallow-Water Pass (DSA glBlitNamedFramebuffer snapshot -> WSLg D3D12 safe!)
    if (!wireframe && !waterEntities.empty()) {
        const GLint bw = static_cast<GLint>(m_Width);
        const GLint bh = static_cast<GLint>(m_Height);
        const GLuint srcFbo = m_Framebuffer.GetID();
        const GLuint dstFbo = m_RefractSnapshotFBO.GetID();

        glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT0);
        glNamedFramebufferDrawBuffer(dstFbo, GL_COLOR_ATTACHMENT0);
        glBlitNamedFramebuffer(srcFbo, dstFbo, 0, 0, bw, bh, 0, 0, bw, bh, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        if (opaqueItems.empty()) {
            glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT1);
            glNamedFramebufferDrawBuffer(dstFbo, GL_COLOR_ATTACHMENT1);
            glBlitNamedFramebuffer(srcFbo, dstFbo, 0, 0, bw, bh, 0, 0, bw, bh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }

        glNamedFramebufferReadBuffer(srcFbo, GL_COLOR_ATTACHMENT0);
        const GLenum mainDrawBufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glNamedFramebufferDrawBuffers(srcFbo, 2, mainDrawBufs);

        m_Framebuffer.Bind();
        glDepthMask(GL_FALSE);
        m_WaterShader.Bind();
        m_WaterShader.SetInt("u_UseInstancing", 0);
        m_WaterShader.SetInt("u_InstanceBaseOffset", 0);
        m_WaterShader.SetVec4("u_SkyZenithIntensity", skyZenithInt);
        m_WaterShader.SetVec4("u_SkyHorizonType", skyHorizonType);
        m_WaterShader.SetVec4("u_GroundColor", groundColor);
        m_WaterShader.SetVec4("u_KeyLightPosInt", glm::vec4(keyLightPos, keyLightInt));
        m_WaterShader.SetVec4("u_KeyLightColor", glm::vec4(keyLightColor, 1.0f));
        m_WaterShader.SetVec4("u_ViewportDims", glm::vec4(
            static_cast<float>(m_Width),
            static_cast<float>(m_Height),
            1.0f / static_cast<float>(m_Width),
            1.0f / static_cast<float>(m_Height)));
        m_WaterShader.SetInt("u_SceneColorTex", 0);
        m_WaterShader.SetInt("u_SceneRayDistTex", 1);
        m_RefractSnapshotFBO.GetColorAttachment(0).Bind(0);
        m_RefractSnapshotFBO.GetColorAttachment(1).Bind(1);

        for (uint32_t entityIdx : waterEntities) {
            const Entity& ent = scene.entities[entityIdx];
            const Material& mat = (ent.materialIndex >= 0 && static_cast<size_t>(ent.materialIndex) < scene.materials.size())
                ? scene.materials[static_cast<size_t>(ent.materialIndex)]
                : defaultMat;

            RasterObjectUBO objData{};
            objData.model = ent.transform.GetWorldMatrix();
            objData.normalMatrix = glm::mat4(ent.transform.GetNormalMatrix());
            objData.objectMeta = glm::uvec4(
                static_cast<uint32_t>(std::max(0, ent.materialIndex)),
                ent.id,
                mat.flags,
                0u);
            m_ObjectUBO.Upload(objData);

            m_WaterShader.SetVec4("u_WaterTintDensity", glm::vec4(mat.albedo, std::max(mat.absorptionDensity, 0.45f)));

            const Mesh& mesh = scene.meshes[static_cast<size_t>(ent.meshIndex)];
            mesh.GetVAO()->Bind();
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.GetIndexCount()), GL_UNSIGNED_INT, nullptr);
            ++m_LastDrawCalls;
            ++m_LastInstanceCount;
        }
        glDepthMask(GL_TRUE);
    }

    // Restore spotless GL state
    if (wireframe) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    glBindTextureUnit(0, 0);
    glBindTextureUnit(1, 0);
    glBindTextureUnit(2, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, 0);
    glBindBufferBase(GL_UNIFORM_BUFFER, 4, 0);
    VertexArray::Unbind();
    Shader::Unbind();
    Framebuffer::Unbind();
}

const Texture2D& RasterPreviewPass::GetOutputTexture() const {
    return m_Framebuffer.GetColorAttachment(0);
}

} // namespace RealityTransformer
