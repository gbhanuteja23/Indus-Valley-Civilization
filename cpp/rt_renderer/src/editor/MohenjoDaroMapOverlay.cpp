#include "editor/MohenjoDaroMapOverlay.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace RealityTransformer {

namespace {

struct MapBounds {
    float xMin;
    float xMax;
    float zMin;
    float zMax;
};

struct LandmarkPin {
    const char* label;
    float x;
    float z;
    float teleportX;
    float teleportZ;
    float teleportYawDeg;
    bool fastTravelable;
};

constexpr std::array<LandmarkPin, 9> kLandmarks = {{
    { "GREAT BATH",      -118.0f,  -46.0f, -112.8f, -38.8f, 195.0f, true  },
    { "GRANARY",         -154.0f,  -34.0f, -138.0f, -24.0f, 270.0f, true  },
    { "ASSEMBLY HALL",   -122.0f,   56.0f, -112.0f,  36.0f, 180.0f, true  },
    { "CITADEL RAMP",     -45.0f,    0.0f,  -22.0f,   0.0f, -90.0f, true  },
    { "FIRST ST BAZAAR",   46.0f,    0.0f,   44.2f, -26.0f, 180.0f, true  },
    { "SECOND STREET",    122.0f,  -78.0f,  122.0f, -72.0f,   0.0f, true  },
    { "POTTERY QUARTER",  198.0f,   78.0f,  196.0f,  72.0f, 180.0f, true  },
    { "WESTERN BLVD",     -18.0f, -110.0f,  -18.0f, -96.0f,   0.0f, true  },
    { "INDUS RIVER",      262.0f,  -20.0f,  198.0f,   0.0f,  90.0f, false }
}};

ImVec2 WorldToMap(float wx, float wz, const MapBounds& b, ImVec2 rMin, ImVec2 rMax) noexcept {
    const float u = (wx - b.xMin) / std::max(b.xMax - b.xMin, 1.0f);
    const float v = (wz - b.zMin) / std::max(b.zMax - b.zMin, 1.0f);
    return ImVec2(rMin.x + u * (rMax.x - rMin.x), rMin.y + v * (rMax.y - rMin.y));
}

void DrawWorldRect(
    ImDrawList* dl,
    float x0, float z0, float x1, float z1,
    const MapBounds& b, ImVec2 rMin, ImVec2 rMax,
    ImU32 fillCol, ImU32 borderCol = 0u, float rounding = 0.0f)
{
    const ImVec2 p0 = WorldToMap(x0, z0, b, rMin, rMax);
    const ImVec2 p1 = WorldToMap(x1, z1, b, rMin, rMax);
    if (fillCol != 0u) {
        dl->AddRectFilled(p0, p1, fillCol, rounding);
    }
    if (borderCol != 0u) {
        dl->AddRect(p0, p1, borderCol, rounding, 0, 1.2f);
    }
}

void DrawCityCartography(
    ImDrawList* dl,
    const MohenjoDaroMapState& state,
    const MapBounds& b,
    ImVec2 rMin,
    ImVec2 rMax,
    bool detailed)
{
    dl->PushClipRect(rMin, rMax, true);

    // 1. Alluvial Sindh floodplain base
    const ImU32 plainCol = state.lampsLit ? IM_COL32(28, 31, 42, 245) : IM_COL32(58, 50, 39, 238);
    dl->AddRectFilled(rMin, rMax, plainCol);

    // 2. Eastern Indus River channel
    const ImU32 riverCol = state.lampsLit ? IM_COL32(24, 58, 86, 255) : IM_COL32(42, 114, 134, 245);
    DrawWorldRect(dl, 248.0f, -225.0f, 310.0f, 225.0f, b, rMin, rMax, riverCol);

    // 3. Lower Town Orthogonal Road Grid (4 N-S 9m avenues, Central E-W 9m avenue, 10 E-W 3m lanes)
    const ImU32 avenueCol = state.lampsLit ? IM_COL32(56, 52, 56, 255) : IM_COL32(138, 118, 88, 255);
    const ImU32 laneCol   = state.lampsLit ? IM_COL32(44, 42, 48, 255) : IM_COL32(108, 92, 68, 255);
    const std::array<float, 4> nsX = { -18.0f, 46.0f, 122.0f, 198.0f };
    for (float ax : nsX) {
        DrawWorldRect(dl, ax - 4.8f, -200.0f, ax + 4.8f, 200.0f, b, rMin, rMax, avenueCol);
    }
    DrawWorldRect(dl, -24.0f, -4.8f, 246.0f, 4.8f, b, rMin, rMax, avenueCol);
    const std::array<float, 10> ewZ = { -192.0f, -154.0f, -116.0f, -78.0f, -40.0f, 40.0f, 78.0f, 116.0f, 154.0f, 192.0f };
    for (float lz : ewZ) {
        DrawWorldRect(dl, -18.0f, lz - 1.8f, 246.0f, lz + 1.8f, b, rMin, rMax, laneCol);
    }

    // 4. Lower Town 33 Residential & Workshop Insulae Blocks
    const ImU32 blockCol    = state.lampsLit ? IM_COL32(72, 46, 42, 255) : IM_COL32(142, 74, 52, 245);
    const ImU32 blockBorder = state.lampsLit ? IM_COL32(104, 68, 56, 200) : IM_COL32(94, 46, 32, 220);
    const std::array<std::pair<float, float>, 4> xBands = {{
        { -11.5f,  39.5f }, {  52.5f, 115.5f }, { 128.5f, 191.5f }, { 204.5f, 246.5f }
    }};
    const std::array<float, 11> ewAll = {
        -192.0f, -154.0f, -116.0f, -78.0f, -40.0f, 0.0f, 40.0f, 78.0f, 116.0f, 154.0f, 192.0f
    };
    for (const auto& [x0, x1] : xBands) {
        for (size_t iz = 0; iz + 1 < ewAll.size(); ++iz) {
            const float p0 = (std::abs(ewAll[iz]) < 1e-3f) ? 5.8f : 2.4f;
            const float p1 = (std::abs(ewAll[iz + 1]) < 1e-3f) ? 5.8f : 2.4f;
            const float z0 = ewAll[iz] + p0;
            const float z1 = ewAll[iz + 1] - p1;
            if (z1 - z0 >= 10.0f) {
                DrawWorldRect(dl, x0, z0, x1, z1, b, rMin, rMax, blockCol, blockBorder, 1.0f);
            }
        }
    }

    // 5. Raised Western Citadel Mound, Battered Walls & Eastern Ceremonial Ramp
    const ImU32 citadelBase   = state.lampsLit ? IM_COL32(52, 46, 48, 255) : IM_COL32(118, 96, 72, 250);
    const ImU32 citadelWall   = state.lampsLit ? IM_COL32(132, 76, 56, 255) : IM_COL32(174, 92, 62, 255);
    const ImU32 citadelStruct = state.lampsLit ? IM_COL32(92, 56, 48, 255) : IM_COL32(162, 84, 56, 255);
    DrawWorldRect(dl, -184.0f, -136.0f, -66.0f, 136.0f, b, rMin, rMax, citadelBase, citadelWall, 2.0f);
    // Eastern Ceremonial Brick Ramp
    DrawWorldRect(dl, -67.0f, -4.6f, -22.5f, 4.6f, b, rMin, rMax, IM_COL32(182, 108, 68, 255), IM_COL32(230, 178, 120, 210));

    // Great Bath Precinct (sandstone deck + vivid turquoise tank!)
    DrawWorldRect(dl, -128.0f, -58.8f, -106.0f, -33.2f, b, rMin, rMax, IM_COL32(194, 170, 126, 255), citadelWall);
    DrawWorldRect(dl, -121.5f, -52.0f, -114.5f, -40.0f, b, rMin, rMax, IM_COL32(42, 186, 188, 255), IM_COL32(226, 214, 182, 255));
    // Citadel Granary Warehouse & Pillared Assembly Hall
    DrawWorldRect(dl, -163.0f, -48.0f, -145.0f, -20.0f, b, rMin, rMax, citadelStruct, blockBorder);
    DrawWorldRect(dl, -136.5f,  46.0f, -107.5f,  66.0f, b, rMin, rMax, citadelStruct, blockBorder);
    // Citadel College Houses
    const std::array<std::array<float, 4>, 14> citHouses = {{
        { -100.0f, -55.0f, -84.0f, -41.0f }, {  -98.0f, -31.0f, -86.0f, -17.0f },
        {  -99.0f,  16.0f, -85.0f,  32.0f }, {  -99.0f,  40.0f, -85.0f,  52.0f },
        { -163.0f, -62.0f, -149.0f,-50.0f }, { -161.0f, -80.0f, -151.0f,-72.0f },
        { -164.0f,  19.0f, -148.0f, 33.0f }, { -163.0f,  46.0f, -149.0f, 58.0f },
        { -161.0f,  72.0f, -151.0f, 80.0f }, { -130.0f,-103.0f, -118.0f,-89.0f },
        { -105.0f,-104.0f,  -91.0f,-88.0f }, { -130.0f,  89.0f, -118.0f,103.0f },
        { -105.0f,  88.0f,  -91.0f,104.0f }, { -152.0f,  93.0f, -144.0f,103.0f },
    }};
    for (const auto& h : citHouses) {
        DrawWorldRect(dl, h[0], h[1], h[2], h[3], b, rMin, rMax, citadelStruct, blockBorder);
    }

    // 6. Indigenous Roadside Pipal & Neem Tree Dots
    const ImU32 treeCol = IM_COL32(62, 148, 66, 215);
    const float treeR = detailed ? 3.0f : 2.1f;
    for (float tz = -172.0f; tz <= 172.0f; tz += 22.0f) {
        if (std::abs(tz) < 10.5f) continue;
        dl->AddCircleFilled(WorldToMap(-23.8f, tz, b, rMin, rMax), treeR, treeCol);
        dl->AddCircleFilled(WorldToMap(203.8f, tz, b, rMin, rMax), treeR, treeCol);
    }

    // 7. 12 Harappan Terracotta Oil Lamps (warm amber glow pips when lit at dusk/night)
    if (state.lampsLit) {
        const std::array<std::pair<float, float>, 12> lampXZ = {{
            {-124.3f,-53.4f}, {-111.7f,-53.4f}, {-124.3f,-46.0f}, {-111.7f,-46.0f},
            {-124.3f,-38.6f}, {-111.7f,-38.6f}, { -64.8f, -9.8f}, { -64.8f,  9.8f},
            { -22.2f, -4.8f}, { -22.2f,  4.8f}, {  41.6f, -4.8f}, {  50.4f,  4.8f}
        }};
        for (const auto& [lx, lz] : lampXZ) {
            const ImVec2 lp = WorldToMap(lx, lz, b, rMin, rMax);
            dl->AddCircleFilled(lp, detailed ? 5.5f : 4.0f, IM_COL32(255, 162, 48, 72));
            dl->AddCircleFilled(lp, detailed ? 2.4f : 1.8f, IM_COL32(255, 206, 98, 255));
        }
    }

    // 8. Live 220 Harappan Citizens (subtle warm coral dots)
    if (state.citizenStates != nullptr && state.numCitizens > 0) {
        const ImU32 citCol = IM_COL32(236, 146, 112, detailed ? 175 : 195);
        const float citR = detailed ? 1.8f : 1.5f;
        for (int i = 0; i < state.numCitizens; ++i) {
            const float cx = state.citizenStates[static_cast<size_t>(i) * 6u + 0u];
            const float cz = state.citizenStates[static_cast<size_t>(i) * 6u + 2u];
            dl->AddCircleFilled(WorldToMap(cx, cz, b, rMin, rMax), citR, citCol);
        }
    }

    // 9. Live 14 Jolt Wheeled Bullock Carts (bright golden markers)
    if (state.cartStates != nullptr && state.numCarts > 0) {
        const ImU32 cartCol = IM_COL32(255, 212, 76, 255);
        const float sz = detailed ? 3.4f : 2.8f;
        for (int i = 0; i < state.numCarts; ++i) {
            const float cx = state.cartStates[static_cast<size_t>(i) * 13u + 0u];
            const float cz = state.cartStates[static_cast<size_t>(i) * 13u + 2u];
            const ImVec2 cp = WorldToMap(cx, cz, b, rMin, rMax);
            dl->AddRectFilled(ImVec2(cp.x - sz, cp.y - sz), ImVec2(cp.x + sz, cp.y + sz), cartCol, 1.0f);
            dl->AddRect(ImVec2(cp.x - sz, cp.y - sz), ImVec2(cp.x + sz, cp.y + sz), IM_COL32(36, 24, 12, 230), 1.0f);
        }
    }

    // 10. Player Avatar / Active Camera Directional Marker & View Frustum Cone
    const ImVec2 pPos = WorldToMap(state.focusX, state.focusZ, b, rMin, rMax);
    const float fx = std::sin(state.headingYawRad);
    const float fz = std::cos(state.headingYawRad);
    const float rx = -fz;
    const float rz =  fx;

    // Soft cyan view cone
    const float coneLen = detailed ? 24.0f : 20.0f;
    const float coneHalfW = detailed ? 12.0f : 10.0f;
    const ImVec2 cL(pPos.x + fx * coneLen - rx * coneHalfW, pPos.y + fz * coneLen - rz * coneHalfW);
    const ImVec2 cR(pPos.x + fx * coneLen + rx * coneHalfW, pPos.y + fz * coneLen + rz * coneHalfW);
    dl->AddTriangleFilled(pPos, cL, cR, IM_COL32(72, 235, 224, 58));

    // Crisp directional player chevron arrow
    const float arrowTip = detailed ? 8.5f : 7.5f;
    const float arrowBack = detailed ? 5.5f : 4.8f;
    const float arrowSide = detailed ? 5.4f : 4.8f;
    const ImVec2 aTip (pPos.x + fx * arrowTip,  pPos.y + fz * arrowTip);
    const ImVec2 aLeft(pPos.x - fx * arrowBack - rx * arrowSide, pPos.y - fz * arrowBack - rz * arrowSide);
    const ImVec2 aRight(pPos.x - fx * arrowBack + rx * arrowSide, pPos.y - fz * arrowBack + rz * arrowSide);
    dl->AddTriangleFilled(aTip, aLeft, aRight, IM_COL32(76, 248, 222, 255));
    dl->AddTriangle(aTip, aLeft, aRight, IM_COL32(12, 26, 32, 255), 1.6f);

    dl->PopClipRect();
}

} // namespace

