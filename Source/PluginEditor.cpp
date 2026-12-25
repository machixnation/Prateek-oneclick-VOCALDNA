#include "PluginEditor.h"
#include <cmath>

namespace
{
// Accent kind indices: 0 = Teal, 1 = Violet, 2 = Gold, 3 = Mint, 4 = Coral, 5 = Primary/Silver
juce::Colour getAccentColour(int accentKind)
{
    switch (accentKind)
    {
        case 0: return AlchemyTheme::auroraTeal();
        case 1: return AlchemyTheme::auroraViolet();
        case 2: return AlchemyTheme::auroraGold();
        case 3: return AlchemyTheme::auroraMint();
        case 4: return AlchemyTheme::auroraCoral();
        case 5:
        default: return AlchemyTheme::lightMode ? juce::Colour(0xFF475569) : juce::Colour(0xFFE2E8F0);
    }
}

struct ChamberSpec
{
    const char* name;
    const char* enableId;
    const char* primaryId;
    int accentKind;
    struct ParamSpec { const char* id; const char* label; };
    std::vector<ParamSpec> sliders;
    const char* choiceId = nullptr;
    const char* choiceLabel = nullptr;
    const char* toggleId = nullptr;
    const char* toggleLabel = nullptr;
};

const std::array<ChamberSpec, 12>& getChamberSpecs()
{
    static const std::array<ChamberSpec, 12> kSpecs {{
        { "AUTO-TUNE",     "tune_on",   "tune_speed",  1,
          { { "tune_speed", "Retune Speed" }, { "tune_humanize", "Humanize" }, { "tune_formant", "Formant Tilt" } } },
        { "FOUNDATION",    "found_on",  "found_hpf",   0,
          { { "found_hpf", "Low Cut (Hz)" }, { "found_gate", "Noise Gate (dB)" }, { "found_clean", "Mud Clean" } } },
        { "VOCAL EQ",      "eq_on",     "eq_air",      0,
          { { "eq_body", "Body 210Hz (dB)" }, { "eq_mud", "Mud 370Hz (dB)" }, { "eq_presence", "Presence 3.3k (dB)" }, { "eq_air", "Celestial Air (dB)" } } },
        { "COMPRESSOR",    "comp_on",   "comp_amount", 2,
          { { "comp_amount", "Glue Amount" }, { "comp_ratio", "Ratio" }, { "comp_release", "Release (ms)" }, { "comp_mix", "Parallel Mix" } } },
        { "DE-ESSER",      "deess_on",  "deess_amount",5,
          { { "deess_amount", "Sibilance Cut" }, { "deess_freq", "Focus Band (Hz)" } } },
        { "TEXTURE / SAT", "sat_on",    "sat_drive",   4,
          { { "sat_drive", "Texture Drive" }, { "sat_warmth", "Warmth / Tone" } },
          "sat_mode", "Texture" },
        { "DOUBLER",       "dbl_on",    "dbl_mix",     3,
          { { "dbl_mix", "Double Mix" }, { "dbl_detune", "Detune Cents" }, { "dbl_width", "Stereo Spread" } } },
        { "HARMONY",       "harm_on",   "harm_mix",    1,
          { { "harm_mix", "Harmony Mix" } },
          "harm_mode", "Interval" },
        { "AD-LIB FX",     "adlib_on",  "adlib_radio", 2,
          { { "adlib_radio", "Radio / Phone" }, { "adlib_pan_depth", "Auto-Pan Depth" }, { "adlib_pan_rate", "Orbit Rate (Hz)" } } },
        { "CHORUS",        "chorus_on", "chorus_mix",  0,
          { { "chorus_mix", "Dimension Mix" }, { "chorus_depth", "Mod Depth" } } },
        { "THROW DELAY",   "delay_on",  "delay_mix",   1,
          { { "delay_mix", "Delay Mix" }, { "delay_fb", "Feedback" }, { "delay_duck", "Vocal Ducking" } },
          "delay_div", "Sync", "delay_pingpong", "Ping-Pong" },
        { "ASTRAL REVERB", "rev_on",    "rev_mix",     3,
          { { "rev_mix", "Reverb Mix" }, { "rev_decay", "Decay Tail" }, { "rev_predelay", "Pre-Delay (ms)" }, { "rev_shimmer", "Celestial Shimmer" } } }
    }};
    return kSpecs;
}
} // namespace

