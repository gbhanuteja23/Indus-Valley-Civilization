#include "core/Application.h"
#include "core/Input.h"
#include "core/Logger.h"
#include "core/Window.h"
#include "editor/ControlsPanel.h"
#include "editor/ImGuiLayer.h"
#include "editor/MaterialEditorPanel.h"
#include "editor/MohenjoDaroMapOverlay.h"
#include "editor/StageFileDialog.h"
#include "editor/StagePanel.h"
#include "editor/TelemetryPanel.h"
#include "editor/ViewportPanel.h"
#include "editor/WorldModelPanel.h"
#include "pathtracer/PathTracer.h"
#include "renderer/ViewportRenderer.h"
#include "rhi/Buffer.h"
#include "rhi/ComputeShader.h"
#include "rhi/Framebuffer.h"
#include "rhi/GLCheck.h"
#include "rhi/Shader.h"
#include "rhi/Texture2D.h"
#include "rhi/VertexArray.h"
#include "scene/BuiltinScenes.h"
#include "scene/Scene.h"
#include "stage/StageManager.h"
#include "worldmodel/WorldModelBridge.h"

#include "rt_infer/world_model_runner.hpp"
#include "rt_sim/ivc_mohenjo_daro_env.hpp"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

struct CLIOptions {
    bool showHelp = false;
    bool verifyOnly = false;
    bool headless = false;
    bool forceVisible = false;
    bool resetLayout = false;
    bool widthExplicit = false;
    bool heightExplicit = false;
    bool modeExplicit = false;
    uint64_t maxFrames = 0;
    uint32_t width = 1280;
    uint32_t height = 720;
    uint32_t samplesPerFrame = 2;
    uint32_t presetArg = 0;
    std::optional<float> solarHourArg;
    std::string sceneArg = "cornell";
    std::string modeArg = "pathtraced";
    std::string screenshotArg;
    std::string onnxArg;
    std::string pilotArg;
    std::string replayArg;
    std::string regimeArg = "hifi";
    std::string layoutIniArg;
    std::string stageArg;
    std::string bridgeHostArg = "127.0.0.1";
    uint16_t bridgePort = rt::usd::kDefaultBridgePort;
    bool parseError = false;
    std::string errorMsg;
};

bool ParseStrictUnsigned(const char* raw, uint64_t& out) {
    if (raw == nullptr || raw[0] == '\0') {
        return false;
    }
    const std::string_view sv(raw);
    for (char c : sv) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    try {
        size_t pos = 0;
        const unsigned long long val = std::stoull(std::string(sv), &pos, 10);
        if (pos != sv.size()) {
            return false;
        }
        out = static_cast<uint64_t>(val);
        return true;
    } catch (...) {
        return false;
    }
}

void PrintUsage() {
    std::cout
        << "RealityTransformer Studio (OpenGL 4.6 PBR / Compute Path Tracer + World Model)\n"
        << "Usage: RealityTransformer [options]\n"
        << "  --help                 Show this help message and exit\n"
        << "  --verify-only          Run headless Core + OpenGL 4.6 RHI smoke verification\n"
        << "  --headless             Create a hidden GLFW window (no GUI swap)\n"
        << "  --visible              Force a visible window (even with --verify-only)\n"
        << "  --frames <N>           Render N frames (>= 0) and exit cleanly\n"
        << "  --width <W>            Viewport width (default: 1280)\n"
        << "  --height <H>           Viewport height (default: 720)\n"
        << "  --samples <S>          Path-tracer samples per frame (default: 2)\n"
        << "  --scene <name>         cornell | pbr_showcase | ivc_live | worldmodel_live | hal_tejas_live | worldmodel_replay\n"
        << "  --stage <path.usda>    Load an OpenUSD (.usda) stage directly into Viewport\n"
        << "  --mode <mode>          pathtraced | raster | albedo | normal | heatmap\n"
        << "  --preset <1..5>        Mohenjo-daro preset (1=FreeFly, 2=StreetWalk, 3=GreatBath PT, 4=Pashupati PT, 5=Playable Avatar)\n"
        << "  --solar-hour <H>       Solar clock hour [0..24) at 27.32N latitude (e.g. 6.5, 11.5, 17.5)\n"
        << "  --onnx <path>          ONNX Policy / World Model path (ivc_live / worldmodel_live / hal_tejas_live)\n"
        << "  --pilot <path>         ONNX Neural Pilot path (for hal_tejas_live)\n"
        << "  --replay <path>        Ghost trajectory JSON path (for worldmodel_replay)\n"
        << "  --regime <r>           nominal | hifi (for worldmodel_live, default: hifi)\n"
        << "  --bridge-host <ip>     Python State Bridge UDP bind host (default: 127.0.0.1; use 0.0.0.0 for WSL2<->Windows)\n"
        << "  --bridge-port <port>   Python State Bridge UDP port (default: 5555)\n"
        << "  --layout-ini <path>    ImGui layout persistence file (default: <exe_dir>/studio_layout.ini)\n"
        << "  --reset-layout         Reset interactive Studio panel layout to defaults\n"
        << "  --screenshot <path>    Export final rendered viewport to PPM\n";
}

CLIOptions ParseCLI(int argc, char** argv) {
    CLIOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--help" || arg == "-h") {
            opts.showHelp = true;
        } else if (arg == "--verify-only") {
            opts.verifyOnly = true;
        } else if (arg == "--headless") {
            opts.headless = true;
        } else if (arg == "--visible") {
            opts.forceVisible = true;
        } else if (arg == "--reset-layout") {
            opts.resetLayout = true;
        } else if (arg == "--frames") {
            if (i + 1 >= argc) {
                opts.parseError = true;
                opts.errorMsg = "--frames requires a non-negative integer argument";
                return opts;
            }
            if (!ParseStrictUnsigned(argv[++i], opts.maxFrames)) {
                opts.parseError = true;
                opts.errorMsg = "Invalid non-negative integer for --frames";
                return opts;
            }
        } else if (arg == "--width" || arg == "--height" || arg == "--samples" || arg == "--bridge-port" || arg == "--preset") {
            if (i + 1 >= argc) {
                opts.parseError = true;
                opts.errorMsg = std::string(arg) + " requires a positive integer argument";
                return opts;
            }
            uint64_t v = 0;
            if (!ParseStrictUnsigned(argv[++i], v) || v == 0) {
                opts.parseError = true;
                opts.errorMsg = std::string("Invalid positive integer for ") + std::string(arg);
                return opts;
            }
            if (arg == "--width") {
                opts.width = static_cast<uint32_t>(v);
                opts.widthExplicit = true;
            } else if (arg == "--height") {
                opts.height = static_cast<uint32_t>(v);
                opts.heightExplicit = true;
            } else if (arg == "--bridge-port") {
                if (v > 65535u) {
                    opts.parseError = true;
                    opts.errorMsg = "--bridge-port must be in range 1..65535";
                    return opts;
                }
                opts.bridgePort = static_cast<uint16_t>(v);
            } else if (arg == "--preset") {
                if (v < 1u || v > 5u) {
                    opts.parseError = true;
                    opts.errorMsg = "--preset must be 1, 2, 3, 4, or 5";
                    return opts;
                }
                opts.presetArg = static_cast<uint32_t>(v);
            } else {
                opts.samplesPerFrame = static_cast<uint32_t>(v);
            }
        } else if (arg == "--solar-hour") {
            if (i + 1 >= argc) {
                opts.parseError = true;
                opts.errorMsg = "--solar-hour requires a floating-point hour argument";
                return opts;
            }
            try {
                const float sh = std::stof(std::string(argv[++i]));
                if (!std::isfinite(sh)) {
                    opts.parseError = true;
                    opts.errorMsg = "Invalid number for --solar-hour";
                    return opts;
                }
                opts.solarHourArg = sh;
            } catch (...) {
                opts.parseError = true;
                opts.errorMsg = "Invalid number for --solar-hour";
                return opts;
            }
        } else if (arg == "--scene" || arg == "--mode" || arg == "--screenshot" ||
                   arg == "--onnx" || arg == "--pilot" || arg == "--replay" || arg == "--regime" ||
                   arg == "--layout-ini" || arg == "--stage" || arg == "--bridge-host") {
            if (i + 1 >= argc) {
                opts.parseError = true;
                opts.errorMsg = std::string(arg) + " requires an argument";
                return opts;
            }
            const std::string val = argv[++i];
            if (arg == "--scene") opts.sceneArg = val;
            else if (arg == "--mode") {
                opts.modeArg = val;
                opts.modeExplicit = true;
            }
            else if (arg == "--screenshot") opts.screenshotArg = val;
            else if (arg == "--onnx") opts.onnxArg = val;
            else if (arg == "--pilot") opts.pilotArg = val;
            else if (arg == "--replay") opts.replayArg = val;
            else if (arg == "--regime") opts.regimeArg = val;
            else if (arg == "--layout-ini") opts.layoutIniArg = val;
            else if (arg == "--stage") opts.stageArg = val;
            else if (arg == "--bridge-host") opts.bridgeHostArg = val;
        } else {
            opts.parseError = true;
            opts.errorMsg = std::string("Unknown argument: ") + std::string(arg);
            return opts;
        }
    }
    return opts;
}

bool WriteTexturePPMTopDown(const std::filesystem::path& path, GLuint texId, int width, int height) {
    if (texId == 0u || width <= 0 || height <= 0) {
        return false;
    }
    const size_t totalBytes = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    std::vector<uint8_t> bottomUp(totalBytes, 0u);
    glGetTextureImage(
        texId,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        static_cast<GLsizei>(bottomUp.size()),
        bottomUp.data());

    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        return false;
    }
    out << "P6\n" << width << " " << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
            const char rgb[3] = {
                static_cast<char>(bottomUp[idx]),
                static_cast<char>(bottomUp[idx + 1]),
                static_cast<char>(bottomUp[idx + 2])
            };
            out.write(rgb, 3);
        }
    }
    return static_cast<bool>(out);
}

RealityTransformer::RenderMode ParseRenderMode(const std::string& modeStr) {
    using RealityTransformer::RenderMode;
    std::string lower = modeStr;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    if (lower == "raster" || lower == "rasterpbr" || lower == "pbr") return RenderMode::RasterPBR;
    if (lower == "albedo" || lower == "albedobuffer") return RenderMode::AlbedoBuffer;
    if (lower == "normal" || lower == "normalbuffer") return RenderMode::NormalBuffer;
    if (lower == "heatmap" || lower == "bvhheatmap") return RenderMode::BVHHeatmap;
    return RenderMode::PathTraced;
}

