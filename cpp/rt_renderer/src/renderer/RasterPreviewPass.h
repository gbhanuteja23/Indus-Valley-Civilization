#pragma once

#include "pathtracer/GPUStructs.h"
#include "rhi/Buffer.h"
#include "rhi/Framebuffer.h"
#include "rhi/Shader.h"
#include "rhi/Texture2D.h"
#include "rhi/VertexArray.h"
#include "scene/Scene.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace RealityTransformer {

class RasterPreviewPass {
public:
    RasterPreviewPass() = default;

    static std::optional<RasterPreviewPass> Create(
        uint32_t width,
        uint32_t height,
        const std::filesystem::path& shadersDir);

    void Resize(uint32_t width, uint32_t height);
    void Render(Scene& scene, bool wireframe = false);

    const Texture2D& GetOutputTexture() const;
    uint32_t GetWidth() const noexcept { return m_Width; }
    uint32_t GetHeight() const noexcept { return m_Height; }
    uint32_t GetLastInstancedDrawCalls() const noexcept { return m_LastDrawCalls; }
    uint32_t GetLastRenderedInstances() const noexcept { return m_LastInstanceCount; }

    bool IsValid() const noexcept {
        return m_PBRShader.IsValid() &&
               m_WaterShader.IsValid() &&
               m_SkyShader.IsValid() &&
               m_WireShader.IsValid() &&
               m_Framebuffer.IsValid() &&
               m_RefractColorTex.IsValid() &&
               m_RefractDepthTex.IsValid() &&
               m_FallbackWhiteTex.IsValid() &&
               m_FallbackNormalTex.IsValid() &&
               m_CameraUBO.IsValid() &&
               m_ObjectUBO.IsValid() &&
               m_SolarUBO.IsValid() &&
               m_InstanceSSBO.IsValid() &&
               m_EmptyVAO.IsValid();
    }

private:
    Shader m_PBRShader;
    Shader m_WaterShader;
    Shader m_SkyShader;
    Shader m_WireShader;
    Framebuffer m_Framebuffer;
    Texture2D m_RefractColorTex;
    Texture2D m_RefractDepthTex;
    Texture2D m_FallbackWhiteTex;
    Texture2D m_FallbackNormalTex;
    UBO m_CameraUBO;
    UBO m_ObjectUBO;
    UBO m_SolarUBO;
    SSBO m_InstanceSSBO;
    VertexArray m_EmptyVAO;

    std::vector<RasterInstanceGPU> m_InstanceScratch;

    uint32_t m_Width = 0;
    uint32_t m_Height = 0;
    uint32_t m_LastDrawCalls = 0;
    uint32_t m_LastInstanceCount = 0;
    bool m_ZeroSized = false;
};

} // namespace RealityTransformer