// =============================================================================
// MacroColumn — Sculpted Luminous Rotary Arc Macro Knob
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::MacroColumn(
    int iconIdx, const juce::String& title, const juce::String& paramId,
    int accentKind, juce::AudioProcessorValueTreeState& state)
    : iconIndex(iconIdx), labelText(title), paramID(paramId), accentType(accentKind), apvts(state)
{
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

juce::Colour PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::resolveAccent() const
{
    return getAccentColour(accentType);
}

float PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::getValue() const
{
    if (auto* p = apvts.getRawParameterValue(paramID))
        return p->load();
    return 50.0f;
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::setValue(float newVal)
{
    if (auto* p = apvts.getParameter(paramID))
    {
        const float clamped = juce::jlimit(0.0f, 100.0f, newVal);
        p->setValueNotifyingHost(p->convertTo0to1(clamped));

        // If user turns up TUNE macro while tune_on is bypassed, automatically engage Auto-Tune
        if (paramID == "macro_tune" && clamped > 2.0f)
        {
            if (auto* tuneOn = apvts.getParameter("tune_on"))
                if (tuneOn->getValue() < 0.5f)
                    tuneOn->setValueNotifyingHost(1.0f);
        }
        repaint();
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(4.0f, 2.0f);
    const bool hovered = isMouseOver();
    const auto col = powerOn ? resolveAccent() : AlchemyTheme::textDim();
    const float val = getValue();
    const float norm = juce::jlimit(0.0f, 1.0f, val * 0.01f);

    // Subtle elevated glass tile on hover
    if (hovered)
    {
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0xAAFFFFFF) : juce::Colours::white.withAlpha(0.045f));
        g.fillRoundedRectangle(b, 14.0f);
        g.setColour(col.withAlpha(0.24f));
        g.drawRoundedRectangle(b, 14.0f, 1.0f);
    }

    // Sculpted 66px rotary arc dial centered in upper 74px
    const float dialSize = std::min(64.0f, std::min(b.getWidth() - 18.0f, b.getHeight() - 48.0f));
    const float cx = b.getCentreX();
    const float cy = b.getY() + dialSize * 0.5f + 7.0f;
    const float arcR = dialSize * 0.48f;
    const float capR = dialSize * 0.35f;

    // 270-degree sweep: starts at bottom-left (225 deg = 5pi/4) clockwise to bottom-right (495 deg)
    // In JUCE addCentredArc: 0 rad is 12 o'clock, increasing clockwise!
    const float startAngle = -2.3561945f; // -135 deg (7:30 o'clock)
    const float endAngle   =  2.3561945f; // +135 deg (4:30 o'clock)
    const float valAngle   = startAngle + norm * (endAngle - startAngle);

    // Outer ambient glow behind active arc
    if (powerOn && norm > 0.02f && !AlchemyTheme::lightMode)
    {
        juce::ColourGradient glow(col.withAlpha(0.14f + norm * 0.10f), cx, cy,
                                  juce::Colours::transparentBlack, cx + arcR * 1.45f, cy, true);
        g.setGradientFill(glow);
        g.fillEllipse(cx - arcR * 1.45f, cy - arcR * 1.45f, arcR * 2.9f, arcR * 2.9f);
    }

    // Background 270-deg track groove
    {
        juce::Path track;
        track.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x1E0F172A) : juce::Colours::white.withAlpha(0.11f));
        g.strokePath(track, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Luminous active value arc (2-pass outer bloom + sharp core stroke)
    if (norm > 0.005f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle, valAngle, true);

        if (!AlchemyTheme::lightMode)
        {
            g.setColour(col.withAlpha(0.28f));
            g.strokePath(valArc, juce::PathStrokeType(7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour(col);
        g.strokePath(valArc, juce::PathStrokeType(3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Glowing indicator tip dot at arc end
        const float tipX = cx + std::sin(valAngle) * arcR;
        const float tipY = cy - std::cos(valAngle) * arcR;
        g.setColour(AlchemyTheme::lightMode ? col : juce::Colours::white);
        g.fillEllipse(tipX - 2.6f, tipY - 2.6f, 5.2f, 5.2f);
    }

    // Inner machined glass dial cap with top-to-bottom sheen
    {
        const juce::Colour capTop = AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF1F273B);
        const juce::Colour capBot = AlchemyTheme::lightMode ? juce::Colour(0xFFE8ECF4) : juce::Colour(0xFF0E131F);
        juce::ColourGradient capGrad(capTop, cx, cy - capR, capBot, cx, cy + capR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(hovered ? col.withAlpha(0.55f) : AlchemyTheme::hairlineBright());
        g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.0f);
    }

    // Centered crisp rune icon inside the dial cap
    AlchemyTheme::drawMacroIcon(g, iconIndex, juce::Rectangle<float>(cx - 11.0f, cy - 11.0f, 22.0f, 22.0f), col);

    // Bold tabular percentage readout directly under dial
    const float textTop = cy + arcR + 4.0f;
    g.setColour(powerOn ? AlchemyTheme::textPrimary() : AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(15.5f, juce::Font::bold)));
    g.drawText(juce::String(static_cast<int>(std::round(val))) + "%",
               juce::Rectangle<float>(b.getX(), textTop, b.getWidth(), 19.0f),
               juce::Justification::centred);

    // Tracked uppercase label at bottom
    g.setColour(hovered ? col : AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(labelText,
               juce::Rectangle<float>(b.getX(), textTop + 18.0f, b.getWidth(), 15.0f),
               juce::Justification::centred);
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::mouseDown(const juce::MouseEvent& e)
{
    dragStartValue = getValue();
    dragStartY = e.y;
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::mouseDrag(const juce::MouseEvent& e)
{
    const float delta = static_cast<float>(dragStartY - e.y) * 0.65f;
    setValue(dragStartValue + delta);
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    setValue(getValue() + wheel.deltaY * 14.0f);
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::mouseDoubleClick(const juce::MouseEvent&)
{
    setValue(50.0f);
}

// =============================================================================
// ChamberNodeCard — Hardware-Inspired Glass Rack Module (Advanced Mode)
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::ChamberNodeCard(
    int index, const juce::String& name, const juce::String& enableParamId,
    const juce::String& primaryParamId, int accentKind,
    juce::AudioProcessorValueTreeState& state, std::function<void(int)> onSelect)
    : idx(index), title(name), enableID(enableParamId), primaryID(primaryParamId),
      accentType(accentKind), apvts(state), selectCallback(std::move(onSelect))
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

juce::Colour PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::resolveAccent() const
{
    return getAccentColour(accentType);
}

void PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    const bool enabled = (apvts.getRawParameterValue(enableID) && apvts.getRawParameterValue(enableID)->load() > 0.5f);
    const bool hovered = isMouseOver();
    const auto accentCol = resolveAccent();

    // Subtle elevated vertical glass gradient
    {
        const auto topCol = enabled
            ? (selected ? AlchemyTheme::surfaceCardHi() : AlchemyTheme::surfaceCard().brighter(hovered ? 0.06f : 0.02f))
            : AlchemyTheme::surfaceCard().withAlpha(AlchemyTheme::lightMode ? 0.58f : 0.42f);
        const auto botCol = enabled
            ? AlchemyTheme::surfaceCard().darker(AlchemyTheme::lightMode ? 0.02f : 0.14f)
            : AlchemyTheme::surfaceInset().withAlpha(0.55f);

        juce::ColourGradient grad(topCol, b.getX(), b.getY(), botCol, b.getX(), b.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(b, 13.0f);
    }

    // Subtle colored ambient sheen along top edge when active or selected
    if (enabled || selected)
    {
        juce::ColourGradient sheen(accentCol.withAlpha(selected ? 0.14f : 0.07f), b.getCentreX(), b.getY(),
                                   juce::Colours::transparentBlack, b.getCentreX(), b.getY() + b.getHeight() * 0.55f, false);
        g.setGradientFill(sheen);
        g.fillRoundedRectangle(b, 13.0f);
    }

    // Crisp specular top highlight + border
    if (selected)
        g.setColour(accentCol.withAlpha(0.90f));
    else if (enabled)
        g.setColour(accentCol.withAlpha(hovered ? 0.55f : 0.30f));
    else
        g.setColour(AlchemyTheme::hairline());
    g.drawRoundedRectangle(b, 13.0f, selected ? 1.6f : 1.0f);

    // Top row: module number pill + clickable power LED pill
    auto topBar = b.reduced(10.0f, 8.0f).removeFromTop(18.0f);
    g.setColour(AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(juce::String(idx + 1).paddedLeft('0', 2), topBar, juce::Justification::centredLeft);

    auto ledPill = topBar.removeFromRight(36.0f);
    g.setColour(enabled ? accentCol.withAlpha(0.18f) : AlchemyTheme::hairline());
    g.fillRoundedRectangle(ledPill, 9.0f);
    const float dotX = ledPill.getX() + 7.5f;
    const float dotY = ledPill.getCentreY();
    if (enabled)
    {
        g.setColour(accentCol.withAlpha(0.32f));
        g.fillEllipse(dotX - 5.0f, dotY - 5.0f, 10.0f, 10.0f);
        g.setColour(accentCol);
    }
    else
    {
        g.setColour(AlchemyTheme::textDim().withAlpha(0.55f));
    }
    g.fillEllipse(dotX - 2.8f, dotY - 2.8f, 5.6f, 5.6f);
    g.setColour(enabled ? accentCol : AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText(enabled ? "ON" : "OFF", ledPill.withTrimmedLeft(10.0f), juce::Justification::centred);

    // Module Title
    g.setColour(enabled ? AlchemyTheme::textPrimary() : AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText(title, b.reduced(8.0f, 0.0f).withY(b.getY() + 33.0f).withHeight(18.0f), juce::Justification::centred);

    // Primary parameter readout + sleek glowing progress bar
    float norm = 0.0f;
    juce::String readout = "BYPASSED";
    if (enabled)
    {
        if (auto* param = apvts.getParameter(primaryID))
        {
            norm = juce::jlimit(0.0f, 1.0f, param->getValue());
            readout = juce::String(static_cast<int>(std::round(norm * 100.0f))) + "%";
        }
        else
        {
            norm = 0.5f;
            readout = "ACTIVE";
        }
    }

    g.setColour(enabled ? accentCol : AlchemyTheme::textDim().withAlpha(0.55f));
    g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
    g.drawText(readout, b.withY(b.getY() + 54.0f).withHeight(20.0f), juce::Justification::centred);

    // Mini glowing meter bar near bottom of card
    auto barArea = b.reduced(16.0f, 0.0f).withY(b.getBottom() - 20.0f).withHeight(4.5f);
    g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x160F172A) : juce::Colours::white.withAlpha(0.08f));
    g.fillRoundedRectangle(barArea, 2.25f);
    if (enabled && norm > 0.01f)
    {
        g.setColour(accentCol.withAlpha(0.85f));
        g.fillRoundedRectangle(barArea.withWidth(barArea.getWidth() * norm), 2.25f);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::mouseDown(const juce::MouseEvent& e)
{
    // Click on top-right ON/OFF pill toggles bypass
    if (e.x >= getWidth() - 50 && e.y <= 30)
    {
        if (auto* p = apvts.getParameter(enableID))
        {
            const bool cur = p->getValue() > 0.5f;
            p->setValueNotifyingHost(cur ? 0.0f : 1.0f);
            repaint();
        }
        return;
    }

    if (selectCallback)
        selectCallback(idx);
}

// =============================================================================
// ArtistSuggestPopup — Floating Autocomplete + Conjure Custom Artist Row
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::ArtistSuggestPopup::ArtistSuggestPopup(
    PrateekVocalAlchemyAudioProcessor& proc,
    std::function<void(int)> onPickPreset,
    std::function<void(const juce::String&)> onConjure)
    : processor(proc), pickCallback(std::move(onPickPreset)), conjureCallback(std::move(onConjure))
{
    setAlwaysOnTop(true);
}

void PrateekVocalAlchemyAudioProcessorEditor::ArtistSuggestPopup::updateQuery(const juce::String& q)
{
    currentQuery = q.trim();
    matches = processor.presetManager.searchPresets(currentQuery, VocalCategory::All);
    if (matches.size() > 5)
        matches.resize(5);

    bool exactExists = false;
    for (int idx : matches)
        if (processor.presetManager.getPreset(idx).artist.equalsIgnoreCase(currentQuery))
            exactExists = true;

    showConjureRow = currentQuery.isNotEmpty() && !exactExists;
    const int totalRows = static_cast<int>(matches.size()) + (showConjureRow ? 1 : 0);
    setSize(getWidth(), std::max(34, totalRows * 34 + 8));
    hoveredRow = -1;
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::ArtistSuggestPopup::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(AlchemyTheme::lightMode ? juce::Colour(0xFAFFFFFF) : juce::Colour(0xF60F1524));
    g.fillRoundedRectangle(b, 14.0f);
    g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.55f));
    g.drawRoundedRectangle(b.reduced(0.5f), 14.0f, 1.1f);

    int y = 4;
    const int rowH = 34;

    for (size_t i = 0; i < matches.size(); ++i)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        if (hoveredRow == static_cast<int>(i))
        {
            g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.14f));
            g.fillRoundedRectangle(rowRect.toFloat(), 8.0f);
        }

        const auto& p = processor.presetManager.getPreset(matches[i]);
        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(p.artist + "   |   " + p.scrollName, rowRect.reduced(10, 0).withTrimmedRight(76), juce::Justification::centredLeft, true);

        g.setColour(AlchemyTheme::auroraViolet());
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText(p.genre, rowRect.reduced(10, 0), juce::Justification::centredRight);

        y += rowH;
    }

    if (showConjureRow)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        g.setColour(AlchemyTheme::auroraGold().withAlpha(hoveredRow == static_cast<int>(matches.size()) ? 0.24f : 0.14f));
        g.fillRoundedRectangle(rowRect.toFloat(), 8.0f);
        g.setColour(AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText("*  Conjure custom vocal chain for \"" + currentQuery + "\"", rowRect.reduced(10, 0), juce::Justification::centredLeft, true);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::ArtistSuggestPopup::mouseMove(const juce::MouseEvent& e)
{
    const int r = (e.y - 4) / 34;
    if (r != hoveredRow)
    {
        hoveredRow = r;
        repaint();
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::ArtistSuggestPopup::mouseDown(const juce::MouseEvent& e)
{
    const int r = (e.y - 4) / 34;
    if (r >= 0 && r < static_cast<int>(matches.size()))
    {
        if (pickCallback) pickCallback(matches[static_cast<size_t>(r)]);
    }
    else if (showConjureRow && r == static_cast<int>(matches.size()))
    {
        if (conjureCallback) conjureCallback(currentQuery);
    }
}

// =============================================================================
// PresetBrowserModal — Clean MUZE-style Centered Floating Preset Grimoire
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::PresetBrowserModal(
    PrateekVocalAlchemyAudioProcessor& proc,
    std::function<void()> onPresetPicked,
    std::function<void()> onClose)
    : processor(proc), onPicked(std::move(onPresetPicked)), onDismiss(std::move(onClose))
{
    setAlwaysOnTop(true);

    auto setupTab = [&](juce::TextButton& b, VocalCategory cat)
    {
        addAndMakeVisible(b);
        b.setClickingTogglesState(false);
        b.onClick = [this, cat]()
        {
            activeCat = cat;
            refreshList();
        };
    };
    setupTab(tabAll, VocalCategory::All);
    setupTab(tabMain, VocalCategory::Main);
    setupTab(tabAdlib, VocalCategory::Adlib);
    setupTab(tabDouble, VocalCategory::Double);
    setupTab(tabUser, VocalCategory::User);

    addAndMakeVisible(searchBox);
    searchBox.setTextToShowWhenEmpty("Search 225+ artists, textures, ad-libs, doubles...", AlchemyTheme::textDim());
    searchBox.setFont(juce::Font(juce::FontOptions(13.0f)));
    searchBox.onTextChange = [this]() { refreshList(); };

    addAndMakeVisible(closeBtn);
    closeBtn.onClick = [this]() { if (onDismiss) onDismiss(); };

    addAndMakeVisible(saveNewBtn);
    saveNewBtn.onClick = [this]()
    {
        const auto cur = processor.presetManager.getCurrentPreset();
        const auto customName = searchBox.getText().trim().isNotEmpty()
            ? searchBox.getText().trim()
            : (cur.artist + " Custom");
        processor.presetManager.saveUserPreset(customName, "Saved Alchemy", cur.category, processor.apvts);
        refreshList();
        if (onPicked) onPicked();
    };

    addAndMakeVisible(listBox);
    listBox.setModel(this);
    listBox.setRowHeight(42);
    listBox.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);

    refreshList();
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::refreshList()
{
    filteredIndices = processor.presetManager.searchPresets(searchBox.getText(), activeCat);

    auto styleTab = [&](juce::TextButton& b, VocalCategory cat)
    {
        const bool on = (activeCat == cat);
        b.setToggleState(on, juce::dontSendNotification);
        b.setColour(juce::TextButton::buttonColourId, on ? AlchemyTheme::auroraTeal().withAlpha(0.22f) : AlchemyTheme::surfaceCard());
        b.setColour(juce::TextButton::textColourOffId, on ? AlchemyTheme::auroraTeal() : AlchemyTheme::textMuted());
    };
    styleTab(tabAll, VocalCategory::All);
    styleTab(tabMain, VocalCategory::Main);
    styleTab(tabAdlib, VocalCategory::Adlib);
    styleTab(tabDouble, VocalCategory::Double);
    styleTab(tabUser, VocalCategory::User);

    closeBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceCard());
    closeBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());
    saveNewBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::auroraTeal().withAlpha(0.18f));
    saveNewBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal());
    searchBox.setTextToShowWhenEmpty("Search 225+ artists, textures, ad-libs, doubles...", AlchemyTheme::textDim());

    listBox.updateContent();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::paint(juce::Graphics& g)
{
    g.setColour(juce::Colours::black.withAlpha(AlchemyTheme::lightMode ? 0.36f : 0.68f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(520, 510).toFloat();
    g.setColour(AlchemyTheme::lightMode ? juce::Colour(0xFFFDFEFF) : juce::Colour(0xFF101524));
    g.fillRoundedRectangle(card, 20.0f);
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(card, 20.0f, 1.2f);

    g.setColour(AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("Prateek oneclick VOXDNA  |  PRESETS (" + juce::String(static_cast<int>(filteredIndices.size())) + ")",
               card.reduced(22.0f, 16.0f).removeFromTop(20.0f), juce::Justification::centredLeft);
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre(520, 510).reduced(20);
    auto topRow = card.removeFromTop(28);
    closeBtn.setBounds(topRow.removeFromRight(28));

    card.removeFromTop(8);
    auto tabRow = card.removeFromTop(28);
    const int tw = tabRow.getWidth() / 5;
    tabAll.setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    tabMain.setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    tabAdlib.setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    tabDouble.setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    tabUser.setBounds(tabRow.reduced(2, 0));

    card.removeFromTop(10);
    searchBox.setBounds(card.removeFromTop(32));

    card.removeFromTop(10);
    auto bottomCta = card.removeFromBottom(36);
    saveNewBtn.setBounds(bottomCta);

    card.removeFromBottom(8);
    listBox.setBounds(card);
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::paintListBoxItem(
    int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= static_cast<int>(filteredIndices.size())) return;
    const int pIdx = filteredIndices[static_cast<size_t>(row)];
    const auto& p = processor.presetManager.getPreset(pIdx);
    const bool isCurrent = (pIdx == processor.presetManager.getCurrentPresetIndex());

    auto r = juce::Rectangle<float>(2.0f, 2.0f, static_cast<float>(w) - 4.0f, static_cast<float>(h) - 4.0f);
    if (isCurrent || selected)
    {
        g.setColour(isCurrent ? AlchemyTheme::auroraTeal().withAlpha(0.16f) : AlchemyTheme::hairline());
        g.fillRoundedRectangle(r, 10.0f);
    }

    g.setColour(isCurrent ? AlchemyTheme::auroraTeal() : AlchemyTheme::textPrimary());
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(p.artist + "   |   " + p.scrollName, r.reduced(12.0f, 3.0f).removeFromTop(18.0f).withTrimmedRight(110.0f), juce::Justification::centredLeft, true);

    g.setColour(AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(p.tagline, r.reduced(12.0f, 3.0f).withTrimmedTop(18.0f).withTrimmedRight(110.0f), juce::Justification::centredLeft, true);

    const juce::String badge = (p.category == VocalCategory::Adlib ? "AD-LIB"
                             : (p.category == VocalCategory::Double ? "DOUBLE" : p.genre));
    const auto badgeCol = (p.category == VocalCategory::Adlib) ? AlchemyTheme::auroraGold()
                        : (p.category == VocalCategory::Double ? AlchemyTheme::auroraMint() : AlchemyTheme::auroraViolet());
    g.setColour(badgeCol.withAlpha(0.16f));
    auto pill = r.removeFromRight(92.0f).withSizeKeepingCentre(84.0f, 21.0f);
    g.fillRoundedRectangle(pill, 10.5f);
    g.setColour(badgeCol);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(badge, pill, juce::Justification::centred);
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::listBoxItemClicked(int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= static_cast<int>(filteredIndices.size())) return;
    processor.presetManager.applyPreset(filteredIndices[static_cast<size_t>(row)], processor.apvts);
    if (onPicked) onPicked();
    if (onDismiss) onDismiss();
}

// =============================================================================
// Main Plugin Editor
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::PrateekVocalAlchemyAudioProcessorEditor(PrateekVocalAlchemyAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lookAndFeel);
    setResizable(true, true);
    setResizeLimits(920, 580, 1500, 920);

    // Seed ambient stardust specks
    juce::Random rng(42);
    for (auto& s : stars)
    {
        s.x = rng.nextFloat();
        s.y = rng.nextFloat();
        s.speed = 0.0004f + rng.nextFloat() * 0.0009f;
        s.radius = 0.65f + rng.nextFloat() * 1.15f;
        s.colIdx = rng.nextInt(3);
    }

    // ---- Top Pill Bar Controls ----
    addAndMakeVisible(keyRootBox);
    keyRootBox.addItemList({ "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 1);
    keyRootAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "key_root", keyRootBox);

    addAndMakeVisible(keyScaleBox);
    keyScaleBox.addItemList({ "min", "maj", "dor", "phr", "chr" }, 1);
    keyScaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "key_scale", keyScaleBox);

    addAndMakeVisible(vocalModeBox);
    vocalModeBox.addItemList({ "MAIN", "AD-LIB", "DOUBLE" }, 1);
    vocalModeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(audioProcessor.apvts, "vocal_mode", vocalModeBox);

    addAndMakeVisible(analyzeBtn);
    analyzeBtn.onClick = [this]()
    {
        audioProcessor.startVoiceAnalysis();
        cancelAnalyzeBtn.setVisible(true);
        repaint();
    };

    addAndMakeVisible(simpleModeBtn);
    simpleModeBtn.onClick = [this]() { setAdvancedMode(false); };

    addAndMakeVisible(advModeBtn);
    advModeBtn.onClick = [this]() { setAdvancedMode(true); };

    addAndMakeVisible(themeToggleBtn);
    themeToggleBtn.setTooltip("Switch between Obsidian Dark and MUZE Light theme");
    themeToggleBtn.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    themeToggleBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    themeToggleBtn.onClick = [this]()
    {
        AlchemyTheme::lightMode = !AlchemyTheme::lightMode;
        applyThemeColours();
    };

    addAndMakeVisible(powerToggleBtn);
    powerToggleBtn.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    powerToggleBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
    powerToggleBtn.onClick = [this]()
    {
        if (auto* bp = audioProcessor.apvts.getParameter("bypass"))
        {
            const bool currentlyBypassed = bp->getValue() > 0.5f;
            bp->setValueNotifyingHost(currentlyBypassed ? 0.0f : 1.0f);
            syncBypassButtons();
        }
    };

    // ---- Simple Mode Centerpiece Controls ----
    addAndMakeVisible(prevPresetBtn);
    prevPresetBtn.onClick = [this]() { stepPreset(-1); };

    addAndMakeVisible(nextPresetBtn);
    nextPresetBtn.onClick = [this]() { stepPreset(1); };

    addAndMakeVisible(artistInput);
    artistInput.setIndents(14, 0);
    artistInput.setFont(juce::Font(juce::FontOptions(13.0f)));
    artistInput.setJustification(juce::Justification::centredLeft);
    artistInput.onTextChange = [this]()
    {
        if (artistSuggestPopup)
        {
            const bool hasText = artistInput.getText().trim().isNotEmpty();
            artistSuggestPopup->setVisible(hasText);
            if (hasText)
                artistSuggestPopup->updateQuery(artistInput.getText());
        }
    };
    artistInput.onReturnKey = [this]() { triggerArtistConjure(); };
    artistInput.onEscapeKey = [this]()
    {
        if (artistSuggestPopup) artistSuggestPopup->setVisible(false);
    };

    addAndMakeVisible(conjureBtn);
    conjureBtn.onClick = [this]() { triggerArtistConjure(); };

    addAndMakeVisible(openPresetsBtn);
    openPresetsBtn.onClick = [this]()
    {
        if (artistSuggestPopup) artistSuggestPopup->setVisible(false);
        if (presetBrowserModal)
        {
            presetBrowserModal->refreshList();
            presetBrowserModal->setVisible(true);
            presetBrowserModal->toFront(true);
        }
    };

    addAndMakeVisible(textureCycleBtn);
    textureCycleBtn.setTooltip("Click to cycle unique vocal texture (Tube, Tape, Arcane, Velvet Silk, Chrome Fuzz, Psych Grain)");
    textureCycleBtn.onClick = [this]()
    {
        if (auto* satOn = audioProcessor.apvts.getParameter("sat_on"))
            if (satOn->getValue() < 0.5f)
                satOn->setValueNotifyingHost(1.0f);
        if (auto* satModeParam = audioProcessor.apvts.getParameter("sat_mode"))
        {
            const int cur = static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("sat_mode")->load()));
            const int next = (cur + 1) % 6;
            satModeParam->setValueNotifyingHost(satModeParam->convertTo0to1(static_cast<float>(next)));
        }
        sigilPulse = 0.7f;
        updatePresetDisplay();
    };

    // 6 Sculpted Rotary Glass Arc Macro Controls (TUNE first, followed by vocal FX macros)
    struct MacroInfo { int iconIdx; const char* title; const char* id; int accentKind; };
    const std::array<MacroInfo, 6> mDefs {{
        { 5, "TUNE",      "macro_tune",      1 },
        { 0, "STYLE",     "macro_style",     1 },
        { 1, "INTENSITY", "macro_intensity", 2 },
        { 2, "AIR",       "macro_air",       0 },
        { 3, "BODY",      "macro_body",      5 },
        { 4, "SPACE",     "macro_space",     3 }
    }};
    for (int i = 0; i < 6; ++i)
    {
        macroColumns[static_cast<size_t>(i)] = std::make_unique<MacroColumn>(
            mDefs[static_cast<size_t>(i)].iconIdx, mDefs[static_cast<size_t>(i)].title,
            mDefs[static_cast<size_t>(i)].id, mDefs[static_cast<size_t>(i)].accentKind, audioProcessor.apvts);
        addAndMakeVisible(*macroColumns[static_cast<size_t>(i)]);
    }

    // ---- Advanced Mode 12-Chamber Matrix & Inspector ----
    const auto& specs = getChamberSpecs();
    for (int i = 0; i < 12; ++i)
    {
        chamberCards[static_cast<size_t>(i)] = std::make_unique<ChamberNodeCard>(
            i, specs[static_cast<size_t>(i)].name, specs[static_cast<size_t>(i)].enableId,
            specs[static_cast<size_t>(i)].primaryId, specs[static_cast<size_t>(i)].accentKind,
            audioProcessor.apvts, [this](int idx) { selectChamber(idx); });
        addChildComponent(*chamberCards[static_cast<size_t>(i)]);
    }

    for (int i = 0; i < 4; ++i)
    {
        auto& sl = inspSliders[static_cast<size_t>(i)];
        sl.setSliderStyle(juce::Slider::LinearHorizontal);
        sl.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
        addChildComponent(sl);

        auto& lb = inspLabels[static_cast<size_t>(i)];
        lb.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        addChildComponent(lb);
    }

    addChildComponent(inspChoiceBox);
    addChildComponent(inspChoiceLabel);
    inspChoiceLabel.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    addChildComponent(inspToggleBtn);

    // Global Output / Stereo Width in Advanced Mode
    outGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    outGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    outGainLabel.setText("OUTPUT dB", juce::dontSendNotification);
    outGainLabel.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    addChildComponent(outGainSlider);
    addChildComponent(outGainLabel);
    outGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "output_gain", outGainSlider);

    widthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    widthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    widthLabel.setText("WIDTH", juce::dontSendNotification);
    widthLabel.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    addChildComponent(widthSlider);
    addChildComponent(widthLabel);
    widthAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "stereo_width", widthSlider);

    // ---- Bottom A/B Comparison Strip ----
    addAndMakeVisible(dryVocalBtn);
    dryVocalBtn.onClick = [this]()
    {
        if (auto* bp = audioProcessor.apvts.getParameter("bypass"))
            bp->setValueNotifyingHost(1.0f);
        syncBypassButtons();
    };

    addAndMakeVisible(wetAlchemyBtn);
    wetAlchemyBtn.onClick = [this]()
    {
        if (auto* bp = audioProcessor.apvts.getParameter("bypass"))
            bp->setValueNotifyingHost(0.0f);
        syncBypassButtons();
    };

    // Analyze Modal Cancel
    addChildComponent(cancelAnalyzeBtn);
    cancelAnalyzeBtn.setAlwaysOnTop(true);
    cancelAnalyzeBtn.onClick = [this]()
    {
        audioProcessor.cancelVoiceAnalysis();
        cancelAnalyzeBtn.setVisible(false);
        repaint();
    };

    // Floating Autocomplete Popup & Preset Modal
    artistSuggestPopup = std::make_unique<ArtistSuggestPopup>(
        audioProcessor,
        [this](int idx)
        {
            audioProcessor.presetManager.applyPreset(idx, audioProcessor.apvts);
            artistInput.clear();
            artistSuggestPopup->setVisible(false);
            sigilPulse = 1.0f;
            updatePresetDisplay();
        },
        [this](const juce::String& q)
        {
            artistInput.setText(q, false);
            triggerArtistConjure();
        });
    addChildComponent(*artistSuggestPopup);

    presetBrowserModal = std::make_unique<PresetBrowserModal>(
        audioProcessor,
        [this]() { sigilPulse = 1.0f; updatePresetDisplay(); },
        [this]() { presetBrowserModal->setVisible(false); });
    addChildComponent(*presetBrowserModal);

    setSize(1060, 640);
    applyThemeColours();
    setAdvancedMode(false);
    selectChamber(0);
    updatePresetDisplay();
    syncBypassButtons();
    startTimerHz(30);
}

PrateekVocalAlchemyAudioProcessorEditor::~PrateekVocalAlchemyAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void PrateekVocalAlchemyAudioProcessorEditor::applyThemeColours()
{
    lookAndFeel.refreshThemeColours();

    analyzeBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFE6F6F4) : juce::Colour(0xFF13242C));
    analyzeBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal());

    prevPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceCard());
    prevPresetBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());
    nextPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceCard());
    nextPresetBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());

    artistInput.setColour(juce::TextEditor::backgroundColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF131928));
    artistInput.setColour(juce::TextEditor::textColourId, AlchemyTheme::textPrimary());
    artistInput.setColour(juce::TextEditor::outlineColourId, AlchemyTheme::hairlineBright());
    artistInput.setColour(juce::TextEditor::focusedOutlineColourId, AlchemyTheme::auroraTeal().withAlpha(0.85f));
    artistInput.setTextToShowWhenEmpty("Type artist (Future, Yaddi, Yeat, Weeknd...)", AlchemyTheme::textDim());

    conjureBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::auroraTeal());
    conjureBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::lightMode ? juce::Colours::white : juce::Colour(0xFF071018));

    openPresetsBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceCard());
    openPresetsBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());

    textureCycleBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFF4E6) : juce::Colour(0xFF231A2C));
    textureCycleBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraGold());

    for (auto& sl : inspSliders)
    {
        sl.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        sl.setColour(juce::Slider::textBoxTextColourId, AlchemyTheme::textPrimary());
    }
    for (auto& lb : inspLabels)
        lb.setColour(juce::Label::textColourId, AlchemyTheme::textMuted());

    inspChoiceLabel.setColour(juce::Label::textColourId, AlchemyTheme::textMuted());
    inspToggleBtn.setColour(juce::ToggleButton::textColourId, AlchemyTheme::textPrimary());
    outGainLabel.setColour(juce::Label::textColourId, AlchemyTheme::textMuted());
    outGainSlider.setColour(juce::Slider::textBoxTextColourId, AlchemyTheme::textPrimary());
    widthLabel.setColour(juce::Label::textColourId, AlchemyTheme::textMuted());
    widthSlider.setColour(juce::Slider::textBoxTextColourId, AlchemyTheme::textPrimary());

    // Update mode toggle pills & bypass bar for current theme
    simpleModeBtn.setColour(juce::TextButton::buttonColourId, !isAdvancedMode ? AlchemyTheme::textPrimary() : juce::Colours::transparentBlack);
    simpleModeBtn.setColour(juce::TextButton::textColourOffId, !isAdvancedMode ? AlchemyTheme::bgTop() : AlchemyTheme::textMuted());
    advModeBtn.setColour(juce::TextButton::buttonColourId, isAdvancedMode ? AlchemyTheme::textPrimary() : juce::Colours::transparentBlack);
    advModeBtn.setColour(juce::TextButton::textColourOffId, isAdvancedMode ? AlchemyTheme::bgTop() : AlchemyTheme::textMuted());

    if (presetBrowserModal)
        presetBrowserModal->refreshList();

    syncBypassButtons();
    sendLookAndFeelChange();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::setPreviewView(int viewIdx)
{
    if (viewIdx == 3)
    {
        AlchemyTheme::lightMode = true;
        applyThemeColours();
        if (presetBrowserModal) presetBrowserModal->setVisible(false);
        setAdvancedMode(false);
    }
    else if (viewIdx == 1)
    {
        AlchemyTheme::lightMode = false;
        applyThemeColours();
        if (presetBrowserModal) presetBrowserModal->setVisible(false);
        setAdvancedMode(true);
        selectChamber(0); // 01 AUTO-TUNE first in signal chain
    }
    else if (viewIdx == 2)
    {
        AlchemyTheme::lightMode = false;
        applyThemeColours();
        setAdvancedMode(false);
        if (presetBrowserModal)
        {
            presetBrowserModal->refreshList();
            presetBrowserModal->setVisible(true);
            presetBrowserModal->toFront(true);
        }
    }
    else
    {
        AlchemyTheme::lightMode = false;
        applyThemeColours();
        if (presetBrowserModal) presetBrowserModal->setVisible(false);
        setAdvancedMode(false);
    }
    updatePresetDisplay();
    resized();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::setAdvancedMode(bool adv)
{
    isAdvancedMode = adv;
    simpleModeBtn.setColour(juce::TextButton::buttonColourId, !adv ? AlchemyTheme::textPrimary() : juce::Colours::transparentBlack);
    simpleModeBtn.setColour(juce::TextButton::textColourOffId, !adv ? AlchemyTheme::bgTop() : AlchemyTheme::textMuted());
    advModeBtn.setColour(juce::TextButton::buttonColourId, adv ? AlchemyTheme::textPrimary() : juce::Colours::transparentBlack);
    advModeBtn.setColour(juce::TextButton::textColourOffId, adv ? AlchemyTheme::bgTop() : AlchemyTheme::textMuted());

    prevPresetBtn.setVisible(!adv);
    nextPresetBtn.setVisible(!adv);
    artistInput.setVisible(!adv);
    conjureBtn.setVisible(!adv);
    openPresetsBtn.setVisible(!adv);
    textureCycleBtn.setVisible(!adv);
    if (artistSuggestPopup && adv)
        artistSuggestPopup->setVisible(false);

    for (auto& mc : macroColumns)
        if (mc) mc->setVisible(!adv);

    for (auto& card : chamberCards)
        if (card) card->setVisible(adv);

    outGainSlider.setVisible(adv);
    outGainLabel.setVisible(adv);
    widthSlider.setVisible(adv);
    widthLabel.setVisible(adv);

    if (adv)
        rebuildInspectorControls();
    else
    {
        for (int i = 0; i < 4; ++i) { inspSliders[static_cast<size_t>(i)].setVisible(false); inspLabels[static_cast<size_t>(i)].setVisible(false); }
        inspChoiceBox.setVisible(false);
        inspChoiceLabel.setVisible(false);
        inspToggleBtn.setVisible(false);
    }

    resized();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::selectChamber(int chamberIndex)
{
    selectedChamber = juce::jlimit(0, 11, chamberIndex);
    for (int i = 0; i < 12; ++i)
        if (chamberCards[static_cast<size_t>(i)])
            chamberCards[static_cast<size_t>(i)]->setSelected(i == selectedChamber);
    if (isAdvancedMode)
        rebuildInspectorControls();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::rebuildInspectorControls()
{
    const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
    const auto specCol = getAccentColour(spec.accentKind);

    for (auto& att : inspSliderAtts) att.reset();
    inspChoiceAtt.reset();
    inspToggleAtt.reset();

    for (int i = 0; i < 4; ++i)
    {
        const bool active = i < static_cast<int>(spec.sliders.size());
        auto& sl = inspSliders[static_cast<size_t>(i)];
        auto& lb = inspLabels[static_cast<size_t>(i)];
        sl.setVisible(active);
        lb.setVisible(active);
        if (active)
        {
            sl.setColour(juce::Slider::trackColourId, specCol);
            lb.setText(spec.sliders[static_cast<size_t>(i)].label, juce::dontSendNotification);
            inspSliderAtts[static_cast<size_t>(i)] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.apvts, spec.sliders[static_cast<size_t>(i)].id, sl);
        }
    }

    const bool hasChoice = (spec.choiceId != nullptr);
    inspChoiceBox.setVisible(hasChoice);
    inspChoiceLabel.setVisible(hasChoice);
    if (hasChoice)
    {
        inspChoiceBox.clear(juce::dontSendNotification);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(audioProcessor.apvts.getParameter(spec.choiceId)))
            inspChoiceBox.addItemList(p->choices, 1);
        inspChoiceLabel.setText(spec.choiceLabel, juce::dontSendNotification);
        inspChoiceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            audioProcessor.apvts, spec.choiceId, inspChoiceBox);
    }

    const bool hasToggle = (spec.toggleId != nullptr);
    inspToggleBtn.setVisible(hasToggle);
    if (hasToggle)
    {
        inspToggleBtn.setButtonText(spec.toggleLabel);
        inspToggleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.apvts, spec.toggleId, inspToggleBtn);
    }

    resized();
}

