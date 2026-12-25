#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace AlchemyTheme
{
    // Global UI Theme switch: false = Obsidian Aurora Dark (default), true = MUZE Alabaster Light
    inline bool lightMode = false;

    // ---- Dynamic Palette Accessors (Dark Obsidian Aurora <-> Light MUZE Silver) ----
    inline juce::Colour bgTop()          { return lightMode ? juce::Colour(0xFFF3F4F7) : juce::Colour(0xFF0E1320); }
    inline juce::Colour bgBottom()       { return lightMode ? juce::Colour(0xFFE5E8EF) : juce::Colour(0xFF06080F); }
    inline juce::Colour surfacePill()    { return lightMode ? juce::Colour(0xF5FFFFFF) : juce::Colour(0xEB141A29); }
    inline juce::Colour surfaceCard()    { return lightMode ? juce::Colour(0xFAFFFFFF) : juce::Colour(0xFF131928); }
    inline juce::Colour surfaceCardHi()  { return lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF1B2337); }
    inline juce::Colour surfaceInset()   { return lightMode ? juce::Colour(0xFFECEFF4) : juce::Colour(0xFF0A0E18); }
    inline juce::Colour surfaceHover()   { return lightMode ? juce::Colour(0xFFE8ECF4) : juce::Colour(0xFF1E273B); }

    inline juce::Colour hairline()       { return lightMode ? juce::Colour(0x18101828) : juce::Colour(0x18FFFFFF); }
    inline juce::Colour hairlineBright() { return lightMode ? juce::Colour(0x2E101828) : juce::Colour(0x2EFFFFFF); }
    inline juce::Colour topSpecular()    { return lightMode ? juce::Colour(0xCCFFFFFF) : juce::Colour(0x22FFFFFF); }

    inline juce::Colour auroraTeal()     { return lightMode ? juce::Colour(0xFF0D9488) : juce::Colour(0xFF45E6D0); }
    inline juce::Colour auroraMint()     { return lightMode ? juce::Colour(0xFF10B981) : juce::Colour(0xFF2DD4BF); }
    inline juce::Colour auroraViolet()   { return lightMode ? juce::Colour(0xFF7C3AED) : juce::Colour(0xFFA78BFA); }
    inline juce::Colour auroraGold()     { return lightMode ? juce::Colour(0xFFD97706) : juce::Colour(0xFFF5C26B); }
    inline juce::Colour auroraCoral()    { return lightMode ? juce::Colour(0xFFEA580C) : juce::Colour(0xFFFB923C); }

    inline juce::Colour textPrimary()    { return lightMode ? juce::Colour(0xFF111827) : juce::Colour(0xFFF8FAFC); }
    inline juce::Colour textSecondary()  { return lightMode ? juce::Colour(0xFF334155) : juce::Colour(0xFFCBD5E1); }
    inline juce::Colour textMuted()      { return lightMode ? juce::Colour(0xFF64748B) : juce::Colour(0xFF94A3B8); }
    inline juce::Colour textDim()        { return lightMode ? juce::Colour(0xFF94A3B8) : juce::Colour(0xFF64748B); }

    // Legacy constant aliases for compatibility where static accents are helpful
    inline const juce::Colour bgObsidian     { 0xFF0B0E15 };
    inline const juce::Colour auroraTealDef  { 0xFF45E6D0 };
    inline const juce::Colour auroraMintDef  { 0xFF2DD4BF };
    inline const juce::Colour auroraVioletDef{ 0xFFA78BFA };
    inline const juce::Colour auroraGoldDef  { 0xFFF5C26B };
    inline const juce::Colour auroraCoralDef { 0xFFFB923C };

    // Crisp minimalist 1.6px vector runic/audio icons
    inline void drawMacroIcon(juce::Graphics& g, int index, juce::Rectangle<float> area, juce::Colour col)
    {
        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float r  = std::min(area.getWidth(), area.getHeight()) * 0.44f;

        if (!lightMode)
        {
            g.setColour(col.withAlpha(0.18f));
            g.fillEllipse(cx - r * 1.15f, cy - r * 1.15f, r * 2.3f, r * 2.3f);
        }

        g.setColour(col);
        juce::Path p;
        switch (index)
        {
            case 0: // STYLE — 4-point astral diamond star
                p.startNewSubPath(cx, cy - r);
                p.lineTo(cx + r * 0.30f, cy - r * 0.30f);
                p.lineTo(cx + r, cy);
                p.lineTo(cx + r * 0.30f, cy + r * 0.30f);
                p.lineTo(cx, cy + r);
                p.lineTo(cx - r * 0.30f, cy + r * 0.30f);
                p.lineTo(cx - r, cy);
                p.lineTo(cx - r * 0.30f, cy - r * 0.30f);
                p.closeSubPath();
                g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;

            case 1: // INTENSITY — stylized vocal spark / flame
                p.startNewSubPath(cx, cy - r);
                p.quadraticTo(cx + r * 0.82f, cy - r * 0.08f, cx + r * 0.58f, cy + r * 0.54f);
                p.quadraticTo(cx, cy + r * 1.12f, cx - r * 0.58f, cy + r * 0.54f);
                p.quadraticTo(cx - r * 0.82f, cy - r * 0.08f, cx, cy - r);
                g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 2.0f, cy + r * 0.24f, 4.0f, 4.0f);
                break;

            case 2: // AIR — triple sleek breeze waves
                for (int k = -1; k <= 1; ++k)
                {
                    const float y = cy + static_cast<float>(k) * (r * 0.46f);
                    p.startNewSubPath(cx - r * 0.84f, y);
                    p.cubicTo(cx - r * 0.26f, y - r * 0.28f, cx + r * 0.26f, y + r * 0.28f, cx + r * 0.84f, y);
                }
                g.strokePath(p, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;

            case 3: // BODY — foundation prism
                p.startNewSubPath(cx, cy - r * 0.88f);
                p.lineTo(cx + r * 0.84f, cy + r * 0.74f);
                p.lineTo(cx - r * 0.84f, cy + r * 0.74f);
                p.closeSubPath();
                p.startNewSubPath(cx - r * 0.42f, cy + r * 0.26f);
                p.lineTo(cx + r * 0.42f, cy + r * 0.26f);
                g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;

            case 4: // SPACE — concentric orbital nebula rings
                g.drawEllipse(cx - r * 0.90f, cy - r * 0.90f, r * 1.80f, r * 1.80f, 1.35f);
                g.drawEllipse(cx - r * 0.46f, cy - r * 0.46f, r * 0.92f, r * 0.92f, 1.45f);
                g.fillEllipse(cx - 2.0f, cy - 2.0f, 4.0f, 4.0f);
                break;

            case 5: // TUNE — harmonic pitch-lock sine + center lock dot
            default:
                p.startNewSubPath(cx - r * 0.95f, cy);
                p.cubicTo(cx - r * 0.48f, cy - r * 1.02f, cx - r * 0.12f, cy - r * 1.02f, cx, cy);
                p.cubicTo(cx + r * 0.12f, cy + r * 1.02f, cx + r * 0.48f, cy + r * 1.02f, cx + r * 0.95f, cy);
                g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 2.2f, cy - 2.2f, 4.4f, 4.4f);
                break;
        }
    }

    // Sleek Luminous Astral Halo & Precision Astrolabe Geometry (zero flat cutout polygons!)
    inline void drawAstralSigil(juce::Graphics& g,
                                juce::Point<float> center,
                                float radius,
                                float animPhase,
                                float intensity,
                                float audioEnergy,
                                bool active)
    {
        const float mul = active ? 1.0f : 0.24f;
        const float breathe = 1.0f + 0.025f * std::sin(animPhase * 1.8f) + audioEnergy * 0.08f;
        const float r = radius * breathe;

        const auto teal   = auroraTeal();
        const auto violet = auroraViolet();
        const auto gold   = auroraGold();

        // 1. Multi-layered soft ambient aurora radial glow (smooth, atmospheric, never flat)
        {
            const float glowAlpha = lightMode ? 0.11f : 0.19f;
            juce::ColourGradient halo(
                teal.withAlpha((glowAlpha + intensity * 0.07f + audioEnergy * 0.12f) * mul),
                center.x - r * 0.12f, center.y - r * 0.10f,
                juce::Colours::transparentBlack,
                center.x + r * 1.45f, center.y,
                true);
            halo.addColour(0.32, violet.withAlpha((glowAlpha * 0.72f) * mul));
            halo.addColour(0.68, gold.withAlpha((glowAlpha * 0.35f) * mul));
            g.setGradientFill(halo);
            g.fillEllipse(center.x - r * 1.50f, center.y - r * 1.50f, r * 3.0f, r * 3.0f);

            // Soft secondary violet orb slightly offset for cinematic depth
            juce::ColourGradient orb2(
                violet.withAlpha((lightMode ? 0.07f : 0.14f) * mul),
                center.x + r * 0.26f, center.y + r * 0.14f,
                juce::Colours::transparentBlack,
                center.x + r * 1.25f, center.y + r * 0.14f,
                true);
            g.setGradientFill(orb2);
            g.fillEllipse(center.x - r * 0.90f, center.y - r * 0.95f, r * 2.25f, r * 2.25f);
        }

        // 2. Precision Astrolabe Outer & Inner Concentric Rings with Gradient Rim Sheen
        const float ringAlpha = lightMode ? 0.26f : 0.34f;
        {
            juce::ColourGradient ringGrad(teal.withAlpha(ringAlpha * mul), center.x - r, center.y - r,
                                          violet.withAlpha(ringAlpha * mul), center.x + r, center.y + r, false);
            ringGrad.addColour(0.5, gold.withAlpha(ringAlpha * 0.85f * mul));
            g.setGradientFill(ringGrad);
            g.drawEllipse(center.x - r, center.y - r, r * 2.0f, r * 2.0f, 1.25f);
        }

        g.setColour(violet.withAlpha((lightMode ? 0.16f : 0.22f) * mul));
        g.drawEllipse(center.x - r * 0.89f, center.y - r * 0.89f, r * 1.78f, r * 1.78f, 0.85f);

        g.setColour(teal.withAlpha((lightMode ? 0.13f : 0.18f) * mul));
        g.drawEllipse(center.x - r * 0.72f, center.y - r * 0.72f, r * 1.44f, r * 1.44f, 0.8f);

        // 3. Precision Degree Tick Ring (48 fine studio dial ticks around outer bezel)
        for (int i = 0; i < 48; ++i)
        {
            const float a = (static_cast<float>(i) / 48.0f) * juce::MathConstants<float>::twoPi + animPhase * 0.03f;
            const bool major = (i % 4 == 0);
            const float r0 = r * (major ? 0.93f : 0.965f);
            const float r1 = r * 1.00f;
            g.setColour((major ? gold : teal).withAlpha((major ? (lightMode ? 0.42f : 0.46f) : (lightMode ? 0.16f : 0.18f)) * mul));
            g.drawLine(center.x + std::cos(a) * r0, center.y + std::sin(a) * r0,
                       center.x + std::cos(a) * r1, center.y + std::sin(a) * r1,
                       major ? 1.25f : 0.75f);
        }

        // 4. Subtle Rotating Glowing Arcs along the perimeter (reactive to audio energy)
        if (active)
        {
            for (int k = 0; k < 2; ++k)
            {
                const float startA = animPhase * (k == 0 ? 0.35f : -0.25f) + k * juce::MathConstants<float>::pi;
                const float span = 0.65f + audioEnergy * 0.75f;
                juce::Path arc;
                arc.addCentredArc(center.x, center.y, r, r, 0.0f, startA, startA + span, true);
                const auto arcCol = (k == 0) ? teal : violet;
                g.setColour(arcCol.withAlpha(0.22f * mul));
                g.strokePath(arc, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(arcCol.withAlpha(0.82f * mul));
                g.strokePath(arc, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // 5. Whisper-Delicate Interlocking Sacred Geometry (never crowds typography)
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

        const float geoAlpha = lightMode ? 0.13f : 0.17f;
        drawPoly(3, r * 0.87f,  animPhase * 0.09f, teal.withAlpha(geoAlpha * mul), 0.9f);
        drawPoly(3, r * 0.87f,  animPhase * 0.09f + juce::MathConstants<float>::pi, violet.withAlpha(geoAlpha * mul), 0.9f);
        drawPoly(4, r * 0.72f, -animPhase * 0.07f, gold.withAlpha((geoAlpha * 0.85f) * mul), 0.85f);

        // 6. 4 Cardinal Glowing Orbital Nodes
        for (int i = 0; i < 4; ++i)
        {
            const float a = (static_cast<float>(i) / 4.0f) * juce::MathConstants<float>::twoPi + animPhase * 0.03f;
            const float nx = center.x + std::cos(a) * r;
            const float ny = center.y + std::sin(a) * r;
            g.setColour(gold.withAlpha(0.28f * mul));
            g.fillEllipse(nx - 5.5f, ny - 5.5f, 11.0f, 11.0f);
            g.setColour(gold.withAlpha(0.92f * mul));
            g.fillEllipse(nx - 2.3f, ny - 2.3f, 4.6f, 4.6f);
        }
    }
} // namespace AlchemyTheme

class AlchemyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AlchemyLookAndFeel() { refreshThemeColours(); }

    void refreshThemeColours()
    {
        setColour(juce::ResizableWindow::backgroundColourId, AlchemyTheme::bgTop());
        setColour(juce::ComboBox::backgroundColourId, AlchemyTheme::surfaceCard());
        setColour(juce::ComboBox::outlineColourId, AlchemyTheme::hairlineBright());
        setColour(juce::ComboBox::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::ComboBox::arrowColourId, AlchemyTheme::auroraTeal());

        setColour(juce::PopupMenu::backgroundColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF101624));
        setColour(juce::PopupMenu::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::PopupMenu::highlightedBackgroundColourId, AlchemyTheme::auroraTeal().withAlpha(0.20f));
        setColour(juce::PopupMenu::highlightedTextColourId, AlchemyTheme::textPrimary());

        setColour(juce::TextEditor::backgroundColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF121827));
        setColour(juce::TextEditor::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::TextEditor::outlineColourId, AlchemyTheme::hairlineBright());
        setColour(juce::TextEditor::focusedOutlineColourId, AlchemyTheme::auroraTeal().withAlpha(0.82f));
        setColour(juce::TextEditor::highlightColourId, AlchemyTheme::auroraTeal().withAlpha(0.26f));

        setColour(juce::Slider::trackColourId, AlchemyTheme::auroraTeal());
        setColour(juce::Slider::thumbColourId, AlchemyTheme::textPrimary());
        setColour(juce::Slider::textBoxTextColourId, AlchemyTheme::textPrimary());
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                          const juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const float trackH = 4.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float left = static_cast<float>(x) + 7.0f;
        const float right = static_cast<float>(x + width) - 7.0f;
        const float clampedPos = juce::jlimit(left, right, sliderPos);

        // Recessed track groove
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x220F172A) : juce::Colours::white.withAlpha(0.11f));
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, right - left, trackH, 2.25f);

        // Luminous active fill
        const auto accent = slider.findColour(juce::Slider::trackColourId);
        const float fillW = std::max(0.0f, clampedPos - left);
        if (!AlchemyTheme::lightMode && fillW > 1.0f)
        {
            g.setColour(accent.withAlpha(0.24f));
            g.fillRoundedRectangle(left, cy - trackH * 0.9f, fillW, trackH * 1.8f, 3.5f);
        }
        g.setColour(accent);
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, fillW, trackH, 2.25f);

        // Precision tactile thumb with halo
        g.setColour(accent.withAlpha(AlchemyTheme::lightMode ? 0.25f : 0.34f));
        g.fillEllipse(clampedPos - 8.5f, cy - 8.5f, 17.0f, 17.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colours::white : juce::Colours::white);
        g.fillEllipse(clampedPos - 5.2f, cy - 5.2f, 10.4f, 10.4f);
        g.setColour(accent);
        g.drawEllipse(clampedPos - 5.2f, cy - 5.2f, 10.4f, 10.4f, 1.3f);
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
        const float ax = bounds.getRight() - 12.0f;
        const float ay = bounds.getCentreY() - 1.5f;
        juce::Path arrow;
        arrow.startNewSubPath(ax - 3.2f, ay);
        arrow.lineTo(ax, ay + 3.4f);
        arrow.lineTo(ax + 3.2f, ay);
        g.setColour(AlchemyTheme::textMuted());
        g.strokePath(arrow, juce::PathStrokeType(1.35f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

    void fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.findColour(juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle(b, std::min(b.getHeight() * 0.5f, 17.0f));
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.hasKeyboardFocus(true) ? te.findColour(juce::TextEditor::focusedOutlineColourId)
                                              : te.findColour(juce::TextEditor::outlineColourId));
        g.drawRoundedRectangle(b, std::min(b.getHeight() * 0.5f, 17.0f), te.hasKeyboardFocus(true) ? 1.4f : 1.0f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& btn, const juce::Colour& bgCol,
                              bool isHighlighted, bool isDown) override
    {
        if (bgCol.isTransparent() && btn.getButtonText().isEmpty())
            return;

        auto bounds = btn.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = std::min(bounds.getHeight() * 0.5f, 17.0f);
        auto col = bgCol;
        if (isDown) col = AlchemyTheme::lightMode ? col.darker(0.08f) : col.brighter(0.14f);
        else if (isHighlighted) col = AlchemyTheme::lightMode ? col.darker(0.04f) : col.brighter(0.08f);

        g.setColour(col);
        g.fillRoundedRectangle(bounds, corner);

        // Subtle glass specular top rim on filled buttons
        if (!col.isTransparent() && col.getAlpha() > 120)
        {
            g.setColour(AlchemyTheme::topSpecular().withAlpha(0.28f));
            g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + corner * 0.65f, bounds.getRight() - corner * 0.65f);
        }

        g.setColour(btn.getToggleState() ? AlchemyTheme::auroraTeal().withAlpha(0.65f) : AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }
};