int RunVerifyOnly(const CLIOptions& opts) {
    using namespace RealityTransformer;

    WindowSpec spec;
    spec.title = "RealityTransformer Verify";
    spec.width = 640;
    spec.height = 480;
    spec.visible = opts.forceVisible;
    spec.vsync = false;
    spec.debugContext = true;

    auto window = Window::Create(spec);
    if (!window.has_value() || !window->IsValid()) {
        Logger::Fatal("Verify", "Failed to initialize OpenGL 4.6 window");
        return 1;
    }

    if (!GLAD_GL_VERSION_4_6) {
        Logger::Fatal("Verify", "OpenGL 4.6 Core is not active");
        return 1;
    }

    if (!GLCheck::VerifyCleanGLState("M1_Startup")) {
        return 1;
    }

    static constexpr const char* kVertSrc = R"(#version 460 core
layout(location = 0) in vec3 aPos;
layout(std140, binding = 0) uniform TestUBO {
    vec4 uColor;
};
out vec4 vColor;
void main() {
    vColor = uColor;
    gl_Position = vec4(aPos, 1.0);
}
)";

    static constexpr const char* kFragSrc = R"(#version 460 core
in vec4 vColor;
out vec4 FragColor;
void main() {
    FragColor = vColor;
}
)";

    static constexpr const char* kCompSrc = R"(#version 460 core
layout(local_size_x = 1, local_size_y = 1, local_size_z = 1) in;
layout(rgba32f, binding = 0) uniform writeonly image2D uOutImage;
layout(std430, binding = 0) buffer OutBuffer {
    uint values[];
};
void main() {
    imageStore(uOutImage, ivec2(0, 0), vec4(0.25, 0.5, 0.75, 1.0));
    values[0] = 0x12345678u;
}
)";

    std::string shaderErr;
    auto shader = Shader::CreateFromSource(kVertSrc, kFragSrc, "m1_smoke.vert", "m1_smoke.frag", {}, &shaderErr);
    if (!shader.has_value()) {
        Logger::Fatal("Verify", "Graphics shader compile/link failed: " + shaderErr);
        return 1;
    }

    auto compute = ComputeShader::CreateFromSource(kCompSrc, "m1_smoke.comp", {}, &shaderErr);
    if (!compute.has_value()) {
        Logger::Fatal("Verify", "Compute shader compile/link failed: " + shaderErr);
        return 1;
    }

    const std::array<glm::vec3, 3> vertices = {
        glm::vec3(-0.5f, -0.5f, 0.0f),
        glm::vec3( 0.5f, -0.5f, 0.0f),
        glm::vec3( 0.0f,  0.5f, 0.0f)
    };
    const std::array<uint32_t, 3> indices = { 0u, 1u, 2u };

    auto vbo = VertexBuffer::Create<glm::vec3>(vertices);
    auto ebo = IndexBuffer::Create(indices);
    auto vao = VertexArray::Create();
    if (!vbo || !ebo || !vao) {
        Logger::Fatal("Verify", "Failed to create VAO/VBO/EBO");
        return 1;
    }

    const std::array<VertexAttribute, 1> attrs = {
        VertexAttribute{ 0, 3, GL_FLOAT, false, 0 }
    };
    vao->AttachVertexBuffer(0, *vbo, sizeof(glm::vec3), attrs);
    vao->AttachIndexBuffer(*ebo);

    const glm::vec4 testColor(0.2f, 0.6f, 0.9f, 1.0f);
    auto ubo = UBO::Create(sizeof(glm::vec4), &testColor);
    uint32_t initVal = 0u;
    auto ssbo = SSBO::Create(sizeof(uint32_t), &initVal);
    auto imageTex = Texture2D::Create(16, 16, TextureFormat::RGBA32F, TextureFilter::Nearest);
    FramebufferSpec fbSpec;
    fbSpec.width = 64;
    fbSpec.height = 64;
    auto fbo = Framebuffer::Create(fbSpec);

    if (!ubo || !ssbo || !imageTex || !fbo || !fbo->IsComplete()) {
        Logger::Fatal("Verify", "Failed to create UBO/SSBO/Texture2D/Framebuffer");
        return 1;
    }

    ssbo->BindBase(0);
    imageTex->BindImage(0, GL_WRITE_ONLY);
    compute->Dispatch(1, 1, 1);
    ComputeShader::Unbind();

    uint32_t readVal = 0u;
    if (!ssbo->ReadBack(0, sizeof(uint32_t), &readVal) || readVal != 0x12345678u) {
        Logger::Fatal("Verify", "SSBO readback mismatch");
        return 1;
    }

    fbo->Bind();
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    ubo->BindBase(0);
    shader->Bind();
    vao->Bind();
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(ebo->GetCount()), GL_UNSIGNED_INT, nullptr);
    VertexArray::Unbind();
    Shader::Unbind();
    Framebuffer::Unbind();

    if (!GLCheck::VerifyCleanGLState("M1_RHI_Smoke", { 0u, 0u, true, true })) {
        Logger::Fatal("Verify", "GL state verification failed after M1 smoke test");
        return 1;
    }

    Logger::Info("Verify", "[PASS] RealityTransformer Core + RHI verification succeeded.");
    return 0;
}

class StudioApplication final : public RealityTransformer::Application {
public:
    StudioApplication(RealityTransformer::ApplicationConfig config, CLIOptions cli)
        : Application(std::move(config)), m_CLI(std::move(cli))
    {
    }

protected:
    bool OnInit() override {
        using namespace RealityTransformer;

        m_RenderMode = ParseRenderMode(m_CLI.modeArg);
        m_PTSettings.samplesPerFrame = m_CLI.samplesPerFrame;
        m_PTSettings.enableDenoiser = true;

        std::string sceneLower = m_CLI.sceneArg;
        std::transform(sceneLower.begin(), sceneLower.end(), sceneLower.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });

        bool loaded = false;
        bool isIvcStage = false;
        std::string stageLabel = "ViewportStage";
        if (sceneLower == "ivc_live" || sceneLower == "ivc" || sceneLower == "mohenjo_daro") {
            const std::filesystem::path ivcStage = ResolveIvcStagePath(m_CLI.stageArg);
            loaded = !ivcStage.empty() && m_StageManager.LoadStageFromUsda(m_Scene, ivcStage);
            m_PlayingWM = false;
            isIvcStage = loaded;
            if (loaded) {
                InitIvcLiveSimulation();
                if (!m_CLI.modeExplicit && m_CLI.presetArg == 0u) {
                    m_RenderMode = RenderMode::RasterPBR;
                }
            }
        } else if (!m_CLI.stageArg.empty()) {
            loaded = m_StageManager.LoadStageFromUsda(m_Scene, m_CLI.stageArg);
            m_PlayingWM = false;
            isIvcStage = loaded && (m_CLI.stageArg.find("mohenjo") != std::string::npos ||
                                    m_CLI.stageArg.find("ivc") != std::string::npos);
        } else if (sceneLower == "pbr_showcase" || sceneLower == "showcase") {
            loaded = BuiltinScenes::LoadPBRShowcase(m_Scene, BuiltinScenes::ResolveDefaultAssetsRoot());
            stageLabel = "PBRShowcase";
        } else if (sceneLower == "worldmodel_live") {
            const bool hiFi = (m_CLI.regimeArg != "nominal");
            loaded = m_WorldModel.InitLive(m_Scene, m_CLI.onnxArg, hiFi, 2026ULL);
            m_PlayingWM = true;
            stageLabel = "RoverPusher3D (Live)";
        } else if (sceneLower == "hal_tejas_live" || sceneLower == "hal_tejas") {
            const bool hiFi = (m_CLI.regimeArg != "nominal");
            loaded = m_WorldModel.InitHalTejasLive(
                m_Scene,
                ResolveTejasOnnxPath(m_CLI.onnxArg, "hal_tejas_hifi_wm.onnx"),
                ResolveTejasOnnxPath(m_CLI.pilotArg, "hal_tejas_pilot.onnx"),
                hiFi,
                2026ULL);
            m_PlayingWM = true;
            stageLabel = "HAL_Tejas_6DOF (Live)";
        } else if (sceneLower == "worldmodel_replay") {
            loaded = m_WorldModel.InitReplay(m_Scene, m_CLI.replayArg);
            m_PlayingWM = false; // Accumulate clean high-SPP path-traced samples on target frame
            stageLabel = "RoverPusher3D (Replay)";
        } else {
            loaded = BuiltinScenes::LoadCornellBox(m_Scene);
            stageLabel = "CornellBox";
        }

        if (!loaded) {
            Logger::Error("Studio", "Failed to load requested scene/stage");
            return false;
        }

        if (m_CLI.stageArg.empty() && !isIvcStage) {
            m_StageManager.CaptureStageFromScene(m_Scene, stageLabel);
        }

        if (m_CLI.solarHourArg.has_value()) {
            m_Scene.environment.solar.enabled = true;
            m_Scene.environment.solar.solarHour = *m_CLI.solarHourArg;
            if (m_IvcEnv) {
                m_IvcEnv->set_solar_hour(*m_CLI.solarHourArg);
                m_IvcEnv->set_auto_advance_solar(false);
                m_IvcAutoSolar = false;
            }
            m_Scene.MarkEnvironmentDirty();
        }

        const uint32_t initW = (GetWindow().GetWidth() > 0u) ? GetWindow().GetWidth() : m_CLI.width;
        const uint32_t initH = (GetWindow().GetHeight() > 0u) ? GetWindow().GetHeight() : m_CLI.height;
        m_Scene.camera.SetViewportSize(initW, initH);
        m_ViewportRenderer = ViewportRenderer::Create(initW, initH, PathTracer::ResolveDefaultShadersDir());
        if (!m_ViewportRenderer || !m_ViewportRenderer->IsValid()) {
            Logger::Error("Studio", "Failed to create ViewportRenderer");
            return false;
        }

        if (isIvcStage) {
            m_IvcHotkeysEnabled = true;
            if (m_CLI.presetArg >= 1u && m_CLI.presetArg <= 5u) {
                ApplyIvcPreset(static_cast<int>(m_CLI.presetArg), /*respectExplicitMode=*/m_CLI.modeExplicit);
            } else if (!m_CLI.modeExplicit) {
                ApplyIvcPreset(1, /*respectExplicitMode=*/false);
            }
        }