void PrateekVocalAlchemyAudioProcessorEditor::stepPreset(int delta)
{
    const int n = audioProcessor.presetManager.getNumPresets();
    if (n <= 0) return;
    const int nextIdx = (audioProcessor.presetManager.getCurrentPresetIndex() + delta + n) % n;
    audioProcessor.presetManager.applyPreset(nextIdx, audioProcessor.apvts);
    sigilPulse = 1.0f;
    updatePresetDisplay();
}

void PrateekVocalAlchemyAudioProcessorEditor::triggerArtistConjure()
{
    const auto typed = artistInput.getText().trim();
    if (typed.isEmpty()) return;

    const int modeVal = audioProcessor.apvts.getRawParameterValue("vocal_mode")
        ? static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("vocal_mode")->load()))
        : 0;
    const auto modeHint = (modeVal == 1) ? VocalCategory::Adlib : (modeVal == 2 ? VocalCategory::Double : VocalCategory::Main);

    audioProcessor.presetManager.conjureAndApplyArtist(typed, modeHint, audioProcessor.apvts);
    artistInput.clear();
    if (artistSuggestPopup) artistSuggestPopup->setVisible(false);
    sigilPulse = 1.0f;
    updatePresetDisplay();
}

void PrateekVocalAlchemyAudioProcessorEditor::updatePresetDisplay()
{
    openPresetsBtn.setButtonText("PRESETS (" + juce::String(audioProcessor.presetManager.getNumPresets()) + ")");
    static const char* kTexNames[6] = { "TUBE", "TAPE", "ARCANE", "VELVET SILK", "CHROME FUZZ", "PSYCH GRAIN" };
    const int texIdx = audioProcessor.apvts.getRawParameterValue("sat_mode")
        ? juce::jlimit(0, 5, static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("sat_mode")->load())))
        : 0;
    textureCycleBtn.setButtonText(juce::String("TEX: ") + kTexNames[texIdx]);
    for (auto& mc : macroColumns) if (mc) mc->repaint();
    for (auto& c : chamberCards) if (c) c->repaint();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::syncBypassButtons()
{
    const bool bypassed = audioProcessor.apvts.getRawParameterValue("bypass")
        && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f;

    for (auto& mc : macroColumns)
        if (mc) mc->setPowerActive(!bypassed);

    const auto dryBg = bypassed
        ? (AlchemyTheme::lightMode ? juce::Colour(0xFF1E293B) : juce::Colour(0xFF232B3D))
        : AlchemyTheme::surfaceCard().withAlpha(0.85f);
    const auto dryTxt = bypassed ? juce::Colours::white : AlchemyTheme::textMuted();

    dryVocalBtn.setToggleState(bypassed, juce::dontSendNotification);
    dryVocalBtn.setColour(juce::TextButton::buttonColourId, dryBg);
    dryVocalBtn.setColour(juce::TextButton::buttonOnColourId, dryBg);
    dryVocalBtn.setColour(juce::TextButton::textColourOffId, dryTxt);
    dryVocalBtn.setColour(juce::TextButton::textColourOnId, dryTxt);

    const auto wetBg = !bypassed
        ? (AlchemyTheme::lightMode ? juce::Colour(0xFF0F172A) : juce::Colour(0xFF10262D))
        : AlchemyTheme::surfaceCard().withAlpha(0.75f);
    const auto wetTxt = !bypassed
        ? (AlchemyTheme::lightMode ? juce::Colours::white : AlchemyTheme::auroraTeal())
        : AlchemyTheme::textDim();

    wetAlchemyBtn.setToggleState(!bypassed, juce::dontSendNotification);
    wetAlchemyBtn.setColour(juce::TextButton::buttonColourId, wetBg);
    wetAlchemyBtn.setColour(juce::TextButton::buttonOnColourId, wetBg);
    wetAlchemyBtn.setColour(juce::TextButton::textColourOffId, wetTxt);
    wetAlchemyBtn.setColour(juce::TextButton::textColourOnId, wetTxt);

    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::timerCallback()
{
    animPhase += 0.033f;
    sigilPulse *= 0.92f;

    for (auto& s : stars)
    {
        s.y -= s.speed;
        if (s.y < 0.0f) s.y = 1.0f;
    }

    const bool analyzing = audioProcessor.isAnalyzing();
    if (cancelAnalyzeBtn.isVisible() && !analyzing)
    {
        cancelAnalyzeBtn.setVisible(false);
        showAnalyzeBanner = true;
        bannerTimerTicks = 150;
        updatePresetDisplay();
    }
    if (bannerTimerTicks > 0 && --bannerTimerTicks == 0)
        showAnalyzeBanner = false;

    for (auto& mc : macroColumns)
        if (mc && mc->isVisible()) mc->repaint();
    for (auto& c : chamberCards)
        if (c && c->isVisible()) c->repaint();

    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    if (artistSuggestPopup && artistSuggestPopup->isVisible() && !artistSuggestPopup->getBounds().contains(e.getPosition()))
        artistSuggestPopup->setVisible(false);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawTopPillBar(juce::Graphics& g, juce::Rectangle<float> bar)
{
    // Floating frosted-glass pill bar with subtle top highlight
    g.setColour(AlchemyTheme::surfacePill());
    g.fillRoundedRectangle(bar, bar.getHeight() * 0.5f);
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(bar, bar.getHeight() * 0.5f, 1.0f);

    if (!AlchemyTheme::lightMode)
    {
        g.setColour(AlchemyTheme::topSpecular().withAlpha(0.25f));
        g.drawHorizontalLine(static_cast<int>(bar.getY() + 1.0f), bar.getX() + 26.0f, bar.getRight() - 26.0f);
    }

    // ---- HERO BRAND BADGE: "Prateek  [oneclick]  VOXDNA" ----
    const float cy = bar.getCentreY();
    auto badge = juce::Rectangle<float>(bar.getX() + 5.0f, bar.getY() + 4.0f, 268.0f, bar.getHeight() - 8.0f);
    const float badgeR = badge.getHeight() * 0.5f;

    // Soft outer luminous aurora glow behind the badge
    if (!AlchemyTheme::lightMode)
    {
        juce::ColourGradient badgeGlow(AlchemyTheme::auroraTeal().withAlpha(0.26f), badge.getCentreX(), badge.getCentreY(),
                                       juce::Colours::transparentBlack, badge.getRight() + 18.0f, badge.getCentreY(), true);
        g.setGradientFill(badgeGlow);
        g.fillRoundedRectangle(badge.expanded(6.0f, 3.0f), badgeR + 4.0f);
    }

    // Luxury high-contrast obsidian-aurora badge surface (pops cleanly in both Dark & Light modes!)
    {
        juce::ColourGradient plaqueGrad(juce::Colour(0xFF102433), badge.getX(), badge.getY(),
                                        juce::Colour(0xFF1B1633), badge.getRight(), badge.getBottom(), false);
        plaqueGrad.addColour(0.55, juce::Colour(0xFF0E1728));
        g.setGradientFill(plaqueGrad);
        g.fillRoundedRectangle(badge, badgeR);

        // Luminous gradient border (Teal -> Gold -> Violet)
        juce::ColourGradient borderGrad(juce::Colour(0xFF5EEAD4), badge.getX(), badge.getY(),
                                        juce::Colour(0xFFF5C26B), badge.getRight(), badge.getBottom(), false);
        borderGrad.addColour(0.5, juce::Colour(0xFFA78BFA));
        g.setGradientFill(borderGrad);
        g.drawRoundedRectangle(badge.reduced(0.5f), badgeR, 1.5f);
    }

    // Glowing Crest Emblem inside badge
    const float cx = badge.getX() + 20.0f;
    {
        juce::ColourGradient crestAura(juce::Colour(0x665EEAD4), cx, cy,
                                       juce::Colours::transparentBlack, cx + 15.0f, cy, true);
        g.setGradientFill(crestAura);
        g.fillEllipse(cx - 14.0f, cy - 14.0f, 28.0f, 28.0f);

        g.setColour(juce::Colour(0xFF5EEAD4));
        g.drawEllipse(cx - 9.5f, cy - 9.5f, 19.0f, 19.0f, 1.5f);
        juce::Path tri;
        tri.startNewSubPath(cx, cy - 6.6f);
        tri.lineTo(cx + 6.0f, cy + 5.0f);
        tri.lineTo(cx - 6.0f, cy + 5.0f);
        tri.closeSubPath();
        g.setColour(juce::Colour(0xFFF5C26B));
        g.strokePath(tri, juce::PathStrokeType(1.45f));
        g.setColour(juce::Colours::white);
        g.fillEllipse(cx - 2.0f, cy - 0.5f, 4.0f, 4.0f);
    }

    // 1) "Prateek" — Crisp Bold Bright Platinum
    const float tx = badge.getX() + 36.0f;
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    g.setColour(juce::Colour(0xFFF8FAFC));
    g.drawText("Prateek", static_cast<int>(tx), static_cast<int>(badge.getY()), 62, static_cast<int>(badge.getHeight()), juce::Justification::centredLeft);

    // 2) "oneclick" — Electric Aurora Teal Capsule Pill
    auto ocPill = juce::Rectangle<float>(tx + 61.0f, cy - 10.5f, 66.0f, 21.0f);
    {
        juce::ColourGradient ocGrad(juce::Colour(0xFF5EEAD4), ocPill.getX(), ocPill.getY(),
                                    juce::Colour(0xFF2DD4BF), ocPill.getRight(), ocPill.getBottom(), false);
        g.setGradientFill(ocGrad);
        g.fillRoundedRectangle(ocPill, 10.5f);
        g.setColour(juce::Colour(0xFF06131C));
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText("oneclick", ocPill, juce::Justification::centred);
    }

    // 3) "VOXDNA" — EXTRA-BOLD Radiant Metallic Gold -> White -> Cyan Vector Path with Glow!
    {
        const float vx = ocPill.getRight() + 7.0f;
        const juce::Font voxFont(juce::FontOptions(21.0f, juce::Font::bold));
        juce::GlyphArrangement ga;
        ga.addLineOfText(voxFont, "VOXDNA", vx, cy + 7.2f);
        juce::Path voxPath;
        ga.createPath(voxPath);

        // Soft glowing outer halo behind VOXDNA
        g.setColour(juce::Colour(0x5CF5C26B));
        g.strokePath(voxPath, juce::PathStrokeType(3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0x485EEAD4));
        g.strokePath(voxPath, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // High-contrast metallic gold -> pure white -> aurora teal gradient fill
        auto voxBounds = voxPath.getBounds();
        juce::ColourGradient voxGrad(juce::Colour(0xFFFFDF8E), voxBounds.getX(), voxBounds.getY(),
                                     juce::Colour(0xFF5EEAD4), voxBounds.getRight(), voxBounds.getBottom(), false);
        voxGrad.addColour(0.45, juce::Colours::white);
        voxGrad.addColour(0.75, juce::Colour(0xFFF5C26B));
        g.setGradientFill(voxGrad);
        g.fillPath(voxPath);

        // Crisp luminous accent bar beneath VOXDNA
        auto uBar = juce::Rectangle<float>(voxBounds.getX(), voxBounds.getBottom() + 2.0f, voxBounds.getWidth(), 1.9f);
        juce::ColourGradient uGrad(juce::Colour(0xFFF5C26B), uBar.getX(), uBar.getY(),
                                   juce::Colour(0xFF5EEAD4), uBar.getRight(), uBar.getY(), false);
        g.setGradientFill(uGrad);
        g.fillRoundedRectangle(uBar, 0.95f);
    }

    // Dynamically spaced 18-Segment Fine Level Meter (guaranteed zero overlap with right controls!)
    const float meterLeft = badge.getRight() + 14.0f;
    const float meterRight = static_cast<float>(keyRootBox.getX()) - 14.0f;
    const float availW = meterRight - meterLeft;
    if (availW >= 48.0f)
    {
        const float meterW = std::min(124.0f, availW);
        const float meterX = meterLeft + (availW - meterW) * 0.5f;
        const float level = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() * 1.45f);
        const int numSegs = 18;
        const float segGap = meterW / static_cast<float>(numSegs);
        for (int i = 0; i < numSegs; ++i)
        {
            const float frac = static_cast<float>(i + 1) / static_cast<float>(numSegs);
            const bool lit = (level >= frac * 0.85f);
            auto segCol = AlchemyTheme::lightMode ? juce::Colour(0x1E0F172A) : juce::Colours::white.withAlpha(0.11f);
            if (lit)
                segCol = (i >= 14) ? AlchemyTheme::auroraGold() : ((i >= 9) ? AlchemyTheme::auroraViolet() : AlchemyTheme::auroraTeal());

            g.setColour(segCol);
            g.fillRoundedRectangle(meterX + static_cast<float>(i) * segGap, cy - 6.5f, std::max(2.2f, segGap * 0.48f), 13.0f, 1.2f);
        }
    }

    // Theme Toggle circular icon button (Sun in Dark Mode, Moon in Light Mode)
    {
        auto tb = themeToggleBtn.getBounds().toFloat();
        g.setColour(AlchemyTheme::surfaceCard());
        g.fillEllipse(tb);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawEllipse(tb.reduced(0.5f), 1.0f);

        const float tcx = tb.getCentreX();
        const float tcy = tb.getCentreY();
        if (!AlchemyTheme::lightMode)
        {
            // Draw crisp Sun (switch to light)
            g.setColour(AlchemyTheme::auroraGold());
            g.fillEllipse(tcx - 3.3f, tcy - 3.3f, 6.6f, 6.6f);
            for (int k = 0; k < 8; ++k)
            {
                const float a = static_cast<float>(k) * (juce::MathConstants<float>::twoPi / 8.0f);
                g.drawLine(tcx + std::cos(a) * 5.0f, tcy + std::sin(a) * 5.0f,
                           tcx + std::cos(a) * 7.2f, tcy + std::sin(a) * 7.2f, 1.2f);
            }
        }
        else
        {
            // Draw crisp Crescent Moon (switch to dark)
            g.setColour(AlchemyTheme::auroraViolet());
            juce::Path moon;
            moon.addCentredArc(tcx, tcy, 5.8f, 5.8f, 0.0f, 0.6f, 5.4f, true);
            g.strokePath(moon, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Power Toggle Switch visual overlay over powerToggleBtn
    auto pb = powerToggleBtn.getBounds().toFloat();
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    g.setColour(active ? AlchemyTheme::auroraMint() : (AlchemyTheme::lightMode ? juce::Colour(0xFFCBD5E1) : juce::Colour(0xFF2B3242)));
    g.fillRoundedRectangle(pb, pb.getHeight() * 0.5f);
    const float thumbD = pb.getHeight() - 4.0f;
    const float thumbX = active ? (pb.getRight() - thumbD - 2.0f) : (pb.getX() + 2.0f);
    g.setColour(juce::Colours::white);
    g.fillEllipse(thumbX, pb.getY() + 2.0f, thumbD, thumbD);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawLivePitchPill(juce::Graphics& g, juce::Rectangle<float> pill, bool active)
{
    const bool tuneOn = active && audioProcessor.apvts.getRawParameterValue("tune_on")
        && audioProcessor.apvts.getRawParameterValue("tune_on")->load() > 0.5f;
    const float macroTune = audioProcessor.apvts.getRawParameterValue("macro_tune")
        ? audioProcessor.apvts.getRawParameterValue("macro_tune")->load() : 50.0f;
    const float hz = audioProcessor.getDetectedPitchHz();
    const float conf = audioProcessor.getPitchConfidence();
    const float cents = audioProcessor.getCorrectionCents();
    const bool singing = tuneOn && (hz > 60.0f) && (conf > 0.35f);

    // Subtle glass pill backdrop
    g.setColour(AlchemyTheme::surfacePill());
    g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);
    g.setColour(singing ? AlchemyTheme::auroraTeal().withAlpha(0.65f) : AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(pill, pill.getHeight() * 0.5f, 1.0f);

    // Left status LED dot
    const float dotX = pill.getX() + 14.0f;
    const float dotY = pill.getCentreY();
    const auto statusCol = singing ? AlchemyTheme::auroraTeal() : (tuneOn ? AlchemyTheme::auroraViolet() : AlchemyTheme::textDim());
    g.setColour(statusCol.withAlpha(0.28f));
    g.fillEllipse(dotX - 5.5f, dotY - 5.5f, 11.0f, 11.0f);
    g.setColour(statusCol);
    g.fillEllipse(dotX - 3.0f, dotY - 3.0f, 6.0f, 6.0f);

    // Active key text
    const juce::String keyLabel = keyRootBox.getText() + " " + keyScaleBox.getText();

    if (singing)
    {
        const int detMidi = static_cast<int>(std::round(audioProcessor.getDetectedMidi()));
        const int tgtMidi = static_cast<int>(std::round(audioProcessor.getTargetMidi()));
        const juce::String srcNote = juce::MidiMessage::getMidiNoteName(detMidi, true, true, 4);
        const juce::String tgtNote = juce::MidiMessage::getMidiNoteName(tgtMidi, true, true, 4);

        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("LOCK  " + srcNote + " -> " + tgtNote,
                   pill.withTrimmedLeft(26.0f).withWidth(132.0f), juce::Justification::centredLeft);

        // Live center-zero tuning cents meter bar
        auto gauge = juce::Rectangle<float>(pill.getX() + 162.0f, pill.getCentreY() - 3.5f, 116.0f, 7.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x1C0F172A) : juce::Colours::white.withAlpha(0.10f));
        g.fillRoundedRectangle(gauge, 3.5f);

        const float midX = gauge.getCentreX();
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawVerticalLine(static_cast<int>(midX), gauge.getY() - 2.0f, gauge.getBottom() + 2.0f);

        const float normC = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
        const float barW = std::abs(normC) * (gauge.getWidth() * 0.48f);
        const float barX = (normC >= 0.0f) ? midX : (midX - barW);
        g.setColour(AlchemyTheme::auroraTeal());
        g.fillRoundedRectangle(barX, gauge.getY(), std::max(3.0f, barW), gauge.getHeight(), 3.0f);

        g.setColour(AlchemyTheme::auroraTeal());
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        const juce::String sign = (cents >= 0.0f) ? "+" : "";
        g.drawText(sign + juce::String(static_cast<int>(std::round(cents))) + "c",
                   pill.withTrimmedRight(12.0f).removeFromRight(46.0f), juce::Justification::centredRight);
    }
    else
    {
        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        const juce::String stateTxt = tuneOn
            ? ("AUTO-TUNE ACTIVE   |   KEY " + keyLabel + "   |   " + juce::String(static_cast<int>(std::round(macroTune))) + "% LOCK")
            : ("AUTO-TUNE BYPASSED   |   KEY " + keyLabel);
        g.drawText(stateTxt, pill.withTrimmedLeft(24.0f).withTrimmedRight(12.0f), juce::Justification::centred);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::drawSimpleCenterpiece(juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    const float intensity = audioProcessor.apvts.getRawParameterValue("macro_intensity")
        ? audioProcessor.apvts.getRawParameterValue("macro_intensity")->load() * 0.01f : 0.65f;
    const float audioEnergy = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() + sigilPulse * 0.45f);

    // Radiant Multi-Layer Astral Halo & Precision Astrolabe centered behind typography
    const float sigilR = std::min(area.getWidth() * 0.23f, area.getHeight() * 0.46f);
    AlchemyTheme::drawAstralSigil(g, { area.getCentreX(), area.getCentreY() - 6.0f }, sigilR, animPhase, intensity, audioEnergy, active);

    const auto& preset = audioProcessor.presetManager.getCurrentPreset();
    const int nextIdx = (audioProcessor.presetManager.getCurrentPresetIndex() + 1) % std::max(1, audioProcessor.presetManager.getNumPresets());
    const auto& nextPreset = audioProcessor.presetManager.getPreset(nextIdx);

    // Tracked micro-label: INSPIRED BY
    g.setColour(AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("I N S P I R E D   B Y", area.withHeight(18.0f).withY(area.getCentreY() - 104.0f), juce::Justification::centred);

    // GIANT Bold Uppercase Artist Name with crisp atmospheric depth shadow
    auto heroRect = area.reduced(94.0f, 0.0f).withHeight(54.0f).withY(area.getCentreY() - 84.0f);
    g.setFont(juce::Font(juce::FontOptions(45.0f, juce::Font::bold)));
    if (!AlchemyTheme::lightMode && active)
    {
        g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.18f));
        g.drawText(preset.artist, heroRect.translated(0.0f, 2.0f), juce::Justification::centred, true);
    }
    g.setColour(active ? AlchemyTheme::textPrimary() : AlchemyTheme::textMuted());
    g.drawText(preset.artist, heroRect, juce::Justification::centred, true);

    // Refined Scroll Subtitle Pill
    const juce::String subText = preset.scrollName + "   |   " + preset.genre + "   |   " + preset.tagline;
    auto subPill = area.withSizeKeepingCentre(std::min(510.0f, area.getWidth() - 180.0f), 23.0f).withY(area.getCentreY() - 26.0f);
    g.setColour(AlchemyTheme::auroraTeal().withAlpha(AlchemyTheme::lightMode ? 0.11f : 0.10f));
    g.fillRoundedRectangle(subPill, 11.5f);
    g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.32f));
    g.drawRoundedRectangle(subPill, 11.5f, 0.85f);
    g.setColour(AlchemyTheme::auroraTeal());
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText(subText, subPill.reduced(12.0f, 0.0f), juce::Justification::centred, true);

    // Live Auto-Tune Pitch Lock Telemetry Pill (left side of 502px row beside 1-click Texture pill)
    const float rowX = area.getCentreX() - 251.0f;
    auto pitchPill = juce::Rectangle<float>(rowX, area.getCentreY() + 56.0f, 332.0f, 28.0f);
    drawLivePitchPill(g, pitchPill, active);

    // Analyze Result Summary Toast (if recently analyzed)
    if (showAnalyzeBanner && audioProcessor.getLastAnalyzeSummary().isNotEmpty())
    {
        auto toast = area.withSizeKeepingCentre(470.0f, 24.0f).withY(area.getY() + 4.0f);
        g.setColour(AlchemyTheme::auroraMint().withAlpha(0.16f));
        g.fillRoundedRectangle(toast, 12.0f);
        g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.55f));
        g.drawRoundedRectangle(toast, 12.0f, 1.0f);
        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("*  " + audioProcessor.getLastAnalyzeSummary(), toast, juce::Justification::centred, true);
    }

    // Bottom Next-Preset Hint
    g.setColour(AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    g.drawText("TAP  >  FOR  " + nextPreset.artist + "    |    DRAG DIALS BELOW TO SCULPT",
               area.withHeight(18.0f).withY(area.getBottom() - 20.0f), juce::Justification::centred);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAdvancedVisualizer(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(area, 12.0f);
    g.setColour(AlchemyTheme::hairline());
    g.drawRoundedRectangle(area, 12.0f, 1.0f);

    const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
    const auto specCol = getAccentColour(spec.accentKind);
    auto inner = area.reduced(12.0f, 8.0f);

    if (selectedChamber == 2) // VOCAL EQ — Pro-Q Style Gradient Curve + Freq Grid!
    {
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("LIVE VOCAL EQ CURVE  (40 Hz - 18 kHz)", inner.removeFromTop(14.0f), juce::Justification::centredLeft);

        const float midY = inner.getCentreY();
        g.setColour(AlchemyTheme::hairline());
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

        // Subtle vertical log-frequency grid lines (100 Hz, 1 kHz, 10 kHz)
        const float gridFreqs[3] = { 100.0f, 1000.0f, 10000.0f };
        const char* gridLabels[3] = { "100", "1k", "10k" };
        g.setFont(juce::Font(juce::FontOptions(8.5f)));
        for (int k = 0; k < 3; ++k)
        {
            const float u = std::log(gridFreqs[k] / 40.0f) / std::log(18000.0f / 40.0f);
            const float gx = inner.getX() + u * inner.getWidth();
            g.setColour(AlchemyTheme::hairline());
            g.drawVerticalLine(static_cast<int>(gx), inner.getY(), inner.getBottom() - 10.0f);
            g.setColour(AlchemyTheme::textDim());
            g.drawText(gridLabels[k], static_cast<int>(gx - 12.0f), static_cast<int>(inner.getBottom() - 11.0f), 24, 11, juce::Justification::centred);
        }

        juce::Path curve;
        juce::Path fillArea;
        const int pts = 84;
        for (int i = 0; i <= pts; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(pts);
            const float freq = 40.0f * std::pow(18000.0f / 40.0f, u);
            const float db = juce::jlimit(-12.0f, 12.0f, audioProcessor.getEQCurveMagnitudeDb(freq));
            const float x = inner.getX() + u * inner.getWidth();
            const float y = midY - (db / 12.0f) * (inner.getHeight() * 0.40f);
            if (i == 0)
            {
                curve.startNewSubPath(x, y);
                fillArea.startNewSubPath(x, midY);
                fillArea.lineTo(x, y);
            }
            else
            {
                curve.lineTo(x, y);
                fillArea.lineTo(x, y);
            }
        }
        fillArea.lineTo(inner.getRight(), midY);
        fillArea.closeSubPath();

        juce::ColourGradient fillGrad(specCol.withAlpha(0.26f), inner.getCentreX(), inner.getY(),
                                      specCol.withAlpha(0.02f), inner.getCentreX(), inner.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillArea);

        g.setColour(specCol.withAlpha(0.30f));
        g.strokePath(curve, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(specCol);
        g.strokePath(curve, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (selectedChamber == 3 || selectedChamber == 4) // COMPRESSOR or DE-ESSER GR Meter
    {
        const bool isComp = (selectedChamber == 3);
        const float gr = isComp ? audioProcessor.getCompGainReductionDb() : audioProcessor.getDeEssGainReductionDb();
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(isComp ? "DUAL FET+OPTO GAIN REDUCTION" : "SIBILANCE BAND REDUCTION", inner.removeFromTop(15.0f), juce::Justification::centredLeft);

        auto bar = inner.withSizeKeepingCentre(inner.getWidth(), 16.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(bar, 8.0f);
        const float frac = juce::jlimit(0.0f, 1.0f, gr / 14.0f);
        g.setColour(specCol);
        g.fillRoundedRectangle(bar.withX(bar.getRight() - bar.getWidth() * frac).withWidth(bar.getWidth() * frac), 8.0f);

        g.setColour(specCol);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("-" + juce::String(gr, 1) + " dB", inner.removeFromBottom(20.0f), juce::Justification::centredRight);
    }
    else if (selectedChamber == 0) // AUTO-TUNE Pitch Telemetry & Center-Zero Cents Meter
    {
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("PERIOD-LOCKED AUTO-TUNE MONITOR", inner.removeFromTop(14.0f), juce::Justification::centredLeft);

        const float hz = audioProcessor.getDetectedPitchHz();
        const float conf = audioProcessor.getPitchConfidence();
        const float cents = audioProcessor.getCorrectionCents();
        const bool locked = (hz > 60.0f && conf > 0.35f);

        juce::String noteTxt = "Ready  (" + keyRootBox.getText() + " " + keyScaleBox.getText() + ")";
        if (locked)
        {
            const juce::String srcN = juce::MidiMessage::getMidiNoteName(static_cast<int>(std::round(audioProcessor.getDetectedMidi())), true, true, 4);
            const juce::String tgtN = juce::MidiMessage::getMidiNoteName(static_cast<int>(std::round(audioProcessor.getTargetMidi())), true, true, 4);
            noteTxt = srcN + "  ->  " + tgtN + "   (" + juce::String(static_cast<int>(std::round(hz))) + " Hz)";
        }

        g.setColour(locked ? AlchemyTheme::auroraTeal() : AlchemyTheme::auroraViolet());
        g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
        g.drawText(noteTxt, inner.removeFromTop(24.0f), juce::Justification::centred);

        // Center-zero cents deviation bar
        auto gauge = inner.removeFromTop(14.0f).withSizeKeepingCentre(inner.getWidth() - 12.0f, 8.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.10f));
        g.fillRoundedRectangle(gauge, 4.0f);
        const float midX = gauge.getCentreX();
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawVerticalLine(static_cast<int>(midX), gauge.getY() - 3.0f, gauge.getBottom() + 3.0f);

        if (locked)
        {
            const float normC = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
            const float bw = std::abs(normC) * (gauge.getWidth() * 0.48f);
            const float bx = (normC >= 0.0f) ? midX : (midX - bw);
            g.setColour(AlchemyTheme::auroraTeal());
            g.fillRoundedRectangle(bx, gauge.getY(), std::max(3.0f, bw), gauge.getHeight(), 4.0f);
        }

        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText("Shift: " + juce::String(cents, 0) + " cents   |   Lock: " + juce::String(static_cast<int>(conf * 100.0f)) + "%",
                   inner, juce::Justification::centred);
    }
    else
    {
        g.setColour(specCol);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(spec.name, inner.removeFromTop(20.0f), juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        const float limGr = audioProcessor.getLimiterGainReductionDb();
        g.drawText("Look-Ahead Limiter GR: -" + juce::String(limGr, 1) + " dB\nADAA Zero-Noise Realtime Vocal DSP",
                   inner, juce::Justification::centredLeft, true);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAnalyzeModalOverlay(juce::Graphics& g)
{
    if (!audioProcessor.isAnalyzing()) return;

    g.setColour(juce::Colours::black.withAlpha(0.62f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(360, 175).toFloat();
    g.setColour(AlchemyTheme::surfaceCard());
    g.fillRoundedRectangle(card, 18.0f);
    g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.65f));
    g.drawRoundedRectangle(card, 18.0f, 1.2f);

    const float prog = audioProcessor.getAnalyzeProgress();
    g.setColour(AlchemyTheme::auroraTeal());
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("A N A L Y Z E", card.reduced(20.0f, 16.0f).removeFromTop(18.0f), juce::Justification::centred);

    g.setColour(AlchemyTheme::textPrimary());
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    const juce::String status = (prog < 0.45f) ? "Play your vocal to analyze..." : "Sculpting key, mud, air & de-ess...";
    g.drawText(status, card.reduced(20.0f, 44.0f).removeFromTop(24.0f), juce::Justification::centred);

    auto bar = card.withSizeKeepingCentre(280.0f, 7.0f).withY(card.getCentreY() + 2.0f);
    g.setColour(AlchemyTheme::hairline());
    g.fillRoundedRectangle(bar, 3.5f);
    g.setColour(AlchemyTheme::auroraMint());
    g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.05f, 1.0f, prog)), 3.5f);
}

void PrateekVocalAlchemyAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // 1. Rich Obsidian Glass (or Crisp MUZE Alabaster) Background Gradient
    juce::ColourGradient bg(AlchemyTheme::bgTop(), b.getCentreX(), 0.0f,
                            AlchemyTheme::bgBottom(), b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Sweeping ambient aurora lighting (subtle atmospheric depth)
    {
        const float mistA = AlchemyTheme::lightMode ? 0.045f : 0.085f;
        juce::ColourGradient mist1(AlchemyTheme::auroraTeal().withAlpha(mistA), b.getWidth() * 0.18f, b.getHeight() * 0.22f,
                                   juce::Colours::transparentBlack, b.getWidth() * 0.62f, b.getHeight() * 0.72f, true);
        g.setGradientFill(mist1);
        g.fillRect(b);

        juce::ColourGradient mist2(AlchemyTheme::auroraViolet().withAlpha(mistA * 1.05f), b.getWidth() * 0.82f, b.getHeight() * 0.34f,
                                   juce::Colours::transparentBlack, b.getWidth() * 0.34f, b.getHeight() * 0.88f, true);
        g.setGradientFill(mist2);
        g.fillRect(b);
    }

    // Microscopic drifting stardust specks (in Dark Mode)
    if (!AlchemyTheme::lightMode)
    {
        for (const auto& s : stars)
        {
            const auto c = (s.colIdx == 0) ? AlchemyTheme::auroraTeal()
                         : (s.colIdx == 1) ? AlchemyTheme::auroraViolet() : AlchemyTheme::auroraGold();
            g.setColour(c.withAlpha(0.24f));
            g.fillEllipse(s.x * b.getWidth(), s.y * b.getHeight(), s.radius * 2.0f, s.radius * 2.0f);
        }
    }

    // 2. Floating Top Pill Bar
    drawTopPillBar(g, juce::Rectangle<float>(18.0f, 12.0f, b.getWidth() - 36.0f, 48.0f));

    if (!isAdvancedMode)
    {
        // 3a. SIMPLE MODE Centerpiece
        auto centerArea = juce::Rectangle<float>(18.0f, 64.0f, b.getWidth() - 36.0f, b.getHeight() - 270.0f);
        drawSimpleCenterpiece(g, centerArea);

        // Elevated frosted-glass dock for the 6 rotary macro dials
        auto macroDock = juce::Rectangle<float>(18.0f, b.getHeight() - 202.0f, b.getWidth() - 36.0f, 130.0f);
        g.setColour(AlchemyTheme::surfacePill());
        g.fillRoundedRectangle(macroDock, 18.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(macroDock, 18.0f, 1.0f);

        // Subtle vertical dividers between the 6 macro dials
        const float colW = (macroDock.getWidth() - 12.0f) / 6.0f;
        g.setColour(AlchemyTheme::hairline());
        for (int i = 1; i < 6; ++i)
        {
            const float x = macroDock.getX() + 6.0f + static_cast<float>(i) * colW;
            g.drawVerticalLine(static_cast<int>(x), macroDock.getY() + 16.0f, macroDock.getBottom() - 16.0f);
        }
    }
    else
    {
        // 3b. ADVANCED MODE — Signal Chain Header, Connecting Aurora Lines & Inspector Surface
        const auto& preset = audioProcessor.presetManager.getCurrentPreset();
        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
        g.drawText(preset.artist + "   |   " + preset.scrollName, 24, 66, 420, 24, juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("12-CHAMBER STUDIO SIGNAL CHAIN  (Click card to edit  |  Click ON/OFF pill to bypass)",
                   static_cast<int>(b.getWidth()) - 540, 68, 516, 20, juce::Justification::centredRight);

        // Subtle glowing horizontal signal links between adjacent chamber cards
        for (int row = 0; row < 2; ++row)
        {
            for (int col = 0; col < 5; ++col)
            {
                const int i = row * 6 + col;
                if (chamberCards[static_cast<size_t>(i)] && chamberCards[static_cast<size_t>(i + 1)])
                {
                    auto r1 = chamberCards[static_cast<size_t>(i)]->getBounds().toFloat();
                    auto r2 = chamberCards[static_cast<size_t>(i + 1)]->getBounds().toFloat();
                    g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.35f));
                    g.drawLine(r1.getRight(), r1.getCentreY(), r2.getX(), r2.getCentreY(), 1.5f);
                }
            }
        }

        // Precision Inspector Deck Background
        auto inspRect = juce::Rectangle<float>(20.0f, b.getHeight() - 266.0f, b.getWidth() - 40.0f, 192.0f);
        g.setColour(AlchemyTheme::surfaceCard().withAlpha(0.94f));
        g.fillRoundedRectangle(inspRect, 16.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(inspRect, 16.0f, 1.0f);

        const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
        g.setColour(getAccentColour(spec.accentKind));
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(juce::String(spec.name) + "  CHAMBER", inspRect.reduced(16.0f, 10.0f).removeFromTop(20.0f), juce::Justification::centredLeft);

        // Right-hand live visualizer box
        auto vizRect = inspRect.reduced(14.0f, 14.0f).removeFromRight(inspRect.getWidth() * 0.35f).withTrimmedBottom(44.0f);
        drawAdvancedVisualizer(g, vizRect);
    }

    // 4. Analyze Modal Overlay (if running)
    drawAnalyzeModalOverlay(g);
}

void PrateekVocalAlchemyAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    const int w = bounds.getWidth();
    const int h = bounds.getHeight();

    // ---- Floating Top Pill Bar Layout ----
    const int barY = 22;
    const int barH = 28;
    int rx = w - 26;

    powerToggleBtn.setBounds(rx - 38, barY + 4, 38, 20); rx -= 46;
    themeToggleBtn.setBounds(rx - 26, barY + 1, 26, 26); rx -= 34;
    advModeBtn.setBounds(rx - 74, barY, 74, barH); rx -= 76;
    simpleModeBtn.setBounds(rx - 62, barY, 62, barH); rx -= 70;
    analyzeBtn.setBounds(rx - 82, barY, 82, barH); rx -= 90;
    vocalModeBox.setBounds(rx - 78, barY, 78, barH); rx -= 84;
    keyScaleBox.setBounds(rx - 58, barY, 58, barH); rx -= 62;
    keyRootBox.setBounds(rx - 52, barY, 52, barH);

    // ---- Bottom A/B Comparison Strip ----
    const int abY = h - 56;
    const int abW = (w - 50) / 2;
    dryVocalBtn.setBounds(18, abY, abW, 40);
    wetAlchemyBtn.setBounds(32 + abW, abY, abW, 40);

    if (!isAdvancedMode)
    {
        const int centerTop = 64;
        const int centerH = h - 270;
        const int midY = centerTop + centerH / 2;

        prevPresetBtn.setBounds(34, midY - 22, 42, 42);
        nextPresetBtn.setBounds(w - 76, midY - 22, 42, 42);

        // Centered Artist Search + Conjure + Presets row
        const int searchW = 290;
        const int conjW = 88;
        const int presW = 108;
        const int totalW = searchW + conjW + presW + 16;
        const int sx = (w - totalW) / 2;
        const int sy = midY + 12;

        artistInput.setBounds(sx, sy, searchW, 34);
        conjureBtn.setBounds(sx + searchW + 8, sy, conjW, 34);
        openPresetsBtn.setBounds(sx + searchW + conjW + 16, sy, presW, 34);
        textureCycleBtn.setBounds(sx + 340, sy + 44, totalW - 340, 28);

        if (artistSuggestPopup)
            artistSuggestPopup->setBounds(sx, sy + 38, searchW + conjW + 8, artistSuggestPopup->getHeight());

        // Bottom 6-Column Sculpted Rotary Macro Dock
        const int dockX = 24;
        const int dockY = h - 198;
        const int colW = (w - 48) / 6;
        for (int i = 0; i < 6; ++i)
            if (macroColumns[static_cast<size_t>(i)])
                macroColumns[static_cast<size_t>(i)]->setBounds(dockX + i * colW, dockY, colW, 122);
    }
    else
    {
        // 12-Chamber 2x6 Matrix
        const int gridTop = 96;
        const int gridH = std::max(180, h - 376);
        const int rowH = (gridH - 14) / 2;
        const int gapX = 12;
        const int cardW = (w - 40 - gapX * 5) / 6;

        for (int r = 0; r < 2; ++r)
        {
            for (int c = 0; c < 6; ++c)
            {
                const int idx = r * 6 + c;
                if (chamberCards[static_cast<size_t>(idx)])
                    chamberCards[static_cast<size_t>(idx)]->setBounds(
                        20 + c * (cardW + gapX),
                        gridTop + r * (rowH + 14),
                        cardW, rowH);
            }
        }

        // Precision Inspector Deck (left 61% controls, right 35% visualizer + output/width)
        auto insp = juce::Rectangle<int>(36, h - 228, w - 72, 142);
        auto rightPane = insp.removeFromRight(static_cast<int>((w - 40) * 0.35f));
        insp.removeFromRight(18);

        // Up to 4 sliders in 2x2 grid
        const int halfW = (insp.getWidth() - 16) / 2;
        for (int i = 0; i < 4; ++i)
        {
            const int col = i % 2;
            const int row = i / 2;
            const int sx = insp.getX() + col * (halfW + 16);
            const int sy = insp.getY() + row * 50;
            inspLabels[static_cast<size_t>(i)].setBounds(sx, sy, halfW, 16);
            inspSliders[static_cast<size_t>(i)].setBounds(sx, sy + 17, halfW, 26);
        }

        // Optional mode ComboBox / Ping-Pong toggle on row 3
        const int optY = insp.getY() + 104;
        inspChoiceLabel.setBounds(insp.getX(), optY + 2, 68, 22);
        inspChoiceBox.setBounds(insp.getX() + 70, optY, 132, 24);
        inspToggleBtn.setBounds(insp.getX() + 218, optY, 124, 24);

        // Global Out Gain + Width underneath visualizer on right pane
        auto globalRow = rightPane.removeFromBottom(36);
        const int gw = (globalRow.getWidth() - 10) / 2;
        outGainLabel.setBounds(globalRow.getX(), globalRow.getY(), gw, 14);
        outGainSlider.setBounds(globalRow.getX(), globalRow.getY() + 14, gw, 22);
        widthLabel.setBounds(globalRow.getX() + gw + 10, globalRow.getY(), gw, 14);
        widthSlider.setBounds(globalRow.getX() + gw + 10, globalRow.getY() + 14, gw, 22);
    }

    cancelAnalyzeBtn.setBounds((w - 92) / 2, h / 2 + 34, 92, 28);

    if (presetBrowserModal)
        presetBrowserModal->setBounds(bounds);
}
