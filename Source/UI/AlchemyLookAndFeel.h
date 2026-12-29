#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace AlchemyTheme
{
    // Global UI Theme switch: false = Carbon Obsidian Studio (default), true = Titanium Lab Light
    inline bool lightMode = false;

    // ---- Signature VOXDNA Hardware Palette (Carbon/Amber/Bio-Cyan/Crimson <-> Titanium Lab) ----
    inline juce::Colour bgTop()          { return lightMode ? juce::Colour(0xFFECEEF2) : juce::Colour(0xFF0C0E13); }
    inline juce::Colour bgBottom()       { return lightMode ? juce::Colour(0xFFDFE3EA) : juce::Colour(0xFF07080B); }
    inline juce::Colour surfacePill()    { return lightMode ? juce::Colour(0xFFF6F7FA) : juce::Colour(0xFF13161F); }
    inline juce::Colour surfaceCard()    { return lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF151923); }
    inline juce::Colour surfaceCardHi()  { return lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF1C2130); }
    inline juce::Colour surfaceInset()   { return lightMode ? juce::Colour(0xFFE5E9F0) : juce::Colour(0xFF0A0C11); }
    inline juce::Colour surfaceHover()   { return lightMode ? juce::Colour(0xFFE9EDF4) : juce::Colour(0xFF202636); }

    inline juce::Colour hairline()       { return lightMode ? juce::Colour(0x1C0F172A) : juce::Colour(0x18FFFFFF); }
    inline juce::Colour hairlineBright() { return lightMode ? juce::Colour(0x300F172A) : juce::Colour(0x2DFFFFFF); }
    inline juce::Colour topSpecular()    { return lightMode ? juce::Colour(0xCCFFFFFF) : juce::Colour(0x20FFFFFF); }

    // Distinctive VOXDNA Accent Palette: Bio-Cyan, Laser Magenta, Molten Amber, Neon Emerald, Signal Orange
    inline juce::Colour auroraTeal()     { return lightMode ? juce::Colour(0xFF0284C7) : juce::Colour(0xFF00E5FF); }
    inline juce::Colour auroraMint()     { return lightMode ? juce::Colour(0xFF059669) : juce::Colour(0xFF10F5A0); }
    inline juce::Colour auroraViolet()   { return lightMode ? juce::Colour(0xFFDB2777) : juce::Colour(0xFFFF3B8D); }
    inline juce::Colour auroraGold()     { return lightMode ? juce::Colour(0xFFD97706) : juce::Colour(0xFFFFB020); }
    inline juce::Colour auroraCoral()    { return lightMode ? juce::Colour(0xFFEA580C) : juce::Colour(0xFFFF6B35); }

    inline juce::Colour textPrimary()    { return lightMode ? juce::Colour(0xFF0F172A) : juce::Colour(0xFFF3F5F8); }
    inline juce::Colour textSecondary()  { return lightMode ? juce::Colour(0xFF334155) : juce::Colour(0xFFC5CCD9); }
    inline juce::Colour textMuted()      { return lightMode ? juce::Colour(0xFF5A6577) : juce::Colour(0xFF8A94A6); }
    inline juce::Colour textDim()        { return lightMode ? juce::Colour(0xFF8A94A6) : juce::Colour(0xFF5C6475); }

    // Crisp minimalist vector audio icons for the 6 hardware encoders
    inline void drawMacroIcon(juce::Graphics& g, int index, juce::Rectangle<float> area, juce::Colour col)
    {
        const float cx = area.getCentreX();
        const float cy = area.getCentreY();
        const float r  = std::min(area.getWidth(), area.getHeight()) * 0.44f;

        g.setColour(col);
        juce::Path p;
        switch (index)
        {
            case 0: // STYLE — crisp DNA diamond prism
                p.startNewSubPath(cx, cy - r);
                p.lineTo(cx + r * 0.72f, cy);
                p.lineTo(cx, cy + r);
                p.lineTo(cx - r * 0.72f, cy);
                p.closeSubPath();
                g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 1.8f, cy - 1.8f, 3.6f, 3.6f);
                break;

            case 1: // INTENSITY — lightning energy bolt
                p.startNewSubPath(cx + r * 0.16f, cy - r * 0.95f);
                p.lineTo(cx - r * 0.52f, cy + r * 0.08f);
                p.lineTo(cx + r * 0.06f, cy + r * 0.08f);
                p.lineTo(cx - r * 0.18f, cy + r * 0.95f);
                p.lineTo(cx + r * 0.54f, cy - r * 0.10f);
                p.lineTo(cx - r * 0.04f, cy - r * 0.10f);
                p.closeSubPath();
                g.strokePath(p, juce::PathStrokeType(1.35f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                break;

            case 2: // AIR — precision high-shelf sparkle wave
                for (int k = -1; k <= 1; ++k)
                {
                    const float y = cy + static_cast<float>(k) * (r * 0.46f);
                    p.startNewSubPath(cx - r * 0.80f, y);
                    p.cubicTo(cx - r * 0.24f, y - r * 0.26f, cx + r * 0.24f, y + r * 0.26f, cx + r * 0.80f, y);
                }
                g.strokePath(p, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;

            case 3: // BODY — low-end sub-resonator bars
                g.fillRoundedRectangle(cx - r * 0.72f, cy - r * 0.15f, r * 0.34f, r * 0.90f, 1.2f);
                g.fillRoundedRectangle(cx - r * 0.17f, cy - r * 0.75f, r * 0.34f, r * 1.50f, 1.2f);
                g.fillRoundedRectangle(cx + r * 0.38f, cy - r * 0.42f, r * 0.34f, r * 1.17f, 1.2f);
                break;

            case 4: // SPACE — 3D spatial chamber rings
                g.drawEllipse(cx - r * 0.88f, cy - r * 0.56f, r * 1.76f, r * 1.12f, 1.3f);
                g.drawEllipse(cx - r * 0.48f, cy - r * 0.86f, r * 0.96f, r * 1.72f, 1.2f);
                g.fillEllipse(cx - 2.0f, cy - 2.0f, 4.0f, 4.0f);
                break;

            case 5: // TUNE — harmonic pitch-lock sine + center lock node
            default:
                p.startNewSubPath(cx - r * 0.92f, cy);
                p.cubicTo(cx - r * 0.46f, cy - r * 0.96f, cx - r * 0.12f, cy - r * 0.96f, cx, cy);
                p.cubicTo(cx + r * 0.12f, cy + r * 0.96f, cx + r * 0.46f, cy + r * 0.96f, cx + r * 0.92f, cy);
                g.strokePath(p, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse(cx - 2.1f, cy - 2.1f, 4.2f, 4.2f);
                break;
        }
    }

    // =========================================================================
    // SIGNATURE VOXDNA VISUAL: Live Animated 3D Vocal DNA Double-Helix Scope
    // (100% original biotech studio aesthetic — reacts to voice level & tune!)
    // =========================================================================
    inline void drawVocalDNAHelix(juce::Graphics& g,
                                  juce::Rectangle<float> area,
                                  float animPhase,
                                  float intensity,
                                  float audioEnergy,
                                  float pitchNorm,
                                  bool active)
    {
        // 1. Recessed precision oscilloscope screen backdrop
        g.setColour(surfaceInset());
        g.fillRoundedRectangle(area, 10.0f);

        // Subtle oscilloscope studio graticule grid
        g.saveState();
        g.reduceClipRegion(area.toNearestInt());

        const auto cyan    = auroraTeal();
        const auto amber   = auroraGold();
        const auto magenta = auroraViolet();
        const float mul    = active ? 1.0f : 0.25f;

        // Ambient internal bioluminescent glow behind helix
        {
            juce::ColourGradient amb(
                cyan.withAlpha((lightMode ? 0.09f : 0.14f + audioEnergy * 0.10f) * mul),
                area.getX() + area.getWidth() * 0.30f, area.getCentreY(),
                juce::Colours::transparentBlack,
                area.getRight(), area.getCentreY(), true);
            amb.addColour(0.55, magenta.withAlpha((lightMode ? 0.05f : 0.09f) * mul));
            g.setGradientFill(amb);
            g.fillRect(area);
        }

        // Fine precision oscilloscope grid (horizontal + vertical ticks)
        g.setColour(hairline().withAlpha(lightMode ? 0.35f : 0.45f));
        const int cols = 10;
        const int rows = 4;
        for (int c = 1; c < cols; ++c)
        {
            const float gx = area.getX() + (area.getWidth() * static_cast<float>(c)) / static_cast<float>(cols);
            g.drawVerticalLine(static_cast<int>(gx), area.getY() + 2.0f, area.getBottom() - 2.0f);
        }
        for (int r = 1; r < rows; ++r)
        {
            const float gy = area.getY() + (area.getHeight() * static_cast<float>(r)) / static_cast<float>(rows);
            g.drawHorizontalLine(static_cast<int>(gy), area.getX() + 2.0f, area.getRight() - 2.0f);
        }

        // Center zero-axis line
        const float midY = area.getCentreY();
        g.setColour(hairlineBright().withAlpha(0.55f));
        g.drawHorizontalLine(static_cast<int>(midY), area.getX() + 6.0f, area.getRight() - 6.0f);

        // 2. 3D Rotating Vocal DNA Double-Helix Strands + Glowing Base-Pair Rungs
        const float padX = 16.0f;
        const float usableW = std::max(40.0f, area.getWidth() - padX * 2.0f);
        const float baseAmp = area.getHeight() * (0.28f + intensity * 0.08f + audioEnergy * 0.14f);
        const float freqCycles = 2.15f;
        const float phaseShift = animPhase * 1.35f;

        // Draw glowing vertical DNA base-pair rungs first (depth-sorted opacity via cos)
        const int numRungs = 24;
        for (int i = 0; i <= numRungs; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(numRungs);
            const float x = area.getX() + padX + u * usableW;
            const float env = std::sin(u * juce::MathConstants<float>::pi); // smooth taper at edges
            const float theta = u * freqCycles * juce::MathConstants<float>::twoPi - phaseShift;

            const float y1 = midY + std::sin(theta) * baseAmp * (0.45f + 0.55f * env);
            const float y2 = midY - std::sin(theta) * baseAmp * (0.45f + 0.55f * env);
            const float depth = 0.5f + 0.5f * std::cos(theta); // 0..1 pseudo-3D z-depth

            // Rung connector line
            const auto rungCol = (i % 3 == 0) ? amber : ((i % 2 == 0) ? cyan : magenta);
            g.setColour(rungCol.withAlpha((0.18f + 0.42f * depth) * mul));
            g.drawLine(x, y1, x, y2, 1.15f + depth * 0.65f);

            // Base-pair glowing nucleotide nodes on both strands
            const float nodeR1 = 2.2f + depth * 2.1f;
            const float nodeR2 = 2.2f + (1.0f - depth) * 2.1f;

            if (!lightMode && active)
            {
                g.setColour(cyan.withAlpha(0.24f * depth));
                g.fillEllipse(x - nodeR1 * 1.9f, y1 - nodeR1 * 1.9f, nodeR1 * 3.8f, nodeR1 * 3.8f);
                g.setColour(amber.withAlpha(0.24f * (1.0f - depth)));
                g.fillEllipse(x - nodeR2 * 1.9f, y2 - nodeR2 * 1.9f, nodeR2 * 3.8f, nodeR2 * 3.8f);
            }

            g.setColour(cyan.withAlpha((0.45f + 0.55f * depth) * mul));
            g.fillEllipse(x - nodeR1, y1 - nodeR1, nodeR1 * 2.0f, nodeR1 * 2.0f);

            g.setColour(amber.withAlpha((0.45f + 0.55f * (1.0f - depth)) * mul));
            g.fillEllipse(x - nodeR2, y2 - nodeR2, nodeR2 * 2.0f, nodeR2 * 2.0f);
        }

        // Draw smooth continuous Strand A (Bio-Cyan) & Strand B (Molten Amber -> Magenta)
        juce::Path strandA, strandB, liveWave;
        const int steps = 96;
        for (int i = 0; i <= steps; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(steps);
            const float x = area.getX() + padX + u * usableW;
            const float env = std::sin(u * juce::MathConstants<float>::pi);
            const float theta = u * freqCycles * juce::MathConstants<float>::twoPi - phaseShift;
            const float amp = baseAmp * (0.45f + 0.55f * env);

            const float y1 = midY + std::sin(theta) * amp;
            const float y2 = midY - std::sin(theta) * amp;
            // Harmonic vocal voiceprint ribbon weaving through the center
            const float yW = midY + std::sin(theta * 2.0f + animPhase * 2.4f + pitchNorm * 2.0f)
                                  * (area.getHeight() * (0.06f + audioEnergy * 0.24f) * env);

            if (i == 0)
            {
                strandA.startNewSubPath(x, y1);
                strandB.startNewSubPath(x, y2);
                liveWave.startNewSubPath(x, yW);
            }
            else
            {
                strandA.lineTo(x, y1);
                strandB.lineTo(x, y2);
                liveWave.lineTo(x, yW);
            }
        }

        // Subtle reactive voiceprint trace through center
        g.setColour(magenta.withAlpha((0.22f + audioEnergy * 0.55f) * mul));
        g.strokePath(liveWave, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Strand B (Amber -> Magenta gradient)
        {
            juce::ColourGradient gradB(amber.withAlpha(0.88f * mul), area.getX(), midY,
                                       magenta.withAlpha(0.88f * mul), area.getRight(), midY, false);
            if (!lightMode)
            {
                g.setColour(amber.withAlpha(0.20f * mul));
                g.strokePath(strandB, juce::PathStrokeType(5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setGradientFill(gradB);
            g.strokePath(strandB, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Strand A (Bio-Cyan -> Emerald gradient)
        {
            juce::ColourGradient gradA(cyan.withAlpha(0.95f * mul), area.getX(), midY,
                                       auroraMint().withAlpha(0.92f * mul), area.getRight(), midY, false);
            if (!lightMode)
            {
                g.setColour(cyan.withAlpha(0.22f * mul));
                g.strokePath(strandA, juce::PathStrokeType(5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setGradientFill(gradA);
            g.strokePath(strandA, juce::PathStrokeType(2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.restoreState();

        // Crisp machined scope bezel frame
        g.setColour(active ? cyan.withAlpha(0.32f) : hairlineBright());
        g.drawRoundedRectangle(area.reduced(0.5f), 10.0f, 1.1f);
    }
} // namespace AlchemyTheme

class AlchemyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AlchemyLookAndFeel() { refreshThemeColours(); }

    void refreshThemeColours()
    {
        setColour(juce::ResizableWindow::backgroundColourId, AlchemyTheme::bgTop());
        setColour(juce::ComboBox::backgroundColourId, AlchemyTheme::surfaceInset());
        setColour(juce::ComboBox::outlineColourId, AlchemyTheme::hairlineBright());
        setColour(juce::ComboBox::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::ComboBox::arrowColourId, AlchemyTheme::auroraTeal());

        setColour(juce::PopupMenu::backgroundColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF12151E));
        setColour(juce::PopupMenu::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::PopupMenu::highlightedBackgroundColourId, AlchemyTheme::auroraTeal().withAlpha(0.20f));
        setColour(juce::PopupMenu::highlightedTextColourId, AlchemyTheme::textPrimary());

        setColour(juce::TextEditor::backgroundColourId, AlchemyTheme::surfaceInset());
        setColour(juce::TextEditor::textColourId, AlchemyTheme::textPrimary());
        setColour(juce::TextEditor::outlineColourId, AlchemyTheme::hairlineBright());
        setColour(juce::TextEditor::focusedOutlineColourId, AlchemyTheme::auroraGold().withAlpha(0.88f));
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

        // Recessed studio fader slot
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x260F172A) : juce::Colours::white.withAlpha(0.11f));
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, right - left, trackH, 2.0f);

        const auto accent = slider.findColour(juce::Slider::trackColourId);
        const float fillW = std::max(0.0f, clampedPos - left);
        if (!AlchemyTheme::lightMode && fillW > 1.0f)
        {
            g.setColour(accent.withAlpha(0.24f));
            g.fillRoundedRectangle(left, cy - trackH * 0.85f, fillW, trackH * 1.7f, 2.5f);
        }
        g.setColour(accent);
        g.fillRoundedRectangle(left, cy - trackH * 0.5f, fillW, trackH, 2.0f);

        // Precision machined rectangular hardware fader cap (distinct from MUZE round dots!)
        auto cap = juce::Rectangle<float>(clampedPos - 5.5f, cy - 7.5f, 11.0f, 15.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colours::white : juce::Colour(0xFF232938));
        g.fillRoundedRectangle(cap, 2.5f);
        g.setColour(accent);
        g.drawRoundedRectangle(cap, 2.5f, 1.3f);
        g.drawVerticalLine(static_cast<int>(clampedPos), cap.getY() + 3.0f, cap.getBottom() - 3.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        const float corner = 6.0f; // Crisp hardware bevels (NOT rounded MUZE pills!)
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, corner);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        const float ax = bounds.getRight() - 11.0f;
        const float ay = bounds.getCentreY() - 1.5f;
        juce::Path arrow;
        arrow.startNewSubPath(ax - 3.0f, ay);
        arrow.lineTo(ax, ay + 3.2f);
        arrow.lineTo(ax + 3.0f, ay);
        g.setColour(AlchemyTheme::auroraGold());
        g.strokePath(arrow, juce::PathStrokeType(1.35f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }

    void fillTextEditorBackground(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.findColour(juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle(b, 7.0f);
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height, juce::TextEditor& te) override
    {
        auto b = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(te.hasKeyboardFocus(true) ? te.findColour(juce::TextEditor::focusedOutlineColourId)
                                              : te.findColour(juce::TextEditor::outlineColourId));
        g.drawRoundedRectangle(b, 7.0f, te.hasKeyboardFocus(true) ? 1.4f : 1.0f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& btn, const juce::Colour& bgCol,
                              bool isHighlighted, bool isDown) override
    {
        if (bgCol.isTransparent() && btn.getButtonText().isEmpty())
            return;

        auto bounds = btn.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 6.5f; // Machined studio hardware button silhouette
        auto col = bgCol;
        if (isDown) col = AlchemyTheme::lightMode ? col.darker(0.08f) : col.brighter(0.14f);
        else if (isHighlighted) col = AlchemyTheme::lightMode ? col.darker(0.04f) : col.brighter(0.08f);

        g.setColour(col);
        g.fillRoundedRectangle(bounds, corner);

        if (!col.isTransparent() && col.getAlpha() > 120)
        {
            g.setColour(AlchemyTheme::topSpecular().withAlpha(0.24f));
            g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        }

        g.setColour(btn.getToggleState() ? AlchemyTheme::auroraTeal().withAlpha(0.70f) : AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(bounds, corner, 1.0f);
    }
};