        if (!m_CLI.headless) {
            // Resolve default stages & examples bookmark directories
            std::error_code ec;
            const std::filesystem::path exeDir = std::filesystem::path(m_CLI.layoutIniArg).parent_path();
            m_StagesDir = (std::filesystem::is_directory(exeDir / "stages", ec))
                ? (exeDir / "stages")
                : (BuiltinScenes::ResolveDefaultAssetsRoot() / "stages");
            const std::filesystem::path examplesDir = std::filesystem::is_directory(exeDir / "examples", ec)
                ? (exeDir / "examples")
                : std::filesystem::current_path(ec);
            m_StageFileDialog.SetBookmarks(m_StagesDir, examplesDir, std::filesystem::current_path(ec));

            // Auto-start Python State Bridge listener on configured host:port
            m_StageManager.StartStateBridge(m_CLI.bridgeHostArg, m_CLI.bridgePort);

            StageMenuCallbacks stageCb;
            stageCb.onOpenUsda = [this]() {
                m_StageFileDialog.OpenForLoad(m_StagesDir);
            };
            stageCb.onSaveUsda = [this]() {
                std::string defName = m_StageManager.GetStageLabel();
                if (defName.size() < 5 || defName.substr(defName.size() - 5) != ".usda") {
                    defName = "viewport_stage.usda";
                }
                m_StageFileDialog.OpenForSave(m_StagesDir, defName);
            };
            stageCb.onCaptureFromViewport = [this]() {
                m_StageManager.CaptureStageFromScene(m_Scene, "ViewportStage");
                m_StagePanel.ClearSelection();
            };
            stageCb.onNewEmptyStage = [this]() {
                m_PlayingWM = false;
                m_StageManager.NewEmptyStage(m_Scene);
                m_StagePanel.ClearSelection();
            };
            stageCb.onLoadSampleRoverArena = [this]() {
                LoadUsdaIntoViewport(m_StagesDir / "rover_arena.usda");
            };
            stageCb.onLoadSampleZUpRobotics = [this]() {
                LoadUsdaIntoViewport(m_StagesDir / "zup_robotics_test.usda");
            };
            stageCb.onLoadSampleHalTejasAirbase = [this]() {
                LoadUsdaIntoViewport(m_StagesDir / "hal_tejas_airbase.usda");
            };
            stageCb.onLoadBuiltinHalTejasLive = [this]() {
                const bool hiFi = (m_CLI.regimeArg != "nominal");
                if (m_WorldModel.InitHalTejasLive(
                        m_Scene,
                        ResolveTejasOnnxPath(m_CLI.onnxArg, "hal_tejas_hifi_wm.onnx"),
                        ResolveTejasOnnxPath(m_CLI.pilotArg, "hal_tejas_pilot.onnx"),
                        hiFi,
                        2026ULL)) {
                    m_PlayingWM = true;
                    m_StageManager.CaptureStageFromScene(m_Scene, "HAL_Tejas_6DOF (Live)");
                    m_StagePanel.ClearSelection();
                    m_Scene.camera.SetViewportSize(m_ViewportRenderer->GetWidth(), m_ViewportRenderer->GetHeight());
                }
            };
            stageCb.onLoadBuiltinLiveWM = [this]() {
                const bool hiFi = (m_CLI.regimeArg != "nominal");
                if (m_WorldModel.InitLive(m_Scene, m_CLI.onnxArg, hiFi, 2026ULL)) {
                    m_PlayingWM = true;
                    m_StageManager.CaptureStageFromScene(m_Scene, "RoverPusher3D (Live)");
                    m_StagePanel.ClearSelection();
                    m_Scene.camera.SetViewportSize(m_ViewportRenderer->GetWidth(), m_ViewportRenderer->GetHeight());
                }
            };
            stageCb.onLoadBuiltinCornell = [this]() {
                m_PlayingWM = false;
                if (BuiltinScenes::LoadCornellBox(m_Scene)) {
                    m_StageManager.CaptureStageFromScene(m_Scene, "CornellBox");
                    m_StagePanel.ClearSelection();
                    m_Scene.camera.SetViewportSize(m_ViewportRenderer->GetWidth(), m_ViewportRenderer->GetHeight());
                }
            };
            stageCb.isStateBridgeRunning = [this]() {
                return m_StageManager.GetBridgeStatus().running;
            };
            stageCb.getStateBridgeEndpoint = [this]() {
                const auto& st = m_StageManager.GetBridgeStatus();
                return st.bindHost + ":" + std::to_string(st.port);
            };
            stageCb.onToggleStateBridge = [this](bool enable) {
                if (enable) {
                    m_StageManager.StartStateBridge(m_CLI.bridgeHostArg, m_CLI.bridgePort);
                } else {
                    m_StageManager.StopStateBridge();
                }
            };

            if (!m_CLI.layoutIniArg.empty()) {
                m_ImGui.SetIniFilePath(m_CLI.layoutIniArg);
            }
            m_ImGui.EnableDefaultStudioLayout(true);
            m_ImGui.SetExitCallback([this]() { RequestExit(); });
            m_ImGui.SetStageMenuCallbacks(std::move(stageCb));
            if (m_CLI.resetLayout) {
                m_ImGui.RequestResetLayout();
            }
            if (!m_ImGui.Init(GetWindow().GetNativeWindow())) {
                Logger::Error("Studio", "Failed to initialize ImGuiLayer");
                return false;
            }
        }

