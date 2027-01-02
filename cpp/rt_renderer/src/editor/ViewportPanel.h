#pragma once

#include <cstdint>

namespace RealityTransformer {

class ViewportPanel {
public:
    ViewportPanel() = default;

    void OnImGuiRender(uint32_t displayTexId);

    uint32_t GetWidth() const noexcept { return m_Width; }
    uint32_t GetHeight() const noexcept { return m_Height; }
    bool IsHovered() const noexcept { return m_Hovered; }
    bool IsFocused() const noexcept { return m_Focused; }
    float GetContentMinX() const noexcept { return m_ContentMinX; }
    float GetContentMinY() const noexcept { return m_ContentMinY; }
    float GetContentMaxX() const noexcept { return m_ContentMaxX; }
    float GetContentMaxY() const noexcept { return m_ContentMaxY; }

private:
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;
    bool m_Hovered = false;
    bool m_Focused = false;
    float m_ContentMinX = 0.0f;
    float m_ContentMinY = 0.0f;
    float m_ContentMaxX = 0.0f;
    float m_ContentMaxY = 0.0f;
};

} // namespace RealityTransformer
