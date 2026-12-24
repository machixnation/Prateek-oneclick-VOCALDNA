#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace AlchemyTheme
{
    // Refined MUZE-style Dark Obsidian Smoked Glass + Arcane Aurora Palette
    inline const juce::Colour bgObsidian     { 0xFF0B0E15 };
    inline const juce::Colour bgObsidianDeep { 0xFF07090F };
    inline const juce::Colour surfacePill    { 0xFF151926 };
    inline const juce::Colour surfaceCard    { 0xFF121622 };
    inline const juce::Colour surfaceHover   { 0xFF1C2233 };
    inline const juce::Colour hairline       { 0x1AFFFFFF };
    inline const juce::Colour hairlineBright { 0x33FFFFFF };

    inline const juce::Colour auroraTeal     { 0xFF5EEAD4 };
    inline const juce::Colour auroraMint     { 0xFF2DD4BF };
    inline const juce::Colour auroraViolet   { 0xFFA78BFA };
    inline const juce::Colour auroraGold     { 0xFFF5C26B };
    inline const juce::Colour auroraCoral    { 0xFFFB923C };
    inline const juce::Colour silverLight    { 0xFFF1F5F9 };
    inline const juce::Colour silverMuted    { 0xFF94A3B8 };
    inline const juce::Colour silverDim      { 0xFF64748B };

    // Minimalist 1.5px glowing runic/audio icons (MUZE elegance + arcane identity)
    inline void drawMacroIcon(juce::Graphics& g, int index, juce::Rectangle<float> area, juce::Colour col)
    {
        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float r  = std::min(area.getWidth(), area.getHeight()) * 0.42f;

        g.setColour(col.withAlpha(0.22f));
        g.fillEllipse(cx - r * 1.15f, cy - r * 1.15f, r * 2.3f, r * 2.3f);

        g.setColour(col);
        juce::Path p;
        switch (index)
        {
            case 0: // STYLE — 4-point astral diamond star
                p.startNewSubPath(cx, cy - r);
                p.lineTo(cx + r * 0.34f, cy - r * 0.34f);
                p.lineTo(cx + r, cy);
                p.lineTo(cx + r * 0.34f, cy + r * 0.34f);
                p.lineTo(cx, cy + r);
                p.lineTo(cx - r * 0.34f, cy + r * 0.34f);
                p.lineTo(cx - r, cy);
                p.lineTo(cx - r * 0.34f, cy - r * 0.34f);
                p.closeSubPath();
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;

            case 1: // INTENSITY — stylized alchemy flame
                p.startNewSubPath(cx, cy - r);
                p.quadraticTo(cx + r * 0.85f, cy - r * 0.1f, cx + r * 0.62f, cy + r * 0.55f);
                p.quadraticTo(cx, cy + r * 1.15f, cx - r * 0.62f, cy + r * 0.55f);
                p.quadraticTo(cx - r * 0.85f, cy - r * 0.1f, cx, cy - r);
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 2.0f, cy + r * 0.25f, 4.0f, 4.0f);
                break;

            case 2: // AIR — triple flowing breeze waves
                for (int k = -1; k <= 1; ++k)
                {
                    const float y = cy + static_cast<float>(k) * (r * 0.48f);
                    p.startNewSubPath(cx - r * 0.85f, y);
                    p.cubicTo(cx - r * 0.25f, y - r * 0.28f, cx + r * 0.25f, y + r * 0.28f, cx + r * 0.85f, y);
                }
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;

            case 3: // BODY — alchemical earth/triangle + foundation bar
                p.startNewSubPath(cx, cy - r * 0.9f);
                p.lineTo(cx + r * 0.88f, cy + r * 0.78f);
                p.lineTo(cx - r * 0.88f, cy + r * 0.78f);
                p.closeSubPath();
                p.startNewSubPath(cx - r * 0.45f, cy + r * 0.28f);
                p.lineTo(cx + r * 0.45f, cy + r * 0.28f);
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;

            case 4: // SPACE — concentric orbital nebula rings
                g.drawEllipse(cx - r * 0.92f, cy - r * 0.92f, r * 1.84f, r * 1.84f, 1.3f);
                g.drawEllipse(cx - r * 0.45f, cy - r * 0.45f, r * 0.9f, r * 0.9f, 1.4f);
                g.fillEllipse(cx - 2.0f, cy - 2.0f, 4.0f, 4.0f);
                break;

            case 5: // TUNE — harmonic sine lock wave
            default:
                p.startNewSubPath(cx - r, cy);
                p.cubicTo(cx - r * 0.5f, cy - r * 1.05f, cx - r * 0.1f, cy - r * 1.05f, cx, cy);
                p.cubicTo(cx + r * 0.1f, cy + r * 1.05f, cx + r * 0.5f, cy + r * 1.05f, cx + r, cy);
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 2.2f, cy - 2.2f, 4.4f, 4.4f);
                break;
        }
    }

    // Refined whisper-thin rotating Astral Sigil & pulsing inner aurora flame
    inline void drawAstralSigil(juce::Graphics& g,
                                juce::Point<float> center,
                                float radius,
                                float animPhase,
                                float intensity,
                                float audioEnergy,
                                bool active)
    {
        const float mul = active ? 1.0f : 0.22f;
        const float pulse = (0.93f + 0.07f * std::sin(animPhase * 2.2f) + audioEnergy * 0.16f) * mul;
        const float r = radius * (0.94f + 0.06f * pulse);

        // 1. Soft Aurora Halo Glow (Teal -> Violet -> Gold inner warmth)
        {
            juce::ColourGradient halo(
                auroraGold.withAlpha((0.14f + intensity * 0.10f + audioEnergy * 0.12f) * mul),
                center.x, center.y,
                juce::Colours::transparentBlack,
                center.x + r * 1.35f, center.y,
                true);
            halo.addColour(0.38, auroraTeal.withAlpha((0.12f + intensity * 0.07f) * mul));
            halo.addColour(0.68, auroraViolet.withAlpha(0.09f * mul));
            g.setGradientFill(halo);
            g.fillEllipse(center.x - r * 1.35f, center.y - r * 1.35f, r * 2.7f, r * 2.7f);
        }

        // 2. Pulsing Ethereal Inner Flame Core (subtle so hero typography stays razor-legible)
        if (active)
        {
            for (int layer = 0; layer < 3; ++layer)
            {
                const float fScale = (0.58f - layer * 0.14f) * (0.88f + intensity * 0.22f + audioEnergy * 0.22f);
                const float fr = r * fScale;
                juce::Path flame;
                const int steps = 40;
                for (int i = 0; i <= steps; ++i)
                {
                    const float a = (static_cast<float>(i) / steps) * juce::MathConstants<float>::twoPi;
                    const float up = std::max(0.0f, -std::sin(a)) * fr * 0.28f;
                    const float ripple = std::sin(a * (5.0f - layer) + animPhase * (2.6f + layer * 0.9f)) * (fr * 0.08f);
                    const float rad = fr + up + ripple;
                    const float px = center.x + std::cos(a) * rad * 0.92f;
                    const float py = center.y + std::sin(a) * rad;
                    if (i == 0) flame.startNewSubPath(px, py);
                    else        flame.lineTo(px, py);
                }
                flame.closeSubPath();
                const juce::Colour fc = (layer == 0) ? auroraViolet.withAlpha(0.09f)
                                      : (layer == 1) ? auroraTeal.withAlpha(0.11f)
                                                     : auroraGold.withAlpha(0.13f);
                g.setColour(fc);
                g.fillPath(flame);
            }
        }

        // 3. Outer Ultra-Thin Concentric Astrolabe Rings
        g.setColour(auroraTeal.withAlpha(0.22f * mul));
        g.drawEllipse(center.x - r, center.y - r, r * 2.0f, r * 2.0f, 1.0f);

        g.setColour(auroraViolet.withAlpha(0.24f * mul));
        g.drawEllipse(center.x - r * 0.86f, center.y - r * 0.86f, r * 1.72f, r * 1.72f, 0.9f);

        g.setColour(auroraGold.withAlpha(0.20f * mul));
        g.drawEllipse(center.x - r * 0.66f, center.y - r * 0.66f, r * 1.32f, r * 1.32f, 0.85f);

        // 4. Interlocking Rotating Sacred-Geometry Polygons
        auto drawPoly = [&](int sides, float rad, float rot, juce::Colour col, float stroke)
        {
            juce::Path poly;
            for (int i = 0; i <= sides; ++i)
            {
                const float a = rot + (static_cast<float>(i) / sides) * juce::MathConstants<float>::twoPi;
                const float px = center.x + std::cos(a) * rad;
                const float py = center.y + std::sin(a) * rad;
                if (i == 0) poly.startNewSubPath(px, py);
                else        poly.lineTo(px, py);
            }
            poly.closeSubPath();
            g.setColour(col);
            g.strokePath(poly, juce::PathStrokeType(stroke));
        };

        drawPoly(3, r * 0.84f,  animPhase * 0.14f, auroraTeal.withAlpha(0.22f * mul), 1.0f);
        drawPoly(3, r * 0.84f,  animPhase * 0.14f + juce::MathConstants<float>::pi, auroraViolet.withAlpha(0.22f * mul), 1.0f);
        drawPoly(4, r * 0.70f, -animPhase * 0.11f, auroraGold.withAlpha(0.20f * mul), 0.9f);

        // 5. 12 Orbital Constellation Nodes & Subtle Radial Ticks
        for (int i = 0; i < 12; ++i)
        {
            const float a = (static_cast<float>(i) / 12.0f) * juce::MathConstants<float>::twoPi + animPhase * 0.06f;
            const float nx = center.x + std::cos(a) * r;
            const float ny = center.y + std::sin(a) * r;
            const bool major = (i % 3 == 0);
            g.setColour((major ? auroraGold : auroraTeal).withAlpha((major ? 0.55f : 0.30f) * mul));
            const float dotR = major ? 2.4f : 1.5f;
            g.fillEllipse(nx - dotR, ny - dotR, dotR * 2.0f, dotR * 2.0f);
        }
    }
} // namespace AlchemyTheme

class AlchemyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AlchemyLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, AlchemyTheme::bgObsidian);
        setColour(juce::ComboBox::backgroundColourId, AlchemyTheme::surfacePill);
        setColour(juce::ComboBox::outlineColourId, AlchemyTheme::hairlineBright);
        setColour(juce::ComboBox::textColourId, AlchemyTheme::silverLight);
        setColour(juce::ComboBox::arrowColourId, AlchemyTheme::auroraTeal);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF101420));
        setColour(juce::PopupMenu::textColourId, AlchemyTheme::silverLight);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, AlchemyTheme::auroraTeal.withAlpha(0.22f));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xFF131826));
        setColour(juce::TextEditor::textColourId, AlchemyTheme::silverLight);
        setColour(juce::TextEditor::outlineColourId, AlchemyTheme::hairlineBright);
        setColour(juce::TextEditor::focusedOutlineColourId, AlchemyTheme::auroraTeal.withAlpha(0.75f));
        setColour(juce::TextEditor::highlightColourId, AlchemyTheme::auroraTeal.withAlpha(0.28f));
        setColour(juce::Slider::trackColourId, AlchemyTheme::auroraTeal);
        setColour(juce::Slider::thumbColourId, AlchemyTheme::silverLight);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                          const juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const float trackH = 4.0f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float left = static_cast<float>(x) + 6.0f;
        const float right = static_cast<float>(x + width) - 6.0f;
        const float clampedPos = juce::jlimit(left, right, sliderPos);

        // Track background
        g.setColour(juce::Colours::white.withAlpha(0.11f));
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, right - left, trackH, 2.0f);

        // Glowing aurora active fill
        const auto accent = slider.findColour(juce::Slider::trackColourId);
        g.setColour(accent);
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, std::max(0.0f, clampedPos - left), trackH, 2.0f);

        // Tactile luminous thumb
        g.setColour(accent.withAlpha(0.32f));
        g.fillEllipse(clampedPos - 8.0f, cy - 8.0f, 16.0f, 16.0f);
        g.setColour(juce::Colours::white);
        g.fillEllipse(clampedPos - 5.0f, cy - 5.0f, 10.0f, 10.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        const float corner = bounds.getHeight() * 0.5f;
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, corner);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Minimal chevron
        const float ax = bounds.getRight() - 13.0f;
        const float ay = bounds.getCentreY() - 1.5f;
        juce::Path arrow;
        arrow.startNewSubPath(ax - 3.5f, ay);
        arrow.lineTo(ax, ay + 3.5f);
        arrow.lineTo(ax + 3.5f, ay);
        g.setColour(AlchemyTheme::silverMuted);
        g.strokePath(arrow, juce::PathStrokeType(1.3f));
    }

    void fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.findColour(juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle(b, std::min(b.getHeight() * 0.5f, 16.0f));
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.hasKeyboardFocus(true) ? te.findColour(juce::TextEditor::focusedOutlineColourId)
                                              : te.findColour(juce::TextEditor::outlineColourId));
        g.drawRoundedRectangle(b, std::min(b.getHeight() * 0.5f, 16.0f), 1.0f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& btn, const juce::Colour& bgCol,
                              bool isHighlighted, bool isDown) override
    {
        if (bgCol.isTransparent() && btn.getButtonText().isEmpty())
            return;

        auto bounds = btn.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = std::min(bounds.getHeight() * 0.5f, 14.0f);
        auto col = bgCol;
        if (isDown) col = col.brighter(0.14f);
        else if (isHighlighted) col = col.brighter(0.08f);

        g.setColour(col);
        g.fillRoundedRectangle(bounds, corner);
        g.setColour(btn.getToggleState() ? AlchemyTheme::auroraTeal.withAlpha(0.55f) : AlchemyTheme::hairlineBright);
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }
};