        return GLCheck::VerifyCleanGLState("Studio_OnInit", { 0u, 0u, true, true });
    }

    void OnUpdate(float deltaTime) override {
        using namespace RealityTransformer;

        m_ElapsedWallSec += static_cast<double>(deltaTime);
        m_LastFrameMs = deltaTime * 1000.0f;
        m_LastFPS = (deltaTime > 1e-6f) ? (1.0f / deltaTime) : 0.0f;

        const bool escDown = Input::IsKeyDown(GLFW_KEY_ESCAPE);
        if (escDown && !m_PrevEscKeyDown && !m_StageFileDialog.IsOpen()) {
            if (m_MapExpanded) {
                m_MapExpanded = false;
            } else {
                RequestExit();
                return;
            }
        }
        m_PrevEscKeyDown = escDown;

        if (!m_CLI.headless && !m_StageFileDialog.IsOpen()) {
            Input::SetViewportHovered(m_ViewportPanel.IsHovered());
            Input::SetViewportFocused(m_ViewportPanel.IsFocused());

            const bool isTejasLive =
                !m_StageManager.IsExternalUsdaActive() &&
                m_WorldModel.GetMode() == WorldModelMode::LiveSimulation &&
                m_WorldModel.GetSceneKind() == WorldModelSceneKind::HalTejasFlight3D;

            // Hotkey L toggles Command Landing / Go-Around in HAL Tejas Live mode
            const bool typingText = (ImGui::GetCurrentContext() != nullptr) && ImGui::GetIO().WantTextInput;
            const bool lDown = !typingText && Input::IsKeyDown(GLFW_KEY_L);
            if (isTejasLive && lDown && !m_PrevLandingHotkeyDown) {
                m_WorldModel.SetLandingCommand(!m_WorldModel.IsLandingCommanded());
            }
            m_PrevLandingHotkeyDown = lDown;

            // Hotkeys 1..5 switch Mohenjo-daro Camera & Playable Avatar Presets; V toggles 1st/3rd person; P pauses/plays; N steps +1 frame
            if (m_IvcHotkeysEnabled && !typingText) {
                const std::array<int, 5> presetKeys = { GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3, GLFW_KEY_4, GLFW_KEY_5 };
                for (size_t k = 0; k < presetKeys.size(); ++k) {
                    const bool down = Input::IsKeyDown(presetKeys[k]);
                    if (down && !m_PrevIvcPresetKeyDown[k]) {
                        ApplyIvcPreset(static_cast<int>(k + 1), /*respectExplicitMode=*/false);
                    }
                    m_PrevIvcPresetKeyDown[k] = down;
                }
                if (m_PlayerAvatarActive) {
                    const bool vDown = Input::IsKeyDown(GLFW_KEY_V);
                    if (vDown && !m_PrevIvcViewToggleKeyDown) {
                        m_PlayerFirstPerson = !m_PlayerFirstPerson;
                        SyncPlayerAvatarTransformAndCamera(0.0f, /*allowInput=*/false);
                    }
                    m_PrevIvcViewToggleKeyDown = vDown;
                }
                // Hotkey M toggles the Expanded Mohenjo-daro City Map Overlay (especially in Avatar mode [5]!)
                if (m_ActiveIvcPreset != 3 && m_ActiveIvcPreset != 4) {
                    const bool mDown = Input::IsKeyDown(GLFW_KEY_M);
                    if (mDown && !m_PrevMapToggleKeyDown) {
                        m_MapExpanded = !m_MapExpanded;
                        if (m_MapExpanded && Input::IsCursorCaptured()) {
                            Input::SetCursorCaptured(false);
                        }
                    }
                    m_PrevMapToggleKeyDown = mDown;
                }
                if (m_IvcEnv) {
                    const bool pDown = Input::IsKeyDown(GLFW_KEY_P);
                    if (pDown && !m_PrevIvcPauseKeyDown) {
                        m_IvcPaused = !m_IvcPaused;
                        if (m_RenderMode != RenderMode::RasterPBR) {
                            m_Scene.MarkGeometryDirty();
                            if (m_ViewportRenderer) m_ViewportRenderer->ResetAccumulation();
                        }
                    }
                    m_PrevIvcPauseKeyDown = pDown;

                    const bool nDown = Input::IsKeyDown(GLFW_KEY_N);
                    if (nDown && !m_PrevIvcStepKeyDown) {
                        m_IvcPaused = true;
                        AdvanceOneIvcSimStep(/*forceSync=*/true);
                    }
                    m_PrevIvcStepKeyDown = nDown;
                }
            }

            if (isTejasLive && m_WorldModel.IsManualControl() && !typingText) {
                const float pitch = (Input::IsKeyDown(GLFW_KEY_S) ? 1.0f : 0.0f) - (Input::IsKeyDown(GLFW_KEY_W) ? 1.0f : 0.0f);
                const float roll = (Input::IsKeyDown(GLFW_KEY_D) ? 1.0f : 0.0f) - (Input::IsKeyDown(GLFW_KEY_A) ? 1.0f : 0.0f);
                const float yaw = (Input::IsKeyDown(GLFW_KEY_E) ? 1.0f : 0.0f) - (Input::IsKeyDown(GLFW_KEY_Q) ? 1.0f : 0.0f);
                const float thrDelta = ((Input::IsKeyDown(GLFW_KEY_LEFT_SHIFT) ? 1.0f : 0.0f) -
                                        (Input::IsKeyDown(GLFW_KEY_LEFT_CONTROL) ? 1.0f : 0.0f)) * deltaTime * 0.8f;
                m_WorldModel.SetManualFlightInputs(thrDelta, pitch, roll, yaw);
            } else if (m_PlayerAvatarActive && !typingText) {
                const bool viewportActive = !m_MapExpanded && (m_ViewportPanel.IsHovered() || m_ViewportPanel.IsFocused() || Input::IsCursorCaptured());
                SyncPlayerAvatarTransformAndCamera(deltaTime, viewportActive);
            } else if (!m_MapExpanded && !m_IvcCameraLocked &&
                       (!isTejasLive || m_WorldModel.GetFlightCameraMode() == FlightCameraMode::FreeFly) &&
                       (m_ViewportPanel.IsHovered() || m_ViewportPanel.IsFocused() || Input::IsCursorCaptured())) {
                m_Scene.camera.UpdateFromInput(deltaTime, true);
                if (m_IvcStreetWalkMode) {
                    glm::vec3 pos = m_Scene.camera.GetPosition();
                    pos.y = SampleMohenjoDaroGroundY(pos.x, pos.z) + 1.72f;
                    m_Scene.camera.SetPosition(pos);
                }
            }
        } else if (m_PlayerAvatarActive) {
            // Headless --preset 5 verification keeps avatar grounded & camera framed
            SyncPlayerAvatarTransformAndCamera(deltaTime, /*allowInput=*/false);
        }

        if (m_IvcEnv && !m_StageManager.GetBridgeStatus().activeStream) {
            m_Scene.environment.solar.elapsedTimeSec = static_cast<float>(m_ElapsedWallSec);
            if (!m_IvcPaused) {
                StepIvcLiveSimulation(deltaTime);
            }
        } else if (m_Scene.environment.solar.enabled) {
            m_Scene.environment.solar.elapsedTimeSec = static_cast<float>(m_ElapsedWallSec);
        }

        if (m_PlayingWM && !m_StageManager.IsExternalUsdaActive() &&
            m_WorldModel.GetMode() == WorldModelMode::LiveSimulation) {
            m_WorldModel.StepLive(m_Scene);
            m_StageManager.SyncLiveTransformsFromScene(m_Scene);
        }

        if (!m_StageManager.IsExternalUsdaActive() &&
            m_WorldModel.GetMode() == WorldModelMode::LiveSimulation &&
            m_WorldModel.GetSceneKind() == WorldModelSceneKind::HalTejasFlight3D) {
            m_WorldModel.UpdateFlightCamera(m_Scene, deltaTime);
        }

        if (!m_CLI.headless) {
            m_StageManager.PollStateBridge(m_Scene, m_ElapsedWallSec);
        }
    }

    void OnRender() override {
        using namespace RealityTransformer;

        if (!m_ViewportRenderer) {
            return;
        }

        if (m_CLI.headless) {
            m_ViewportRenderer->Render(m_Scene, m_RenderMode, m_PTSettings);
            return;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        m_ImGui.BeginFrame();
        m_ImGui.BeginDockSpace();

        m_ControlsPanel.OnImGuiRender(m_RenderMode, m_PTSettings);
        m_MaterialPanel.OnImGuiRender(m_Scene);
        m_TelemetryPanel.OnImGuiRender(m_ViewportRenderer->GetPathTracerStats(), m_LastFrameMs, m_LastFPS);

        IvcWorldModelUIState ivcWmUi;
        if (m_IvcEnv) {
            ivcWmUi.active = true;
            ivcWmUi.paused = &m_IvcPaused;
            ivcWmUi.stepIndex = m_IvcEnv->step_count();
            ivcWmUi.simTimeSec = static_cast<double>(m_IvcEnv->step_count()) * static_cast<double>(m_IvcEnv->spec().dt_sec);
            ivcWmUi.solarHour = m_Scene.environment.solar.solarHour;
            ivcWmUi.policyLoaded = (m_IvcPolicy != nullptr);
            ivcWmUi.worldModelLoaded = (m_IvcWorldModel != nullptr);
            ivcWmUi.policyLatencyMs = m_IvcPolicyLatencyMs;
            ivcWmUi.wmLatencyMs = m_IvcWmLatencyMs;
            ivcWmUi.wmRolloutDriftL2 = m_IvcWmDriftL2;
            ivcWmUi.wmEpistemicStd = m_IvcWmEpistemicStd;
            ivcWmUi.gtReward = m_IvcLastGtReward;
            ivcWmUi.predReward = m_IvcLastPredReward;
            ivcWmUi.reanchorHorizon = &m_IvcReanchorHorizon;
            ivcWmUi.numCarts = rt::IvcMohenjoDaroEnv::kNumCarts;
            ivcWmUi.yieldedCarts = m_IvcEnv->yielded_carts_count();
            ivcWmUi.minCartCitizenClearanceM = m_IvcEnv->min_cart_citizen_clearance_m();
            ivcWmUi.maxRoadLateralErrorM = m_IvcEnv->max_road_lateral_error_m();
            ivcWmUi.numCitizens = rt::IvcMohenjoDaroEnv::kNumCitizens;
            const float* cit = m_IvcEnv->citizen_data();
            for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCitizens; ++i) {
                const int role = static_cast<int>(std::lround(cit[static_cast<size_t>(i) * 6u + 5u]));
                if (role == 0) ++ivcWmUi.dawnCount;
                else if (role == 1) ++ivcWmUi.middayCount;
                else ++ivcWmUi.duskCount;
            }
            ivcWmUi.onStepOnce = [this]() {
                AdvanceOneIvcSimStep(/*forceSync=*/true);
                if (m_RenderMode != RenderMode::RasterPBR && m_ViewportRenderer) {
                    m_ViewportRenderer->ResetAccumulation();
                }
            };
            ivcWmUi.onResetEpisode = [this]() {
                const float curHour = m_Scene.environment.solar.solarHour;
                m_IvcEnv->reset(2500ULL, m_IvcObs);
                m_IvcEnv->set_solar_hour(curHour);
                m_IvcEnv->set_auto_advance_solar(m_IvcAutoSolar);
                m_IvcPredObs = m_IvcObs;
                m_IvcRolloutStep = 0;
                m_IvcWmDriftL2 = 0.0f;
                SyncIvcEntitiesFromEnv(/*markPathTracerDirty=*/true);
                if (m_ViewportRenderer) {
                    m_ViewportRenderer->ResetAccumulation();
                }
            };
        }
        m_WorldModelPanel.OnImGuiRender(m_WorldModel, m_Scene, m_PlayingWM, m_IvcEnv ? &ivcWmUi : nullptr);
        if (m_IvcHotkeysEnabled || m_Scene.environment.solar.enabled) {
            RenderIvcHarappanPanel();
        }

        PoseDriveOwner driveOwner = PoseDriveOwner::User;
        if (m_StageManager.GetBridgeStatus().activeStream) {
            driveOwner = PoseDriveOwner::PythonStateBridge;
        } else if (m_IvcEnv && !m_IvcPaused) {
            driveOwner = PoseDriveOwner::JoltSimulation;
        } else if (m_PlayingWM && !m_StageManager.IsExternalUsdaActive() &&
                   m_WorldModel.GetMode() == WorldModelMode::LiveSimulation) {
            driveOwner = PoseDriveOwner::JoltSimulation;
        }
        m_StagePanel.OnImGuiRender(m_StageManager, m_Scene, driveOwner, [this](int32_t matIdx) {
            m_MaterialPanel.SetSelectedMaterialIndex(matIdx);
            ImGui::SetWindowFocus("Material Editor");
        });

        std::filesystem::path chosenPath;
        StageDialogMode completedMode = StageDialogMode::None;
        if (m_StageFileDialog.OnImGuiRender(chosenPath, completedMode)) {
            if (completedMode == StageDialogMode::OpenUsda) {
                LoadUsdaIntoViewport(chosenPath);
            } else if (completedMode == StageDialogMode::SaveUsda) {
                m_StageManager.SaveStageToUsda(m_Scene, chosenPath);
            }
        }

        m_ViewportPanel.OnImGuiRender(m_ViewportRenderer->GetDisplayTextureID());
        const uint32_t vpW = m_ViewportPanel.GetWidth();
        const uint32_t vpH = m_ViewportPanel.GetHeight();
        if (vpW > 0u && vpH > 0u) {
            m_ViewportRenderer->Resize(vpW, vpH);
            m_Scene.camera.SetViewportSize(vpW, vpH);
        }

        // Render Top-Right Viewport Minimap & [M] Expandable Full-City Map Overlay during interactive exploration views
        // (Auto-hidden in Path-Traced Photomodes [3] & [4] so photomode captures stay spotless!)
        if ((m_IvcHotkeysEnabled || m_IvcEnv != nullptr) && m_ActiveIvcPreset != 3 && m_ActiveIvcPreset != 4) {
            MohenjoDaroMapState mapState{};
            mapState.vpMinX = m_ViewportPanel.GetContentMinX();
            mapState.vpMinY = m_ViewportPanel.GetContentMinY();
            mapState.vpMaxX = m_ViewportPanel.GetContentMaxX();
            mapState.vpMaxY = m_ViewportPanel.GetContentMaxY();
            mapState.avatarMode = m_PlayerAvatarActive;
            if (m_PlayerAvatarActive) {
                mapState.focusX = m_PlayerPos.x;
                mapState.focusY = m_PlayerPos.y;
                mapState.focusZ = m_PlayerPos.z;
                mapState.headingYawRad = m_PlayerCamYawRad;
            } else {
                const glm::vec3 cPos = m_Scene.camera.GetPosition();
                const glm::vec3 cFwd = m_Scene.camera.GetForward();
                mapState.focusX = cPos.x;
                mapState.focusY = cPos.y;
                mapState.focusZ = cPos.z;
                mapState.headingYawRad = std::atan2(cFwd.x, cFwd.z);
            }
            mapState.solarHour = m_Scene.environment.solar.solarHour;
            mapState.lampsLit = (mapState.solarHour >= 17.8f || mapState.solarHour <= 6.2f);
            if (m_IvcEnv) {
                mapState.cartStates = m_IvcEnv->cart_states_data();
                mapState.numCarts = rt::IvcMohenjoDaroEnv::kNumCarts;
                mapState.citizenStates = m_IvcEnv->citizen_data();
                mapState.numCitizens = rt::IvcMohenjoDaroEnv::kNumCitizens;
            }
            mapState.expanded = &m_MapExpanded;
            mapState.onFastTravel = [this](float tx, float tz, float tyawDeg) {
                TeleportPlayerAvatar(tx, tz, tyawDeg);
            };
            m_MapOverlay.OnImGuiRender(mapState);
        }

        m_ViewportRenderer->Render(m_Scene, m_RenderMode, m_PTSettings);

        m_ImGui.EndDockSpace();
        m_ImGui.EndFrame();
    }

    void OnShutdown() override {
        using namespace RealityTransformer;

        m_StageManager.StopStateBridge();

        if (!m_CLI.screenshotArg.empty() && m_ViewportRenderer && m_ViewportRenderer->IsValid()) {
            const uint32_t texId = m_ViewportRenderer->GetDisplayTextureID();
            const int w = static_cast<int>(m_ViewportRenderer->GetWidth());
            const int h = static_cast<int>(m_ViewportRenderer->GetHeight());
            if (WriteTexturePPMTopDown(m_CLI.screenshotArg, texId, w, h)) {
                Logger::Info("Studio", "Exported screenshot: " + m_CLI.screenshotArg);
            } else {
                Logger::Error("Studio", "Failed to export screenshot: " + m_CLI.screenshotArg);
            }
        }

        m_ImGui.Shutdown();
        m_ViewportRenderer.reset();
        m_Scene.Clear();
        GLCheck::VerifyCleanGLState("Studio_OnShutdown", { 0u, 0u, true, true });
    }