void MohenjoDaroMapOverlay::OnImGuiRender(const MohenjoDaroMapState& state) {
    const float vpW = state.vpMaxX - state.vpMinX;
    const float vpH = state.vpMaxY - state.vpMinY;
    if (vpW < 240.0f || vpH < 200.0f) {
        return;
    }

    const bool isExpanded = (state.expanded != nullptr) && (*state.expanded);

    // -------------------------------------------------------------------------
    // 1. Compact Top-Right Viewport Minimap (floating HUD inside Viewport corner)
    // -------------------------------------------------------------------------
    if (!isExpanded) {
        const float mapSize = std::clamp(std::min(vpW, vpH) * 0.27f, 152.0f, 196.0f);
        const float pad = 12.0f;
        const ImVec2 winPos(state.vpMaxX - mapSize - pad, state.vpMinY + pad);
        const ImVec2 winSize(mapSize, mapSize + 22.0f);

        ImGui::SetNextWindowPos(winPos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(winSize, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(4.0f, 4.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.08f, 0.10f, 0.86f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.76f, 0.54f, 0.28f, 0.82f));

        constexpr ImGuiWindowFlags kMiniFlags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking;

        if (ImGui::Begin("##MohenjoDaroMiniMap", nullptr, kMiniFlags)) {
            const ImVec2 pMin = ImGui::GetCursorScreenPos();
            const ImVec2 pMax(pMin.x + mapSize - 8.0f, pMin.y + mapSize - 8.0f);

            // Tactical zoom window centered smoothly on Player Avatar (or Camera)
            constexpr float kHalfSpan = 92.0f;
            const float cx = std::clamp(state.focusX, -110.0f, 188.0f);
            const float cz = std::clamp(state.focusZ, -120.0f, 120.0f);
            const MapBounds miniBounds{ cx - kHalfSpan, cx + kHalfSpan, cz - kHalfSpan, cz + kHalfSpan };

            ImDrawList* dl = ImGui::GetWindowDrawList();
            DrawCityCartography(dl, state, miniBounds, pMin, pMax, /*detailed=*/false);
            dl->AddRect(pMin, pMax, IM_COL32(214, 158, 86, 220), 4.0f, 0, 1.5f);

            // Crisp North ('N') compass pip at top-center
            const ImVec2 nCenter((pMin.x + pMax.x) * 0.5f, pMin.y + 9.0f);
            dl->AddCircleFilled(nCenter, 8.0f, IM_COL32(24, 20, 18, 225));
            dl->AddCircle(nCenter, 8.0f, IM_COL32(232, 178, 96, 240), 0, 1.2f);
            dl->AddText(ImVec2(nCenter.x - 3.5f, nCenter.y - 6.5f), IM_COL32(248, 214, 122, 255), "N");

            // Clicking anywhere on the minimap expands the full-city map
            ImGui::InvisibleButton("##MiniMapExpandHit", ImVec2(mapSize - 8.0f, mapSize - 8.0f));
            if (ImGui::IsItemHovered()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Click or press [M] to expand Mohenjo-daro Map");
            }
            if (ImGui::IsItemClicked() && state.expanded != nullptr) {
                *state.expanded = true;
            }

            // Compact footer hint & coordinates
            char footer[64]{};
            std::snprintf(footer, sizeof(footer), "[M] Map  |  %.0f, %.0f", state.focusX, state.focusZ);
            ImGui::TextColored(ImVec4(0.92f, 0.78f, 0.50f, 1.0f), "%s", footer);
        }
        ImGui::End();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);
        return;
    }

    // -------------------------------------------------------------------------
    // 2. Expanded Full-City Mohenjo-daro Map Modal Overlay ([M] Toggle + [X] Close)
    // -------------------------------------------------------------------------
    const float modalW = std::clamp(vpW * 0.78f, 440.0f, 820.0f);
    const float modalH = std::clamp(vpH * 0.80f, 360.0f, 680.0f);
    const ImVec2 modalPos(state.vpMinX + (vpW - modalW) * 0.5f, state.vpMinY + (vpH - modalH) * 0.5f);

    ImGui::SetNextWindowPos(modalPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(modalW, modalH), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.07f, 0.08f, 0.10f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.84f, 0.60f, 0.30f, 0.92f));

    constexpr ImGuiWindowFlags kModalFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;

    if (ImGui::Begin("##MohenjoDaroExpandedMap", nullptr, kModalFlags)) {
        // Header Bar with Title, Coordinates & Prominent Close ('X') Button
        ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.44f, 1.0f),
            "Mohenjo-daro (Mature Harappan c. 2500 BCE) — City Map");
        ImGui::SameLine();
        ImGui::TextDisabled("  (X=%.1f, Z=%.1f, Y=%.1fm | %.2fh)",
            state.focusX, state.focusZ, state.focusY, state.solarHour);

        const float closeBtnW = 30.0f;
        ImGui::SameLine(modalW - closeBtnW - 14.0f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.62f, 0.20f, 0.16f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f, 0.26f, 0.20f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.14f, 0.12f, 1.0f));
        if (ImGui::Button("X##CloseExpandedMap", ImVec2(closeBtnW, 24.0f))) {
            *state.expanded = false;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Close Map (M or Esc)");
        }
        ImGui::PopStyleColor(3);
        ImGui::Separator();

        // Main Cartographic Canvas maintaining aspect ratio across the full 490 x 430 m city
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const float canvasW = std::max(avail.x, 120.0f);
        const float canvasH = std::max(avail.y - 28.0f, 120.0f);
        const ImVec2 cMin = ImGui::GetCursorScreenPos();
        const ImVec2 cMax(cMin.x + canvasW, cMin.y + canvasH);

        constexpr float kFullW = 490.0f;
        constexpr float kFullH = 430.0f;
        const float aspectCanvas = canvasW / canvasH;
        const float aspectWorld = kFullW / kFullH;
        float spanX = kFullW;
        float spanZ = kFullH;
        if (aspectCanvas > aspectWorld) {
            spanX = spanZ * aspectCanvas;
        } else {
            spanZ = spanX / aspectCanvas;
        }
        const float midX = 36.0f;
        const float midZ = 0.0f;
        const MapBounds fullBounds{ midX - spanX * 0.5f, midX + spanX * 0.5f, midZ - spanZ * 0.5f, midZ + spanZ * 0.5f };

        ImDrawList* dl = ImGui::GetWindowDrawList();
        DrawCityCartography(dl, state, fullBounds, cMin, cMax, /*detailed=*/true);
        dl->AddRect(cMin, cMax, IM_COL32(218, 166, 92, 220), 4.0f, 0, 1.5f);

        // North Compass Rose in Top-Left of Expanded Canvas
        const ImVec2 rose(cMin.x + 24.0f, cMin.y + 24.0f);
        dl->AddCircleFilled(rose, 14.0f, IM_COL32(18, 20, 26, 225));
        dl->AddCircle(rose, 14.0f, IM_COL32(236, 184, 102, 240), 0, 1.5f);
        dl->AddText(ImVec2(rose.x - 4.0f, rose.y - 7.0f), IM_COL32(252, 218, 128, 255), "N");

        // Landmark Pins, Readable Labels & Optional Avatar Fast-Travel Clicks
        const ImVec2 mouse = ImGui::GetMousePos();
        const bool clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsWindowHovered();
        for (const auto& lm : kLandmarks) {
            const ImVec2 pt = WorldToMap(lm.x, lm.z, fullBounds, cMin, cMax);
            const ImVec2 txtSz = ImGui::CalcTextSize(lm.label);
            const ImVec2 boxMin(pt.x - txtSz.x * 0.5f - 5.0f, pt.y - txtSz.y * 0.5f - 3.0f);
            const ImVec2 boxMax(pt.x + txtSz.x * 0.5f + 5.0f, pt.y + txtSz.y * 0.5f + 3.0f);

            const bool canTeleport = state.avatarMode && lm.fastTravelable && static_cast<bool>(state.onFastTravel);
            const bool hovered = canTeleport &&
                (mouse.x >= boxMin.x && mouse.x <= boxMax.x && mouse.y >= boxMin.y && mouse.y <= boxMax.y);

            const ImU32 bgCol = hovered ? IM_COL32(174, 104, 42, 240) : IM_COL32(18, 20, 26, 200);
            const ImU32 brCol = hovered ? IM_COL32(255, 226, 134, 255) : IM_COL32(186, 144, 86, 175);
            dl->AddRectFilled(boxMin, boxMax, bgCol, 4.0f);
            dl->AddRect(boxMin, boxMax, brCol, 4.0f, 0, hovered ? 1.6f : 1.0f);
            dl->AddText(ImVec2(boxMin.x + 5.0f, boxMin.y + 3.0f),
                hovered ? IM_COL32(255, 250, 232, 255) : IM_COL32(242, 224, 184, 245), lm.label);

            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                ImGui::SetTooltip("Click to Fast-Travel Avatar to %s", lm.label);
                if (clicked) {
                    state.onFastTravel(lm.teleportX, lm.teleportZ, lm.teleportYawDeg);
                    *state.expanded = false;
                }
            }
        }

        // Reserve canvas space & render color-coded footer legend
        ImGui::Dummy(ImVec2(canvasW, canvasH));
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.30f, 0.97f, 0.87f, 1.0f), "[Arrow] You");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.00f, 0.83f, 0.30f, 1.0f), "  [Square] Bullock Carts (14)");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.92f, 0.57f, 0.44f, 1.0f), "  [Dot] Citizens (220)");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.26f, 0.72f, 0.30f, 1.0f), "  [Green] Trees");
        ImGui::SameLine();
        if (state.avatarMode) {
            ImGui::TextDisabled("  |  Click any landmark to Fast-Travel  |  [M]/[Esc]/[X] Close");
        } else {
            ImGui::TextDisabled("  |  Press [M], [Esc], or [X] to Close");
        }
    }
    ImGui::End();
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
}

} // namespace RealityTransformer