private:
    std::filesystem::path ResolveTejasOnnxPath(const std::string& explicitArg, const std::string& defaultName) const {
        std::error_code ec;
        if (!explicitArg.empty() && std::filesystem::exists(explicitArg, ec)) {
            // Avoid accidentally feeding a RoverPusher3D model into HAL Tejas when switching from Stage menu
            const std::string fname = std::filesystem::path(explicitArg).filename().string();
            if (fname.find("tejas") != std::string::npos || fname.find("Tejas") != std::string::npos) {
                return explicitArg;
            }
        }
        const std::filesystem::path exeDir = std::filesystem::path(m_CLI.layoutIniArg).parent_path();
        const std::array<std::filesystem::path, 3> candidates = {
            exeDir / "examples" / defaultName,
            std::filesystem::current_path(ec) / "build" / "bin" / "examples" / defaultName,
            std::filesystem::current_path(ec) / "runs" / "hal_tejas" / defaultName
        };
        for (const auto& c : candidates) {
            if (!c.empty() && std::filesystem::exists(c, ec)) {
                return c;
            }
        }
        return {};
    }

    void LoadUsdaIntoViewport(const std::filesystem::path& path) {
        m_PlayingWM = false;
        m_IvcEnv.reset();
        m_IvcPolicy.reset();
        m_IvcWorldModel.reset();
        if (m_StageManager.LoadStageFromUsda(m_Scene, path)) {
            m_StagePanel.ClearSelection();
            m_IvcHotkeysEnabled = (path.string().find("mohenjo") != std::string::npos ||
                                   path.string().find("ivc") != std::string::npos);
            if (m_ViewportRenderer) {
                m_Scene.camera.SetViewportSize(m_ViewportRenderer->GetWidth(), m_ViewportRenderer->GetHeight());
            }
        }
    }

    std::filesystem::path ResolveIvcStagePath(const std::string& explicitStage) const {
        std::error_code ec;
        if (!explicitStage.empty() && std::filesystem::exists(explicitStage, ec)) {
            return explicitStage;
        }
        const std::filesystem::path exeDir = std::filesystem::path(m_CLI.layoutIniArg).parent_path();
        const std::array<std::filesystem::path, 4> candidates = {
            std::filesystem::current_path(ec) / "scenes" / "mohenjo_daro_v1.usda",
            exeDir / "scenes" / "mohenjo_daro_v1.usda",
            exeDir.parent_path() / "scenes" / "mohenjo_daro_v1.usda",
            exeDir.parent_path().parent_path() / "scenes" / "mohenjo_daro_v1.usda"
        };
        for (const auto& c : candidates) {
            if (!c.empty() && std::filesystem::exists(c, ec)) {
                return c;
            }
        }
        return {};
    }

    std::filesystem::path ResolveIvcPolicyOnnxPath() const {
        std::error_code ec;
        if (!m_CLI.onnxArg.empty() && std::filesystem::exists(m_CLI.onnxArg, ec)) {
            return m_CLI.onnxArg;
        }
        const std::filesystem::path exeDir = std::filesystem::path(m_CLI.layoutIniArg).parent_path();
        const std::array<std::filesystem::path, 3> candidates = {
            std::filesystem::current_path(ec) / "assets" / "ivc" / "models" / "ivc_logistics_policy.onnx",
            exeDir / "assets" / "ivc" / "models" / "ivc_logistics_policy.onnx",
            exeDir.parent_path().parent_path() / "assets" / "ivc" / "models" / "ivc_logistics_policy.onnx"
        };
        for (const auto& c : candidates) {
            if (!c.empty() && std::filesystem::exists(c, ec)) {
                return c;
            }
        }
        return {};
    }

    std::filesystem::path ResolveIvcWorldModelOnnxPath() const {
        std::error_code ec;
        const std::filesystem::path exeDir = std::filesystem::path(m_CLI.layoutIniArg).parent_path();
        const std::array<std::filesystem::path, 3> candidates = {
            std::filesystem::current_path(ec) / "assets" / "ivc" / "models" / "ivc_crowd_dynamics_wm.onnx",
            exeDir / "assets" / "ivc" / "models" / "ivc_crowd_dynamics_wm.onnx",
            exeDir.parent_path().parent_path() / "assets" / "ivc" / "models" / "ivc_crowd_dynamics_wm.onnx"
        };
        for (const auto& c : candidates) {
            if (!c.empty() && std::filesystem::exists(c, ec)) {
                return c;
            }
        }
        return {};
    }

    static float SampleMohenjoDaroGroundY(float x, float z) noexcept {
        if (x >= -184.0f && x <= -66.8f && z >= -136.0f && z <= 136.0f) {
            return 7.52f;
        }
        if (x >= -66.8f && x <= -23.6f && std::abs(z) <= 5.0f) {
            const float u = std::clamp((-23.6f - x) / 43.2f, 0.0f, 1.0f);
            return 0.22f + u * 7.30f;
        }
        const float nx = std::clamp((240.0f - x) / 270.0f, 0.0f, 1.0f);
        const float nz = std::clamp((210.0f - z) / 420.0f, 0.0f, 1.0f);
        return 0.28f * nx + 0.28f * nz;
    }

    void InitIvcLiveSimulation() {
        m_IvcEnv = std::make_unique<rt::IvcMohenjoDaroEnv>(rt::PhysicsRegimeConfig::make_high_fidelity(false));
        m_IvcObs.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kObsDim), 0.0f);
        m_IvcAct.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kActDim), 0.0f);
        m_IvcEnv->reset(2500ULL, m_IvcObs);
        m_IvcPredObs = m_IvcObs;
        m_IvcRolloutStep = 0;

        m_IvcCartEntities.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kNumCarts), -1);
        m_IvcWheelEntities.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kNumWheels), -1);
        m_IvcZebuEntities.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kNumCarts), -1);
        m_IvcCitizenEntities.assign(static_cast<size_t>(rt::IvcMohenjoDaroEnv::kNumCitizens), -1);

        char buf[96]{};
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCarts; ++i) {
            std::snprintf(buf, sizeof(buf), "/World/DynamicAgents/Cart_%02d", i);
            m_IvcCartEntities[static_cast<size_t>(i)] = m_StageManager.FindSceneEntityIndexByPath(buf);
            std::snprintf(buf, sizeof(buf), "/World/DynamicAgents/Zebu_%02d", i);
            m_IvcZebuEntities[static_cast<size_t>(i)] = m_StageManager.FindSceneEntityIndexByPath(buf);
        }
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumWheels; ++i) {
            std::snprintf(buf, sizeof(buf), "/World/DynamicAgents/Wheel_%02d", i);
            m_IvcWheelEntities[static_cast<size_t>(i)] = m_StageManager.FindSceneEntityIndexByPath(buf);
        }
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCitizens; ++i) {
            std::snprintf(buf, sizeof(buf), "/World/DynamicAgents/Citizen_%03d", i);
            m_IvcCitizenEntities[static_cast<size_t>(i)] = m_StageManager.FindSceneEntityIndexByPath(buf);
        }
        for (int a = 0; a < 3; ++a) {
            std::snprintf(buf, sizeof(buf), "/World/DynamicAgents/PlayerAvatar_%d", a);
            m_PlayerAvatarEntities[static_cast<size_t>(a)] = m_StageManager.FindSceneEntityIndexByPath(buf);
            SetEntitySubtreeVisible(m_PlayerAvatarEntities[static_cast<size_t>(a)], false);
        }

        const std::filesystem::path policyPath = ResolveIvcPolicyOnnxPath();
        if (!policyPath.empty()) {
            try {
                auto runner = std::make_unique<rt::OnnxPolicyRunner>(policyPath.string(), 2);
                if (runner->obs_dim() == static_cast<size_t>(rt::IvcMohenjoDaroEnv::kObsDim) &&
                    runner->act_dim() == static_cast<size_t>(rt::IvcMohenjoDaroEnv::kActDim)) {
                    m_IvcPolicy = std::move(runner);
                    RealityTransformer::Logger::Info("Studio", "Loaded Harappan ONNX logistics policy: " + policyPath.string());
                }
            } catch (const std::exception& ex) {
                RealityTransformer::Logger::Warn("Studio", std::string("IVC ONNX policy skipped: ") + ex.what());
            }
        }

        const std::filesystem::path wmPath = ResolveIvcWorldModelOnnxPath();
        if (!wmPath.empty()) {
            try {
                auto wmRunner = std::make_unique<rt::OnnxWorldModelRunner>(wmPath.string(), 2);
                if (wmRunner->obs_dim() == static_cast<size_t>(rt::IvcMohenjoDaroEnv::kObsDim) &&
                    wmRunner->act_dim() == static_cast<size_t>(rt::IvcMohenjoDaroEnv::kActDim)) {
                    m_IvcWorldModel = std::move(wmRunner);
                    RealityTransformer::Logger::Info("Studio", "Loaded Harappan ONNX crowd world model: " + wmPath.string());
                }
            } catch (const std::exception& ex) {
                RealityTransformer::Logger::Warn("Studio", std::string("IVC ONNX world model skipped: ") + ex.what());
            }
        }

        m_Scene.environment.solar.enabled = true;
        m_Scene.environment.solar.solarHour = m_IvcEnv->solar_hour();
        SyncIvcEntitiesFromEnv(/*markPathTracerDirty=*/true);
    }

    void SyncIvcEntitiesFromEnv(bool markPathTracerDirty) {
        if (!m_IvcEnv) {
            return;
        }
        const float* carts = m_IvcEnv->cart_states_data();
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCarts; ++i) {
            const int32_t entIdx = m_IvcCartEntities[static_cast<size_t>(i)];
            if (entIdx >= 0 && static_cast<size_t>(entIdx) < m_Scene.entities.size()) {
                const float* c = carts + static_cast<size_t>(i) * 13u;
                auto& tr = m_Scene.entities[static_cast<size_t>(entIdx)].transform;
                tr.SetPosition(glm::vec3(c[0], c[1], c[2]));
                tr.SetRotation(glm::quat(c[6], c[3], c[4], c[5]));
            }
        }

        const float* wheels = m_IvcEnv->wheel_poses_data();
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumWheels; ++i) {
            const int32_t entIdx = m_IvcWheelEntities[static_cast<size_t>(i)];
            if (entIdx >= 0 && static_cast<size_t>(entIdx) < m_Scene.entities.size()) {
                const float* w = wheels + static_cast<size_t>(i) * 7u;
                auto& tr = m_Scene.entities[static_cast<size_t>(entIdx)].transform;
                tr.SetPosition(glm::vec3(w[0], w[1], w[2]));
                tr.SetRotation(glm::quat(w[6], w[3], w[4], w[5]));
            }
        }

        const float* zebus = m_IvcEnv->zebu_poses_data();
        const float simDt = m_IvcEnv->spec().dt_sec;
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCarts; ++i) {
            const int32_t entIdx = m_IvcZebuEntities[static_cast<size_t>(i)];
            if (entIdx >= 0 && static_cast<size_t>(entIdx) < m_Scene.entities.size()) {
                const float* z = zebus + static_cast<size_t>(i) * 7u;
                const float* c = carts + static_cast<size_t>(i) * 13u;
                const float cartSpd = std::hypot(c[7], c[9]);
                const float zebuSpdNorm = std::clamp(cartSpd / 1.45f, 0.0f, 1.35f);
                m_ZebuWalkPhases[static_cast<size_t>(i)] += simDt * cartSpd * 3.8f;

                auto& zEnt = m_Scene.entities[static_cast<size_t>(entIdx)];
                zEnt.transform.SetPosition(glm::vec3(z[0], z[1], z[2]));
                zEnt.transform.SetRotation(glm::quat(z[6], z[3], z[4], z[5]));
                zEnt.animParams = glm::vec4(
                    m_ZebuWalkPhases[static_cast<size_t>(i)] + static_cast<float>(i) * 0.9f,
                    zebuSpdNorm,
                    2.0f,
                    static_cast<float>(i));
            }
        }

        const float* citizens = m_IvcEnv->citizen_data();
        const float walkClock = static_cast<float>(m_IvcEnv->step_count()) * simDt;
        for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCitizens; ++i) {
            const int32_t entIdx = m_IvcCitizenEntities[static_cast<size_t>(i)];
            if (entIdx >= 0 && static_cast<size_t>(entIdx) < m_Scene.entities.size()) {
                const float* p = citizens + static_cast<size_t>(i) * 6u;
                const float spd = std::clamp(p[4], 0.0f, 2.2f);
                const float strideWeight = std::clamp(spd / 1.15f, 0.0f, 1.40f);
                const float gaitPhase = walkClock * (4.4f + 2.2f * strideWeight) + static_cast<float>(i) * 0.73f;

                auto& cEnt = m_Scene.entities[static_cast<size_t>(entIdx)];
                cEnt.transform.SetPosition(glm::vec3(p[0], p[1], p[2]));
                const float halfYaw = (p[3] + 3.14159265f) * 0.5f;
                cEnt.transform.SetRotation(glm::quat(std::cos(halfYaw), 0.0f, std::sin(halfYaw), 0.0f));
                // Drive true GPU skeletal leg/knee/arm/dhoti stride & idle breathing in pbr_preview.vert!
                cEnt.animParams = glm::vec4(gaitPhase, strideWeight, 1.0f, static_cast<float>(i) * 0.37f);
            }
        }

        if (markPathTracerDirty) {
            m_Scene.MarkGeometryDirty();
        }
    }

    void AdvanceOneIvcSimStep(bool forceSync) {
        if (!m_IvcEnv) {
            return;
        }
        using Clock = std::chrono::steady_clock;

        if (m_IvcPolicy) {
            const auto t0 = Clock::now();
            m_IvcAct = m_IvcPolicy->act(m_IvcObs);
            const float us = static_cast<float>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count());
            m_IvcPolicyLatencyMs = 0.85f * m_IvcPolicyLatencyMs + 0.15f * (us * 0.001f);
        } else {
            std::fill(m_IvcAct.begin(), m_IvcAct.end(), 0.0f);
        }

        std::optional<rt::WorldModelStepOutput> wmPred;
        if (m_IvcWorldModel) {
            const int horizon = std::max(1, m_IvcReanchorHorizon);
            if (m_IvcPredObs.size() != m_IvcObs.size() || (m_IvcRolloutStep % horizon) == 0) {
                m_IvcPredObs = m_IvcObs;
                m_IvcRolloutStep = 0;
            }
            const auto t0 = Clock::now();
            wmPred = m_IvcWorldModel->step(m_IvcPredObs, m_IvcAct);
            const float us = static_cast<float>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count());
            m_IvcWmLatencyMs = 0.85f * m_IvcWmLatencyMs + 0.15f * (us * 0.001f);
            ++m_IvcRolloutStep;
        }

        const auto outcome = m_IvcEnv->step(m_IvcAct, m_IvcObs);
        m_IvcLastGtReward = outcome.reward;

        if (wmPred.has_value() && wmPred->next_state_mean.size() == m_IvcObs.size()) {
            m_IvcPredObs = std::move(wmPred->next_state_mean);
            m_IvcLastPredReward = wmPred->pred_reward;
            if (!wmPred->next_state_epistemic_std.empty()) {
                m_IvcWmEpistemicStd = std::accumulate(
                    wmPred->next_state_epistemic_std.begin(),
                    wmPred->next_state_epistemic_std.end(),
                    0.0f) / static_cast<float>(wmPred->next_state_epistemic_std.size());
            }
            float sqSum = 0.0f;
            for (size_t k = 0; k < m_IvcObs.size(); ++k) {
                const float d = m_IvcPredObs[k] - m_IvcObs[k];
                sqSum += d * d;
            }
            m_IvcWmDriftL2 = std::sqrt(sqSum / static_cast<float>(std::max<size_t>(1, m_IvcObs.size())));
        }

        if (forceSync) {
            m_Scene.environment.solar.solarHour = m_IvcEnv->solar_hour();
            const bool needPTRebuild = (m_RenderMode != RealityTransformer::RenderMode::RasterPBR);
            SyncIvcEntitiesFromEnv(needPTRebuild);
            m_StageManager.SyncLiveTransformsFromScene(m_Scene);
        }
    }

    void StepIvcLiveSimulation(float deltaTime) {
        if (!m_IvcEnv) {
            return;
        }
        const float dt = m_IvcEnv->spec().dt_sec;
        m_IvcStepAccumulator += std::clamp(deltaTime, 0.0f, 0.08f);
        int substeps = 0;
        while (m_IvcStepAccumulator >= dt && substeps < 3) {
            AdvanceOneIvcSimStep(/*forceSync=*/false);
            m_IvcStepAccumulator -= dt;
            ++substeps;
        }
        if (substeps == 0 && m_CLI.headless) {
            AdvanceOneIvcSimStep(/*forceSync=*/false);
            substeps = 1;
        }
        if (substeps > 0) {
            m_Scene.environment.solar.solarHour = m_IvcEnv->solar_hour();
            const bool needPTRebuild = (m_RenderMode != RealityTransformer::RenderMode::RasterPBR);
            SyncIvcEntitiesFromEnv(needPTRebuild);
        }
    }

    void SetEntitySubtreeVisible(int32_t rootIdx, bool visible) {
        if (rootIdx < 0 || static_cast<size_t>(rootIdx) >= m_Scene.entities.size()) {
            return;
        }
        m_Scene.entities[static_cast<size_t>(rootIdx)].visible = visible;
        for (size_t i = 0; i < m_Scene.entities.size(); ++i) {
            int32_t p = m_Scene.entities[i].parentIndex;
            int guard = 0;
            while (p >= 0 && static_cast<size_t>(p) < m_Scene.entities.size() && guard++ < 8) {
                if (p == rootIdx) {
                    m_Scene.entities[i].visible = visible;
                    break;
                }
                p = m_Scene.entities[static_cast<size_t>(p)].parentIndex;
            }
        }
    }

    bool IsPointBlocked2D(float x, float z, float pad) const noexcept {
        if (m_IvcEnv) {
            return m_IvcEnv->is_point_blocked_2d(x, z, pad);
        }
        return false;
    }

    void ResolvePlayerAvatarCollisions2D(float& x, float& z) const {
        constexpr float kRadius = 0.45f;
        if (m_IvcEnv) {
            // Exact shared collision against ALL 33 Lower-Town blocks, 14 Citadel houses, Granary, Assembly Hall,
            // Great Bath water tank & outer verandah walls (portals open), Citadel revetment walls, lamp plinths & trees!
            m_IvcEnv->resolve_pedestrian_collisions_2d(x, z, kRadius);
        } else {
            x = std::clamp(x, -180.0f, 265.0f);
            z = std::clamp(z, -205.0f, 205.0f);
        }

        // 4. Soft push-out against active Jolt bullock carts & yoked Zebu pairs
        if (m_IvcEnv) {
            const float* carts = m_IvcEnv->cart_states_data();
            const float* zebus = m_IvcEnv->zebu_poses_data();
            for (int ci = 0; ci < rt::IvcMohenjoDaroEnv::kNumCarts; ++ci) {
                const std::array<std::array<float, 3>, 2> cyls = {{
                    { carts[static_cast<size_t>(ci) * 13u + 0u], carts[static_cast<size_t>(ci) * 13u + 2u], 1.40f },
                    { zebus[static_cast<size_t>(ci) * 7u + 0u],  zebus[static_cast<size_t>(ci) * 7u + 2u],  1.30f }
                }};
                for (const auto& c : cyls) {
                    const float dx = x - c[0];
                    const float dz = z - c[1];
                    const float minD = kRadius + c[2];
                    const float d2 = dx * dx + dz * dz;
                    if (d2 < minD * minD && d2 > 1e-6f) {
                        const float d = std::sqrt(d2);
                        x += (dx / d) * (minD - d);
                        z += (dz / d) * (minD - d);
                    }
                }
            }
        }
    }

    void TeleportPlayerAvatar(float x, float z, float yawDeg) {
        m_PlayerPos = glm::vec3(x, SampleMohenjoDaroGroundY(x, z), z);
        m_PlayerCamYawRad = glm::radians(yawDeg);
        m_PlayerFacingYawRad = m_PlayerCamYawRad;
        m_PlayerCamPitchRad = m_PlayerFirstPerson ? -0.04f : 0.24f;
        SyncPlayerAvatarTransformAndCamera(0.0f, /*allowInput=*/false);
    }

    void SyncPlayerAvatarTransformAndCamera(float deltaTime, bool allowInput) {
        using namespace RealityTransformer;
        const float dt = std::clamp(deltaTime, 0.0f, 0.08f);
        bool moving = false;

        if (allowInput) {
            // Orbit look via Right Mouse Button drag or Q/E keys
            const bool rmb = Input::IsMouseButtonDown(GLFW_MOUSE_BUTTON_RIGHT);
            if (rmb) {
                Input::SetCursorCaptured(true);
                const glm::vec2 md = Input::GetMouseDelta();
                m_PlayerCamYawRad -= md.x * 0.0045f;
                m_PlayerCamPitchRad += md.y * 0.0038f;
            } else if (Input::IsCursorCaptured()) {
                Input::SetCursorCaptured(false);
            }
            if (Input::IsKeyDown(GLFW_KEY_Q)) m_PlayerCamYawRad += 1.65f * dt;
            if (Input::IsKeyDown(GLFW_KEY_E)) m_PlayerCamYawRad -= 1.65f * dt;

            const float minPitch = m_PlayerFirstPerson ? glm::radians(-75.0f) : glm::radians(-16.0f);
            const float maxPitch = m_PlayerFirstPerson ? glm::radians(75.0f) : glm::radians(58.0f);
            m_PlayerCamPitchRad = std::clamp(m_PlayerCamPitchRad, minPitch, maxPitch);

            const glm::vec2 scroll = Input::GetScrollDelta();
            if (std::abs(scroll.y) > 1e-4f && !m_PlayerFirstPerson) {
                m_PlayerOrbitDist = std::clamp(m_PlayerOrbitDist - scroll.y * 0.45f, 2.2f, 7.5f);
            }

            // Camera-relative WASD + Left Shift jog locomotion
            const float fwdIn = (Input::IsKeyDown(GLFW_KEY_W) ? 1.0f : 0.0f) - (Input::IsKeyDown(GLFW_KEY_S) ? 1.0f : 0.0f);
            const float rightIn = (Input::IsKeyDown(GLFW_KEY_D) ? 1.0f : 0.0f) - (Input::IsKeyDown(GLFW_KEY_A) ? 1.0f : 0.0f);
            const glm::vec2 camFwd(std::sin(m_PlayerCamYawRad), std::cos(m_PlayerCamYawRad));
            const glm::vec2 camRight(-std::cos(m_PlayerCamYawRad), std::sin(m_PlayerCamYawRad));
            glm::vec2 moveDir = camFwd * fwdIn + camRight * rightIn;
            const float moveLen = glm::length(moveDir);
            float targetAnimSpeed = 0.0f;
            if (moveLen > 1e-3f) {
                moveDir /= moveLen;
                const bool sprinting = Input::IsKeyDown(GLFW_KEY_LEFT_SHIFT);
                const float speed = sprinting ? 5.8f : 3.1f;
                m_PlayerPos.x += moveDir.x * speed * dt;
                m_PlayerPos.z += moveDir.y * speed * dt;
                targetAnimSpeed = sprinting ? 1.50f : 1.00f;
                m_PlayerWalkPhase += dt * (sprinting ? 10.6f : 6.8f);
                moving = true;

                const float targetYaw = std::atan2(moveDir.x, moveDir.y);
                float diff = targetYaw - m_PlayerFacingYawRad;
                while (diff > 3.14159265f) diff -= 6.28318530f;
                while (diff < -3.14159265f) diff += 6.28318530f;
                m_PlayerFacingYawRad += diff * std::min(1.0f, dt * 11.0f);
            }
            m_PlayerAnimSpeed += (targetAnimSpeed - m_PlayerAnimSpeed) * std::min(1.0f, dt * 10.0f);
            if (m_PlayerFirstPerson) {
                m_PlayerFacingYawRad = m_PlayerCamYawRad;
            }
        } else if (m_CLI.headless) {
            // Showcase crisp articulated mid-stride skeletal pose during headless --preset 5 capture
            m_PlayerWalkPhase = 1.15f;
            m_PlayerAnimSpeed = 1.05f;
        } else {
            m_PlayerAnimSpeed += (0.0f - m_PlayerAnimSpeed) * std::min(1.0f, dt * 10.0f);
        }

        ResolvePlayerAvatarCollisions2D(m_PlayerPos.x, m_PlayerPos.z);
        m_PlayerPos.y = SampleMohenjoDaroGroundY(m_PlayerPos.x, m_PlayerPos.z);

        // Notify Jolt bullock-cart safety capsule & 220 citizens of live player position!
        if (m_IvcEnv) {
            m_IvcEnv->set_player_avatar_state(m_PlayerPos.x, m_PlayerPos.z, m_PlayerAvatarActive);
        }

        // Show only the selected draped archetype in 3rd-person; hide all 3 in 1st-person eye mode
        const float bobY = moving ? (std::abs(std::sin(m_PlayerWalkPhase)) * 0.036f) : 0.0f;
        const float halfYaw = (m_PlayerFacingYawRad + 3.14159265f) * 0.5f;
        const glm::quat qAvatar(std::cos(halfYaw), 0.0f, std::sin(halfYaw), 0.0f);

        for (int a = 0; a < 3; ++a) {
            const int32_t entIdx = m_PlayerAvatarEntities[static_cast<size_t>(a)];
            const bool show = m_PlayerAvatarActive && !m_PlayerFirstPerson && (a == m_PlayerArchetype);
            SetEntitySubtreeVisible(entIdx, show);
            if (entIdx >= 0 && static_cast<size_t>(entIdx) < m_Scene.entities.size()) {
                auto& pEnt = m_Scene.entities[static_cast<size_t>(entIdx)];
                pEnt.transform.SetPosition(glm::vec3(m_PlayerPos.x, m_PlayerPos.y, m_PlayerPos.z));
                pEnt.transform.SetRotation(qAvatar);
                // Drive GPU skeletal walk / Shift-jog / breathing idle rig in pbr_preview.vert!
                pEnt.animParams = glm::vec4(m_PlayerWalkPhase, m_PlayerAnimSpeed, 1.0f, 0.25f);
            }
        }

        // Position 1st-Person eye camera or 3rd-Person spring-arm follow camera
        const glm::vec3 camFwd(std::sin(m_PlayerCamYawRad), 0.0f, std::cos(m_PlayerCamYawRad));
        const glm::vec3 camRight(-std::cos(m_PlayerCamYawRad), 0.0f, std::sin(m_PlayerCamYawRad));

        if (m_PlayerFirstPerson) {
            const glm::vec3 eye = m_PlayerPos + glm::vec3(0.0f, 1.62f + bobY * 0.55f, 0.0f);
            const float cp = std::cos(m_PlayerCamPitchRad);
            const glm::vec3 lookDir(camFwd.x * cp, -std::sin(m_PlayerCamPitchRad), camFwd.z * cp);
            m_Scene.camera.LookAt(eye, eye + lookDir * 10.0f);
        } else {
            const glm::vec3 pivot = m_PlayerPos + glm::vec3(0.0f, 1.50f, 0.0f) + camRight * 0.34f;
            const float cp = std::cos(m_PlayerCamPitchRad);
            const float sp = std::sin(m_PlayerCamPitchRad);
            const glm::vec3 armDir(-camFwd.x * cp, sp, -camFwd.z * cp);

            // Spring-arm camera pullback check against Lower Town building blocks so walls never occlude avatar
            float safeDist = m_PlayerOrbitDist;
            for (int s = 1; s <= 10; ++s) {
                const float testDist = m_PlayerOrbitDist * (static_cast<float>(s) / 10.0f);
                const glm::vec3 probe = pivot + armDir * testDist;
                if (IsPointBlocked2D(probe.x, probe.z, 0.35f)) {
                    safeDist = std::max(1.15f, testDist - 0.35f);
                    break;
                }
            }
            glm::vec3 eye = pivot + armDir * safeDist;
            eye.y = std::max(eye.y, SampleMohenjoDaroGroundY(eye.x, eye.z) + 0.55f);
            const glm::vec3 lookTarget = m_PlayerPos + glm::vec3(0.0f, 1.38f, 0.0f) + camFwd * 1.4f;
            m_Scene.camera.LookAt(eye, lookTarget);
        }
    }

    void ApplyIvcPreset(int presetId, bool respectExplicitMode) {
        using RealityTransformer::RenderMode;
        m_ActiveIvcPreset = presetId;
        m_PlayerAvatarActive = (presetId == 5);
        if (presetId == 3 || presetId == 4) {
            m_MapExpanded = false;
        }
        if (!m_PlayerAvatarActive) {
            if (m_IvcEnv) {
                m_IvcEnv->set_player_avatar_state(0.0f, 0.0f, false);
            }
            for (int a = 0; a < 3; ++a) {
                SetEntitySubtreeVisible(m_PlayerAvatarEntities[static_cast<size_t>(a)], false);
            }
        }

        if (presetId == 1) {
            if (!respectExplicitMode) {
                m_RenderMode = RenderMode::RasterPBR;
            }
            m_IvcCameraLocked = false;
            m_IvcStreetWalkMode = false;
            m_IvcPaused = false;
            m_Scene.camera.SetNearFar(0.05f, 2500.0f);
            m_Scene.camera.SetFovDegrees(48.0f);
            m_Scene.camera.SetMoveSpeed(18.0f);
            m_Scene.camera.LookAt(glm::vec3(-28.0f, 54.0f, 138.0f), glm::vec3(-34.0f, 5.0f, -18.0f));
        } else if (presetId == 2) {
            if (!respectExplicitMode) {
                m_RenderMode = RenderMode::RasterPBR;
            }
            m_IvcCameraLocked = false;
            m_IvcStreetWalkMode = true;
            m_IvcPaused = false;
            m_Scene.camera.SetNearFar(0.05f, 2000.0f);
            m_Scene.camera.SetFovDegrees(52.0f);
            m_Scene.camera.SetMoveSpeed(4.2f);
            const float gy = SampleMohenjoDaroGroundY(43.2f, -44.0f);
            m_Scene.camera.LookAt(glm::vec3(43.2f, gy + 1.72f, -44.0f), glm::vec3(46.2f, gy + 1.35f, -72.0f));
        } else if (presetId == 3) {
            if (!respectExplicitMode) {
                m_RenderMode = RenderMode::PathTraced;
            }
            m_PTSettings.enableDenoiser = true;
            m_PTSettings.maxBounces = std::max(m_PTSettings.maxBounces, 7u);
            m_IvcCameraLocked = true;
            m_IvcStreetWalkMode = false;
            m_IvcPaused = true;
            if (!m_CLI.solarHourArg.has_value()) {
                // Warm morning-midday raking sun illuminating colonnade piers, madder drapes & turquoise submerged steps
                m_Scene.environment.solar.solarHour = 10.65f;
                if (m_IvcEnv) {
                    m_IvcEnv->set_solar_hour(10.65f);
                }
            }
            m_Scene.camera.SetNearFar(0.05f, 1500.0f);
            m_Scene.camera.SetFovDegrees(48.0f);
            m_Scene.camera.LookAt(glm::vec3(-116.1f, 10.25f, -37.9f), glm::vec3(-118.2f, 6.65f, -47.6f));
            m_Scene.MarkGeometryDirty();
            m_Scene.MarkEnvironmentDirty();
            if (m_ViewportRenderer) {
                m_ViewportRenderer->ResetAccumulation();
            }
        } else if (presetId == 4) {
            if (!respectExplicitMode) {
                m_RenderMode = RenderMode::PathTraced;
            }
            m_PTSettings.enableDenoiser = false;
            m_IvcCameraLocked = true;
            m_IvcStreetWalkMode = false;
            m_IvcPaused = true;
            if (!m_CLI.solarHourArg.has_value()) {
                m_Scene.environment.solar.solarHour = 14.35f;
                if (m_IvcEnv) {
                    m_IvcEnv->set_solar_hour(14.35f);
                }
            }
            m_Scene.camera.SetNearFar(0.004f, 600.0f);
            m_Scene.camera.SetFovDegrees(34.0f);
            m_Scene.camera.LookAt(glm::vec3(-101.483f, 8.631f, -45.957f), glm::vec3(-101.500f, 8.558f, -46.000f));
            m_Scene.MarkGeometryDirty();
            m_Scene.MarkEnvironmentDirty();
            if (m_ViewportRenderer) {
                m_ViewportRenderer->ResetAccumulation();
            }
        } else if (presetId == 5) {
            if (!respectExplicitMode) {
                m_RenderMode = RenderMode::RasterPBR;
            }
            m_IvcCameraLocked = false;
            m_IvcStreetWalkMode = false;
            m_IvcPaused = false;
            m_Scene.camera.SetNearFar(0.05f, 2000.0f);
            m_Scene.camera.SetFovDegrees(54.0f);
            if (!m_PlayerHasSpawnedOnce) {
                m_PlayerHasSpawnedOnce = true;
                TeleportPlayerAvatar(44.2f, -26.0f, 180.0f);
            } else {
                SyncPlayerAvatarTransformAndCamera(0.0f, /*allowInput=*/false);
            }
        }
    }

    void RenderIvcHarappanPanel() {
        if (!ImGui::Begin("Mohenjo-daro Simulation & Solar Ephemeris (27.3N)")) {
            ImGui::End();
            return;
        }

        ImGui::TextColored(ImVec4(0.92f, 0.76f, 0.42f, 1.0f), "Mature Harappan Phase (c. 2500 BCE)");
        ImGui::Separator();

        ImGui::TextUnformatted("Camera & Playable Mode Hotkeys [1-5]:");
        const std::array<const char*, 5> labels = {
            "[1] Citadel & Lower Town Free-Fly (PBR)",
            "[2] First Street Citizen Walk (PBR)",
            "[3] Great Bath Path-Traced Photomode",
            "[4] Pashupati Steatite Seal Inspector (PT)",
            "[5] Playable Harappan Avatar (1st/3rd)"
        };
        for (int p = 1; p <= 5; ++p) {
            const bool active = (m_ActiveIvcPreset == p);
            if (active) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.42f, 0.18f, 1.0f));
            }
            if (ImGui::Button(labels[static_cast<size_t>(p - 1)], ImVec2(-1.0f, 0.0f))) {
                ApplyIvcPreset(p, /*respectExplicitMode=*/false);
            }
            if (active) {
                ImGui::PopStyleColor();
            }
        }

        if (m_PlayerAvatarActive) {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.38f, 0.90f, 0.68f, 1.0f), "Playable Harappan Avatar Controls:");
            const char* archNames[] = { "Priest-King Elder", "Harappan Merchant", "Indus Artisan" };
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##AvatarArchetype", &m_PlayerArchetype, archNames, 3)) {
                SyncPlayerAvatarTransformAndCamera(0.0f, /*allowInput=*/false);
            }
            if (ImGui::Button(m_PlayerFirstPerson ? "View: 1st-Person Eye (Press V)" : "View: 3rd-Person Orbit (Press V)", ImVec2(-1.0f, 0.0f))) {
                m_PlayerFirstPerson = !m_PlayerFirstPerson;
                SyncPlayerAvatarTransformAndCamera(0.0f, /*allowInput=*/false);
            }
            if (ImGui::Button(m_MapExpanded ? "Close City Map (Press M)" : "Expand City Map (Press M)", ImVec2(-1.0f, 0.0f))) {
                m_MapExpanded = !m_MapExpanded;
            }
            if (ImGui::Button("First St", ImVec2(82.0f, 0.0f))) {
                TeleportPlayerAvatar(44.2f, -26.0f, 180.0f);
            }
            ImGui::SameLine();
            if (ImGui::Button("Citadel Ramp", ImVec2(104.0f, 0.0f))) {
                TeleportPlayerAvatar(-22.0f, 0.0f, -90.0f);
            }
            ImGui::SameLine();
            if (ImGui::Button("Great Bath", ImVec2(-1.0f, 0.0f))) {
                TeleportPlayerAvatar(-112.8f, -38.8f, 195.0f);
            }
            ImGui::TextDisabled("WASD Move | Shift Jog | RMB/Q/E Look | M Map");
        }

        ImGui::Separator();
        auto& solar = m_Scene.environment.solar;
        if (ImGui::Checkbox("Enable 27.32N Sindh Solar Ephemeris", &solar.enabled)) {
            m_Scene.MarkEnvironmentDirty();
        }
        if (ImGui::SliderFloat("Solar Hour (Local)", &solar.solarHour, 0.0f, 23.99f, "%.2f h")) {
            if (m_IvcEnv) {
                m_IvcEnv->set_solar_hour(solar.solarHour);
            }
            m_Scene.MarkEnvironmentDirty();
            if (m_ViewportRenderer) {
                m_ViewportRenderer->ResetAccumulation();
            }
        }
        if (m_IvcEnv && ImGui::Checkbox("Auto-Advance Harappan Daily Cycle", &m_IvcAutoSolar)) {
            m_IvcEnv->set_auto_advance_solar(m_IvcAutoSolar);
        }
        if (ImGui::SliderFloat("Alluvial Dust-Haze", &solar.hazeDensity, 0.0f, 0.0025f, "%.5f")) {
            m_Scene.MarkEnvironmentDirty();
        }
        if (ImGui::SliderFloat("Turbidity", &solar.dustTurbidity, 0.2f, 3.0f, "%.2f")) {
            m_Scene.MarkEnvironmentDirty();
        }

        if (m_IvcEnv) {
            ImGui::Separator();
            if (ImGui::Checkbox("Pause Jolt Carts & Crowd (Photomode Lock)", &m_IvcPaused)) {
                if (m_RenderMode != RealityTransformer::RenderMode::RasterPBR) {
                    m_Scene.MarkGeometryDirty();
                    if (m_ViewportRenderer) m_ViewportRenderer->ResetAccumulation();
                }
            }
            ImGui::Checkbox("Lock Camera Transform", &m_IvcCameraLocked);
            ImGui::Text("Policy Driver: %s", m_IvcPolicy ? "PyTorch->ONNX Harappan Logistics" : "Jolt Pure-Pursuit Autopilot");
            ImGui::Text("Wheeled Bullock Carts: %d (28 Jolt Hinge Wheels)", rt::IvcMohenjoDaroEnv::kNumCarts);

            int dawnCnt = 0, middayCnt = 0, duskCnt = 0;
            const float* cit = m_IvcEnv->citizen_data();
            for (int i = 0; i < rt::IvcMohenjoDaroEnv::kNumCitizens; ++i) {
                const int role = static_cast<int>(std::lround(cit[static_cast<size_t>(i) * 6u + 5u]));
                if (role == 0) ++dawnCnt;
                else if (role == 1) ++middayCnt;
                else ++duskCnt;
            }
            ImGui::Text("Citizens (%d): Wells/Bath=%d | Trade=%d | Home=%d",
                rt::IvcMohenjoDaroEnv::kNumCitizens, dawnCnt, middayCnt, duskCnt);
        }

        ImGui::End();
    }

    CLIOptions m_CLI;
    RealityTransformer::Scene m_Scene;
    RealityTransformer::WorldModelBridge m_WorldModel;
    RealityTransformer::StageManager m_StageManager;
    std::optional<RealityTransformer::ViewportRenderer> m_ViewportRenderer;

    RealityTransformer::ImGuiLayer m_ImGui;
    RealityTransformer::ViewportPanel m_ViewportPanel;
    RealityTransformer::ControlsPanel m_ControlsPanel;
    RealityTransformer::MaterialEditorPanel m_MaterialPanel;
    RealityTransformer::TelemetryPanel m_TelemetryPanel;
    RealityTransformer::WorldModelPanel m_WorldModelPanel;
    RealityTransformer::StagePanel m_StagePanel;
    RealityTransformer::StageFileDialog m_StageFileDialog;
    RealityTransformer::MohenjoDaroMapOverlay m_MapOverlay;
    std::filesystem::path m_StagesDir;

    RealityTransformer::RenderMode m_RenderMode = RealityTransformer::RenderMode::PathTraced;
    RealityTransformer::PathTracerSettings m_PTSettings{};
    bool m_PlayingWM = false;
    bool m_PrevLandingHotkeyDown = false;
    double m_ElapsedWallSec = 0.0;
    float m_LastFrameMs = 16.67f;
    float m_LastFPS = 60.0f;

    // Mature Harappan Mohenjo-daro Live Simulation & Hotkey Preset State
    std::unique_ptr<rt::IvcMohenjoDaroEnv> m_IvcEnv;
    std::unique_ptr<rt::OnnxPolicyRunner> m_IvcPolicy;
    std::unique_ptr<rt::OnnxWorldModelRunner> m_IvcWorldModel;
    std::vector<float> m_IvcObs;
    std::vector<float> m_IvcPredObs;
    std::vector<float> m_IvcAct;
    std::vector<int32_t> m_IvcCartEntities;
    std::vector<int32_t> m_IvcWheelEntities;
    std::vector<int32_t> m_IvcZebuEntities;
    std::vector<int32_t> m_IvcCitizenEntities;
    std::array<int32_t, 3> m_PlayerAvatarEntities{ -1, -1, -1 };
    std::array<bool, 5> m_PrevIvcPresetKeyDown{ false, false, false, false, false };
    std::array<float, 14> m_ZebuWalkPhases{};
    bool m_PrevEscKeyDown = false;
    bool m_PrevMapToggleKeyDown = false;
    bool m_MapExpanded = false;
    bool m_PrevIvcViewToggleKeyDown = false;
    bool m_PrevIvcPauseKeyDown = false;
    bool m_PrevIvcStepKeyDown = false;
    bool m_PlayerAvatarActive = false;
    bool m_PlayerFirstPerson = false;
    bool m_PlayerHasSpawnedOnce = false;
    int m_PlayerArchetype = 0; // 0=Priest-King Elder, 1=Harappan Merchant, 2=Indus Artisan
    glm::vec3 m_PlayerPos{ 44.2f, 0.35f, -26.0f };
    float m_PlayerCamYawRad = 3.14159265f;
    float m_PlayerCamPitchRad = 0.24f;
    float m_PlayerFacingYawRad = 3.14159265f;
    float m_PlayerOrbitDist = 3.85f;
    float m_PlayerWalkPhase = 0.0f;
    float m_PlayerAnimSpeed = 0.0f;
    float m_IvcStepAccumulator = 0.0f;
    float m_IvcPolicyLatencyMs = 0.0f;
    float m_IvcWmLatencyMs = 0.0f;
    float m_IvcWmDriftL2 = 0.0f;
    float m_IvcWmEpistemicStd = 0.0f;
    float m_IvcLastGtReward = 0.0f;
    float m_IvcLastPredReward = 0.0f;
    int m_IvcRolloutStep = 0;
    int m_IvcReanchorHorizon = 20;
    int m_ActiveIvcPreset = 1;
    bool m_IvcHotkeysEnabled = false;
    bool m_IvcCameraLocked = false;
    bool m_IvcStreetWalkMode = false;
    bool m_IvcPaused = false;
    bool m_IvcAutoSolar = true;
};

} // namespace

int main(int argc, char** argv) {
    CLIOptions opts = ParseCLI(argc, argv);
    if (opts.parseError) {
        std::cerr << "Error: " << opts.errorMsg << "\n\n";
        PrintUsage();
        return 1;
    }
    if (opts.showHelp) {
        PrintUsage();
        return 0;
    }
    if (opts.verifyOnly) {
        return RunVerifyOnly(opts);
    }

    if (!opts.headless && opts.layoutIniArg.empty()) {
        std::error_code ec;
        std::filesystem::path exePath = (argc > 0 && argv[0] != nullptr)
            ? std::filesystem::weakly_canonical(std::filesystem::path(argv[0]), ec)
            : std::filesystem::path{};
        if (!ec && exePath.has_parent_path()) {
            opts.layoutIniArg = (exePath.parent_path() / "studio_layout.ini").string();
        } else {
            opts.layoutIniArg = "studio_layout.ini";
        }
    }

    RealityTransformer::ApplicationConfig config;
    config.window.title = "";
    const bool interactiveDefaultSize = !opts.headless && !opts.widthExplicit && !opts.heightExplicit;
    config.window.width = interactiveDefaultSize ? 1600u : opts.width;
    config.window.height = interactiveDefaultSize ? 900u : opts.height;
    config.window.maximized = interactiveDefaultSize;
    config.window.visible = opts.forceVisible || !opts.headless;
    config.window.vsync = !opts.headless;
    config.window.debugContext = true;
    config.maxFrames = opts.maxFrames;

    StudioApplication app(std::move(config), opts);
    return app.Run();
}
