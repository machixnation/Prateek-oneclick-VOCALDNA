#include "PluginEditor.h"
#include <cmath>

namespace
{
// Accent kind indices: 0 = Bio-Cyan, 1 = Laser Magenta, 2 = Molten Amber, 3 = Neon Emerald, 4 = Signal Coral, 5 = Platinum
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
        { "AUTO-TUNE",     "tune_on",   "tune_speed",  0,
          { { "tune_speed", "Retune Speed" }, { "tune_humanize", "Humanize" }, { "tune_formant", "Formant Tilt" } } },
        { "FOUNDATION",    "found_on",  "found_hpf",   3,
          { { "found_hpf", "Low Cut (Hz)" }, { "found_gate", "Noise Gate (dB)" }, { "found_clean", "Proximity Clean" } } },
        { "VOCAL EQ",      "eq_on",     "eq_air",      0,
          { { "eq_body", "Body 185Hz (dB)" }, { "eq_mud", "Mud 310Hz (dB)" }, { "eq_presence", "Presence 3.2k (dB)" }, { "eq_air", "Maag Silk Air (dB)" } } },
        { "COMPRESSOR",    "comp_on",   "comp_amount", 2,
          { { "comp_amount", "Glue Amount" }, { "comp_ratio", "Ratio" }, { "comp_release", "Release (ms)" }, { "comp_mix", "Parallel Mix" } } },
        { "DYN DE-ESS",    "deess_on",  "deess_amount",1,
          { { "deess_amount", "Sibilance & Silk" }, { "deess_freq", "Focus Band (Hz)" } } },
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
        { "DIMENSION",     "chorus_on", "chorus_mix",  0,
          { { "chorus_mix", "Dimension Mix" }, { "chorus_depth", "Mod Depth" } } },
        { "THROW DELAY",   "delay_on",  "delay_mix",   1,
          { { "delay_mix", "Delay Mix" }, { "delay_fb", "Feedback" }, { "delay_duck", "Vocal Ducking" } },
          "delay_div", "Sync", "delay_pingpong", "Ping-Pong" },
        { "PLATE REVERB",  "rev_on",    "rev_mix",     3,
          { { "rev_mix", "Reverb Mix" }, { "rev_decay", "Decay Tail" }, { "rev_predelay", "Pre-Delay (ms)" }, { "rev_shimmer", "Silk Shimmer" } } }
    }};
    return kSpecs;
}
} // namespace

// =============================================================================
// MacroColumn — Machined Hardware Encoder with 15-Segment LED Collar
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

        // Auto-engage Auto-Tune if user turns up TUNE macro while bypassed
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
    auto b = getLocalBounds().toFloat().reduced(3.0f);
    const bool hovered = isMouseOver();
    const auto col = powerOn ? resolveAccent() : AlchemyTheme::textDim();
    const float val = getValue();
    const float norm = juce::jlimit(0.0f, 1.0f, val * 0.01f);

    // Recessed brushed hardware tile
    {
        const auto topC = hovered ? AlchemyTheme::surfaceCardHi() : AlchemyTheme::surfaceCard();
        const auto botC = AlchemyTheme::surfaceInset();
        juce::ColourGradient tileGrad(topC, b.getX(), b.getY(), botC, b.getX(), b.getBottom(), false);
        g.setGradientFill(tileGrad);
        g.fillRoundedRectangle(b, 9.0f);

        // Top accent stripe (2px signature studio rail)
        g.setColour(col.withAlpha(powerOn ? (hovered ? 0.90f : 0.45f) : 0.14f));
        g.fillRoundedRectangle(b.getX() + 10.0f, b.getY() + 1.0f, b.getWidth() - 20.0f, 2.2f, 1.1f);

        g.setColour(hovered ? col.withAlpha(0.55f) : AlchemyTheme::hairline());
        g.drawRoundedRectangle(b, 9.0f, 1.0f);
    }

    // Header row inside tile: label left + live % right
    auto header = b.reduced(10.0f, 6.0f).removeFromTop(18.0f);
    g.setColour(hovered ? col : AlchemyTheme::textSecondary());
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(labelText, header, juce::Justification::centredLeft);

    g.setColour(powerOn ? col : AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    g.drawText(juce::String(static_cast<int>(std::round(val))) + "%", header, juce::Justification::centredRight);

    // Hardware rotary knob with 15-segment discrete LED collar
    const float availH = std::max(54.0f, b.getHeight() - 34.0f);
    const float dialSize = std::min(88.0f, std::min(b.getWidth() - 22.0f, availH));
    const float cx = b.getCentreX();
    const float cy = b.getY() + 25.0f + availH * 0.50f;
    const float ledR = dialSize * 0.47f;
    const float capR = dialSize * 0.34f;

    const float startAngle = -2.3561945f; // -135 deg
    const float endAngle   =  2.3561945f; // +135 deg
    const float valAngle   = startAngle + norm * (endAngle - startAngle);

    // Ambient under-glow in dark mode
    if (powerOn && norm > 0.04f && !AlchemyTheme::lightMode)
    {
        juce::ColourGradient glow(col.withAlpha(0.11f + norm * 0.09f), cx, cy,
                                  juce::Colours::transparentBlack, cx + ledR * 1.35f, cy, true);
        g.setGradientFill(glow);
        g.fillEllipse(cx - ledR * 1.35f, cy - ledR * 1.35f, ledR * 2.7f, ledR * 2.7f);
    }

    // 15 discrete studio LED segments around the 270-deg bezel (hardware console signature!)
    constexpr int kNumLeds = 15;
    for (int i = 0; i < kNumLeds; ++i)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(kNumLeds - 1);
        const float a = startAngle + frac * (endAngle - startAngle);
        const bool lit = powerOn && (norm >= frac - 0.02f) && (norm > 0.005f);

        const float rIn  = ledR - 4.5f;
        const float rOut = ledR + 1.5f;
        const float x1 = cx + std::sin(a) * rIn;
        const float y1 = cy - std::cos(a) * rIn;
        const float x2 = cx + std::sin(a) * rOut;
        const float y2 = cy - std::cos(a) * rOut;

        if (lit && !AlchemyTheme::lightMode)
        {
            g.setColour(col.withAlpha(0.32f));
            g.drawLine(x1, y1, x2, y2, 4.6f);
        }
        g.setColour(lit ? col : (AlchemyTheme::lightMode ? juce::Colour(0x280F172A) : juce::Colours::white.withAlpha(0.12f)));
        g.drawLine(x1, y1, x2, y2, lit ? 2.4f : 1.7f);
    }

    // Outer recessed bezel shadow around aluminum knob
    g.setColour(juce::Colours::black.withAlpha(AlchemyTheme::lightMode ? 0.14f : 0.55f));
    g.fillEllipse(cx - capR - 2.0f, cy - capR - 1.0f, (capR + 2.0f) * 2.0f, (capR + 2.0f) * 2.0f);

    // Machined brushed aluminum / titanium encoder cap
    {
        const juce::Colour capTop = AlchemyTheme::lightMode ? juce::Colour(0xFFFFFFFF) : juce::Colour(0xFF282F40);
        const juce::Colour capBot = AlchemyTheme::lightMode ? juce::Colour(0xFFD6DCE7) : juce::Colour(0xFF11151E);
        juce::ColourGradient capGrad(capTop, cx, cy - capR, capBot, cx, cy + capR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        // Inner chamfer ring
        g.setColour(hovered ? col.withAlpha(0.65f) : AlchemyTheme::hairlineBright());
        g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 1.2f);
        g.setColour(AlchemyTheme::topSpecular().withAlpha(0.20f));
        g.drawEllipse(cx - capR * 0.78f, cy - capR * 0.78f, capR * 1.56f, capR * 1.56f, 0.8f);
    }

    // Rotating hardware pointer notch on outer rim of cap
    {
        const float px1 = cx + std::sin(valAngle) * (capR * 0.58f);
        const float py1 = cy - std::cos(valAngle) * (capR * 0.58f);
        const float px2 = cx + std::sin(valAngle) * (capR * 0.94f);
        const float py2 = cy - std::cos(valAngle) * (capR * 0.94f);
        g.setColour(powerOn ? col : AlchemyTheme::textDim());
        g.drawLine(px1, py1, px2, py2, 2.3f);
    }

    // Crisp center icon inside the encoder cap
    AlchemyTheme::drawMacroIcon(g, iconIndex, juce::Rectangle<float>(cx - 9.5f, cy - 9.5f, 19.0f, 19.0f), col.withAlpha(0.90f));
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
// ChamberNodeCard — 500-Series Modular Hardware FX Card (Rack Mode)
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

    // Brushed 500-series module faceplate
    {
        const auto topCol = enabled
            ? (selected ? AlchemyTheme::surfaceCardHi() : AlchemyTheme::surfaceCard().brighter(hovered ? 0.05f : 0.01f))
            : AlchemyTheme::surfaceInset().withAlpha(0.88f);
        const auto botCol = AlchemyTheme::surfaceInset();
        juce::ColourGradient grad(topCol, b.getX(), b.getY(), botCol, b.getX(), b.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(b, 8.0f);
    }

    // Top 3px color-coded hardware module stripe
    g.setColour(enabled ? accentCol.withAlpha(selected ? 1.0f : 0.65f) : AlchemyTheme::hairline());
    g.fillRoundedRectangle(b.getX() + 1.0f, b.getY() + 1.0f, b.getWidth() - 2.0f, 3.0f, 2.0f);

    g.setColour(selected ? accentCol.withAlpha(0.92f) : (enabled ? accentCol.withAlpha(hovered ? 0.50f : 0.25f) : AlchemyTheme::hairline()));
    g.drawRoundedRectangle(b, 8.0f, selected ? 1.5f : 1.0f);

    // Top row: CH-01 slot label + hardware LED switch
    auto topBar = b.reduced(9.0f, 8.0f).removeFromTop(18.0f);
    g.setColour(AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("CH-" + juce::String(idx + 1).paddedLeft('0', 2), topBar, juce::Justification::centredLeft);

    auto ledPill = topBar.removeFromRight(36.0f);
    g.setColour(enabled ? accentCol.withAlpha(0.18f) : AlchemyTheme::hairline());
    g.fillRoundedRectangle(ledPill, 4.0f);
    const float dotX = ledPill.getX() + 7.5f;
    const float dotY = ledPill.getCentreY();
    g.setColour(enabled ? accentCol : AlchemyTheme::textDim().withAlpha(0.55f));
    g.fillEllipse(dotX - 2.6f, dotY - 2.6f, 5.2f, 5.2f);
    g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
    g.drawText(enabled ? "ON" : "OFF", ledPill.withTrimmedLeft(10.0f), juce::Justification::centred);

    // Module Name
    g.setColour(enabled ? AlchemyTheme::textPrimary() : AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText(title, b.reduced(8.0f, 0.0f).withY(b.getY() + 33.0f).withHeight(18.0f), juce::Justification::centred);

    // Primary parameter readout + segmented bar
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
    g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
    g.drawText(readout, b.withY(b.getY() + 54.0f).withHeight(20.0f), juce::Justification::centred);

    auto barArea = b.reduced(14.0f, 0.0f).withY(b.getBottom() - 18.0f).withHeight(4.5f);
    g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.08f));
    g.fillRoundedRectangle(barArea, 2.0f);
    if (enabled && norm > 0.01f)
    {
        g.setColour(accentCol.withAlpha(0.88f));
        g.fillRoundedRectangle(barArea.withWidth(barArea.getWidth() * norm), 2.0f);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::mouseDown(const juce::MouseEvent& e)
{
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
    g.setColour(AlchemyTheme::lightMode ? juce::Colour(0xFAFFFFFF) : juce::Colour(0xFA12151E));
    g.fillRoundedRectangle(b, 8.0f);
    g.setColour(AlchemyTheme::auroraGold().withAlpha(0.70f));
    g.drawRoundedRectangle(b.reduced(0.5f), 8.0f, 1.1f);

    int y = 4;
    const int rowH = 34;

    for (size_t i = 0; i < matches.size(); ++i)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        if (hoveredRow == static_cast<int>(i))
        {
            g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.16f));
            g.fillRoundedRectangle(rowRect.toFloat(), 5.0f);
        }

        const auto& p = processor.presetManager.getPreset(matches[i]);
        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(p.artist + "  |  " + p.scrollName, rowRect.reduced(10, 0).withTrimmedRight(68), juce::Justification::centredLeft, true);

        g.setColour(AlchemyTheme::auroraViolet());
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(p.genre, rowRect.reduced(10, 0), juce::Justification::centredRight);

        y += rowH;
    }

    if (showConjureRow)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        g.setColour(AlchemyTheme::auroraGold().withAlpha(hoveredRow == static_cast<int>(matches.size()) ? 0.28f : 0.16f));
        g.fillRoundedRectangle(rowRect.toFloat(), 5.0f);
        g.setColour(AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("+ Conjure custom DNA for \"" + currentQuery + "\"", rowRect.reduced(10, 0), juce::Justification::centredLeft, true);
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
// PresetBrowserModal — VOXDNA Artist Vault Modal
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
    searchBox.setTextToShowWhenEmpty("Search 226+ artists, textures, ad-libs, doubles...", AlchemyTheme::textDim());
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
        processor.presetManager.saveUserPreset(customName, "Saved DNA", cur.category, processor.apvts);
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
        b.setColour(juce::TextButton::buttonColourId, on ? AlchemyTheme::auroraGold().withAlpha(0.24f) : AlchemyTheme::surfaceInset());
        b.setColour(juce::TextButton::textColourOffId, on ? AlchemyTheme::auroraGold() : AlchemyTheme::textMuted());
    };
    styleTab(tabAll, VocalCategory::All);
    styleTab(tabMain, VocalCategory::Main);
    styleTab(tabAdlib, VocalCategory::Adlib);
    styleTab(tabDouble, VocalCategory::Double);
    styleTab(tabUser, VocalCategory::User);

    closeBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceInset());
    closeBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());
    saveNewBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::auroraTeal().withAlpha(0.18f));
    saveNewBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal());
    searchBox.setTextToShowWhenEmpty("Search 226+ artists, textures, ad-libs, doubles...", AlchemyTheme::textDim());

    listBox.updateContent();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::paint(juce::Graphics& g)
{
    g.setColour(juce::Colours::black.withAlpha(AlchemyTheme::lightMode ? 0.38f : 0.72f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(560, 520).toFloat();
    g.setColour(AlchemyTheme::surfaceCard());
    g.fillRoundedRectangle(card, 12.0f);
    g.setColour(AlchemyTheme::auroraGold().withAlpha(0.55f));
    g.drawRoundedRectangle(card, 12.0f, 1.2f);

    // Top accent rail
    g.setColour(AlchemyTheme::auroraTeal());
    g.fillRoundedRectangle(card.getX() + 18.0f, card.getY() + 1.0f, 140.0f, 2.5f, 1.2f);

    g.setColour(AlchemyTheme::auroraGold());
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText("VOXDNA ARTIST VAULT  |  " + juce::String(static_cast<int>(filteredIndices.size())) + " PRESETS",
               card.reduced(22.0f, 16.0f).removeFromTop(20.0f), juce::Justification::centredLeft);
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre(560, 520).reduced(20);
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
        g.fillRoundedRectangle(r, 7.0f);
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
    auto pill = r.removeFromRight(92.0f).withSizeKeepingCentre(84.0f, 20.0f);
    g.fillRoundedRectangle(pill, 4.5f);
    g.setColour(badgeCol);
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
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
// Main Plugin Editor — 3-Zone VOXDNA Helix Console
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::PrateekVocalAlchemyAudioProcessorEditor(PrateekVocalAlchemyAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&lookAndFeel);
    setResizable(true, true);
    setResizeLimits(940, 590, 1520, 920);

    // ---- Top Console Bar Controls ----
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
    themeToggleBtn.setTooltip("Switch between Carbon Dark and Titanium Light studio theme");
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

    // ---- Left Wing Artist DNA Vault & Conjurer Controls ----
    addAndMakeVisible(prevPresetBtn);
    prevPresetBtn.onClick = [this]() { stepPreset(-1); };

    addAndMakeVisible(nextPresetBtn);
    nextPresetBtn.onClick = [this]() { stepPreset(1); };

    addAndMakeVisible(artistInput);
    artistInput.setIndents(10, 0);
    artistInput.setFont(juce::Font(juce::FontOptions(12.5f)));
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
    textureCycleBtn.setTooltip("Click to switch Vocal Texture (Tube, Tape, Arcane, Velvet Silk, Chrome Fuzz, Psych Grain)");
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
        sigilPulse = 0.8f;
        updatePresetDisplay();
    };

    // ---- Right Wing 2x3 Hardware LED-Collar Macro Console (TUNE #1 first!) ----
    struct MacroInfo { int iconIdx; const char* title; const char* id; int accentKind; };
    const std::array<MacroInfo, 6> mDefs {{
        { 5, "TUNE",      "macro_tune",      0 },
        { 0, "STYLE",     "macro_style",     1 },
        { 1, "INTENSITY", "macro_intensity", 2 },
        { 2, "AIR",       "macro_air",       0 },
        { 3, "BODY",      "macro_body",      4 },
        { 4, "SPACE",     "macro_space",     3 }
    }};
    for (int i = 0; i < 6; ++i)
    {
        macroColumns[static_cast<size_t>(i)] = std::make_unique<MacroColumn>(
            mDefs[static_cast<size_t>(i)].iconIdx, mDefs[static_cast<size_t>(i)].title,
            mDefs[static_cast<size_t>(i)].id, mDefs[static_cast<size_t>(i)].accentKind, audioProcessor.apvts);
        addAndMakeVisible(*macroColumns[static_cast<size_t>(i)]);
    }

    // ---- Rack Mode 12-Chamber 500-Series Matrix & Inspector ----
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

    // ---- Compact Studio Footer A/B Switch ----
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

    addChildComponent(cancelAnalyzeBtn);
    cancelAnalyzeBtn.setAlwaysOnTop(true);
    cancelAnalyzeBtn.onClick = [this]()
    {
        audioProcessor.cancelVoiceAnalysis();
        cancelAnalyzeBtn.setVisible(false);
        repaint();
    };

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

    setSize(1080, 650);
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

    analyzeBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFE0F2FE) : juce::Colour(0xFF0E2530));
    analyzeBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal());

    prevPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceInset());
    prevPresetBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());
    nextPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceInset());
    nextPresetBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::textPrimary());

    artistInput.setColour(juce::TextEditor::backgroundColourId, AlchemyTheme::surfaceInset());
    artistInput.setColour(juce::TextEditor::textColourId, AlchemyTheme::textPrimary());
    artistInput.setColour(juce::TextEditor::outlineColourId, AlchemyTheme::hairlineBright());
    artistInput.setColour(juce::TextEditor::focusedOutlineColourId, AlchemyTheme::auroraGold().withAlpha(0.90f));
    artistInput.setTextToShowWhenEmpty("Type artist (Future, Yaddi, Yeat...)", AlchemyTheme::textDim());

    conjureBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::auroraGold());
    conjureBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xFF0B0D12));

    openPresetsBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfaceInset());
    openPresetsBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal());

    textureCycleBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::lightMode ? juce::Colour(0xFFFFF4E0) : juce::Colour(0xFF231814));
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

    simpleModeBtn.setColour(juce::TextButton::buttonColourId, !isAdvancedMode ? AlchemyTheme::auroraGold() : AlchemyTheme::surfaceInset());
    simpleModeBtn.setColour(juce::TextButton::textColourOffId, !isAdvancedMode ? juce::Colour(0xFF0A0C10) : AlchemyTheme::textMuted());
    advModeBtn.setColour(juce::TextButton::buttonColourId, isAdvancedMode ? AlchemyTheme::auroraGold() : AlchemyTheme::surfaceInset());
    advModeBtn.setColour(juce::TextButton::textColourOffId, isAdvancedMode ? juce::Colour(0xFF0A0C10) : AlchemyTheme::textMuted());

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
        selectChamber(0);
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
    simpleModeBtn.setColour(juce::TextButton::buttonColourId, !adv ? AlchemyTheme::auroraGold() : AlchemyTheme::surfaceInset());
    simpleModeBtn.setColour(juce::TextButton::textColourOffId, !adv ? juce::Colour(0xFF0A0C10) : AlchemyTheme::textMuted());
    advModeBtn.setColour(juce::TextButton::buttonColourId, adv ? AlchemyTheme::auroraGold() : AlchemyTheme::surfaceInset());
    advModeBtn.setColour(juce::TextButton::textColourOffId, adv ? juce::Colour(0xFF0A0C10) : AlchemyTheme::textMuted());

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
    openPresetsBtn.setButtonText("VAULT (" + juce::String(audioProcessor.presetManager.getNumPresets()) + ")");
    static const char* kTexNames[6] = { "TUBE", "TAPE", "ARCANE", "VELVET SILK", "CHROME FUZZ", "PSYCH GRAIN" };
    const int texIdx = audioProcessor.apvts.getRawParameterValue("sat_mode")
        ? juce::jlimit(0, 5, static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("sat_mode")->load())))
        : 0;
    textureCycleBtn.setButtonText(juce::String("TEXTURE:  ") + kTexNames[texIdx] + "   [SWITCH]");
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

    const auto dryBg = bypassed ? AlchemyTheme::auroraCoral() : AlchemyTheme::surfaceInset();
    const auto dryTxt = bypassed ? juce::Colour(0xFF0A0C10) : AlchemyTheme::textMuted();

    dryVocalBtn.setToggleState(bypassed, juce::dontSendNotification);
    dryVocalBtn.setColour(juce::TextButton::buttonColourId, dryBg);
    dryVocalBtn.setColour(juce::TextButton::buttonOnColourId, dryBg);
    dryVocalBtn.setColour(juce::TextButton::textColourOffId, dryTxt);
    dryVocalBtn.setColour(juce::TextButton::textColourOnId, dryTxt);

    const auto wetBg = !bypassed ? AlchemyTheme::auroraTeal() : AlchemyTheme::surfaceInset();
    const auto wetTxt = !bypassed ? juce::Colour(0xFF061016) : AlchemyTheme::textDim();

    wetAlchemyBtn.setToggleState(!bypassed, juce::dontSendNotification);
    wetAlchemyBtn.setColour(juce::TextButton::buttonColourId, wetBg);
    wetAlchemyBtn.setColour(juce::TextButton::buttonOnColourId, wetBg);
    wetAlchemyBtn.setColour(juce::TextButton::textColourOffId, wetTxt);
    wetAlchemyBtn.setColour(juce::TextButton::textColourOnId, wetTxt);

    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::timerCallback()
{
    animPhase += 0.035f;
    sigilPulse *= 0.91f;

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

// =============================================================================
// Top Integrated Studio Console Header (Flush Hardware Chassis — NOT MUZE Pill!)
// =============================================================================
void PrateekVocalAlchemyAudioProcessorEditor::drawTopConsoleBar(juce::Graphics& g, juce::Rectangle<float> bar)
{
    // Flush machined carbon/titanium header plate
    juce::ColourGradient hdrGrad(AlchemyTheme::surfaceCardHi(), bar.getX(), bar.getY(),
                                 AlchemyTheme::surfacePill(), bar.getX(), bar.getBottom(), false);
    g.setGradientFill(hdrGrad);
    g.fillRect(bar);

    // Bottom crisp hairline + molten-amber / cyan signature rail
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawHorizontalLine(static_cast<int>(bar.getBottom() - 1.0f), bar.getX(), bar.getRight());
    {
        juce::ColourGradient rail(AlchemyTheme::auroraGold(), bar.getX(), bar.getBottom() - 2.0f,
                                  AlchemyTheme::auroraTeal(), bar.getX() + 310.0f, bar.getBottom() - 2.0f, false);
        g.setGradientFill(rail);
        g.fillRect(bar.getX(), bar.getBottom() - 2.0f, 310.0f, 2.0f);
    }

    // ---- HERO BRAND PLAQUE: "Prateek  [oneclick]  VOXDNA" ----
    const float cy = bar.getCentreY();
    auto badge = juce::Rectangle<float>(bar.getX() + 14.0f, bar.getY() + 8.0f, 276.0f, bar.getHeight() - 16.0f);

    {
        juce::ColourGradient plaqueGrad(juce::Colour(0xFF141822), badge.getX(), badge.getY(),
                                        juce::Colour(0xFF1B1520), badge.getRight(), badge.getBottom(), false);
        g.setGradientFill(plaqueGrad);
        g.fillRoundedRectangle(badge, 7.0f);

        juce::ColourGradient borderGrad(juce::Colour(0xFFFFB020), badge.getX(), badge.getY(),
                                        juce::Colour(0xFF00E5FF), badge.getRight(), badge.getBottom(), false);
        g.setGradientFill(borderGrad);
        g.drawRoundedRectangle(badge.reduced(0.5f), 7.0f, 1.4f);
    }

    // Illuminated DNA Helix Mini-Emblem inside brand plaque
    const float ex = badge.getX() + 18.0f;
    {
        juce::Path s1, s2;
        for (int i = 0; i <= 12; ++i)
        {
            const float u = static_cast<float>(i) / 12.0f;
            const float yy = cy - 10.0f + u * 20.0f;
            const float dx = std::sin(u * 4.2f + animPhase * 0.8f) * 5.2f;
            if (i == 0) { s1.startNewSubPath(ex + dx, yy); s2.startNewSubPath(ex - dx, yy); }
            else        { s1.lineTo(ex + dx, yy);          s2.lineTo(ex - dx, yy); }
        }
        g.setColour(juce::Colour(0xFF00E5FF));
        g.strokePath(s1, juce::PathStrokeType(1.6f));
        g.setColour(juce::Colour(0xFFFFB020));
        g.strokePath(s2, juce::PathStrokeType(1.6f));
    }

    // 1) "Prateek"
    const float tx = badge.getX() + 33.0f;
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    g.setColour(juce::Colour(0xFFF8FAFC));
    g.drawText("Prateek", static_cast<int>(tx), static_cast<int>(badge.getY()), 62, static_cast<int>(badge.getHeight()), juce::Justification::centredLeft);

    // 2) "oneclick" — Molten Amber Hardware Tag
    auto ocTag = juce::Rectangle<float>(tx + 61.0f, cy - 10.0f, 66.0f, 20.0f);
    {
        juce::ColourGradient ocGrad(juce::Colour(0xFFFFC145), ocTag.getX(), ocTag.getY(),
                                    juce::Colour(0xFFFF921C), ocTag.getRight(), ocTag.getBottom(), false);
        g.setGradientFill(ocGrad);
        g.fillRoundedRectangle(ocTag, 4.5f);
        g.setColour(juce::Colour(0xFF0A0C10));
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("oneclick", ocTag, juce::Justification::centred);
    }

    // 3) "VOXDNA" — Extra-Bold Metallic Cyan -> White -> Gold Vector Path with Glow!
    {
        const float vx = ocTag.getRight() + 7.0f;
        const juce::Font voxFont(juce::FontOptions(21.0f, juce::Font::bold));
        juce::GlyphArrangement ga;
        ga.addLineOfText(voxFont, "VOXDNA", vx, cy + 7.2f);
        juce::Path voxPath;
        ga.createPath(voxPath);

        g.setColour(juce::Colour(0x5000E5FF));
        g.strokePath(voxPath, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        auto voxBounds = voxPath.getBounds();
        juce::ColourGradient voxGrad(juce::Colour(0xFF00E5FF), voxBounds.getX(), voxBounds.getY(),
                                     juce::Colour(0xFFFFB020), voxBounds.getRight(), voxBounds.getBottom(), false);
        voxGrad.addColour(0.45, juce::Colours::white);
        g.setGradientFill(voxGrad);
        g.fillPath(voxPath);

        auto uBar = juce::Rectangle<float>(voxBounds.getX(), voxBounds.getBottom() + 1.8f, voxBounds.getWidth(), 1.8f);
        juce::ColourGradient uGrad(juce::Colour(0xFF00E5FF), uBar.getX(), uBar.getY(),
                                   juce::Colour(0xFFFF3B8D), uBar.getRight(), uBar.getY(), false);
        g.setGradientFill(uGrad);
        g.fillRoundedRectangle(uBar, 0.9f);
    }

    // ---- Dual-Bar Studio IN / OUT Stereo Meter (centered cleanly between badge and Key controls) ----
    const float meterLeft = badge.getRight() + 16.0f;
    const float meterRight = static_cast<float>(keyRootBox.getX()) - 16.0f;
    const float availW = meterRight - meterLeft;
    if (availW >= 68.0f)
    {
        const float meterW = std::min(156.0f, availW);
        const float mx = meterLeft + (availW - meterW) * 0.5f;
        const float inLvl  = juce::jlimit(0.0f, 1.0f, audioProcessor.getInputLevel() * 1.45f);
        const float outLvl = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() * 1.45f);

        auto drawMeterRow = [&](const char* lbl, float lvl, float yPos)
        {
            g.setColour(AlchemyTheme::textDim());
            g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
            g.drawText(lbl, static_cast<int>(mx), static_cast<int>(yPos - 1.0f), 22, 10, juce::Justification::centredLeft);

            const float bx = mx + 24.0f;
            const float bw = meterW - 24.0f;
            constexpr int segs = 18;
            const float gap = bw / static_cast<float>(segs);
            for (int i = 0; i < segs; ++i)
            {
                const float frac = static_cast<float>(i + 1) / static_cast<float>(segs);
                const bool lit = (lvl >= frac * 0.85f);
                auto sc = AlchemyTheme::lightMode ? juce::Colour(0x1E0F172A) : juce::Colours::white.withAlpha(0.10f);
                if (lit)
                    sc = (i >= 15) ? AlchemyTheme::auroraViolet() : ((i >= 11) ? AlchemyTheme::auroraGold() : AlchemyTheme::auroraTeal());
                g.setColour(sc);
                g.fillRoundedRectangle(bx + static_cast<float>(i) * gap, yPos, std::max(2.2f, gap * 0.62f), 7.5f, 1.2f);
            }
        };

        drawMeterRow("IN",  inLvl,  cy - 9.5f);
        drawMeterRow("OUT", outLvl, cy + 2.0f);
    }

    // Theme Toggle square-bevel hardware button
    {
        auto tb = themeToggleBtn.getBounds().toFloat();
        g.setColour(AlchemyTheme::surfaceInset());
        g.fillRoundedRectangle(tb, 6.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(tb.reduced(0.5f), 6.0f, 1.0f);

        const float tcx = tb.getCentreX();
        const float tcy = tb.getCentreY();
        if (!AlchemyTheme::lightMode)
        {
            g.setColour(AlchemyTheme::auroraGold());
            g.fillEllipse(tcx - 3.2f, tcy - 3.2f, 6.4f, 6.4f);
            for (int k = 0; k < 8; ++k)
            {
                const float a = static_cast<float>(k) * (juce::MathConstants<float>::twoPi / 8.0f);
                g.drawLine(tcx + std::cos(a) * 4.8f, tcy + std::sin(a) * 4.8f,
                           tcx + std::cos(a) * 7.0f, tcy + std::sin(a) * 7.0f, 1.2f);
            }
        }
        else
        {
            g.setColour(AlchemyTheme::auroraViolet());
            juce::Path moon;
            moon.addCentredArc(tcx, tcy, 5.5f, 5.5f, 0.0f, 0.6f, 5.4f, true);
            g.strokePath(moon, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Master LED Power Switch
    auto pb = powerToggleBtn.getBounds().toFloat();
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    g.setColour(active ? AlchemyTheme::auroraMint().withAlpha(0.24f) : AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(pb, 6.0f);
    g.setColour(active ? AlchemyTheme::auroraMint() : AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(pb.reduced(0.5f), 6.0f, 1.2f);
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.setColour(active ? AlchemyTheme::auroraMint() : AlchemyTheme::textDim());
    g.drawText(active ? "PWR" : "OFF", pb, juce::Justification::centred);
}

// =============================================================================
// Center-Middle Module: Live Auto-Tune Pitch-Lock Monitor
// =============================================================================
void PrateekVocalAlchemyAudioProcessorEditor::drawLivePitchModule(juce::Graphics& g, juce::Rectangle<float> area, bool active)
{
    g.setColour(AlchemyTheme::surfaceCard());
    g.fillRoundedRectangle(area, 10.0f);
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(area, 10.0f, 1.0f);

    const bool tuneOn = active && audioProcessor.apvts.getRawParameterValue("tune_on")
        && audioProcessor.apvts.getRawParameterValue("tune_on")->load() > 0.5f;
    const float macroTune = audioProcessor.apvts.getRawParameterValue("macro_tune")
        ? audioProcessor.apvts.getRawParameterValue("macro_tune")->load() : 50.0f;
    const float hz = audioProcessor.getDetectedPitchHz();
    const float conf = audioProcessor.getPitchConfidence();
    const float cents = audioProcessor.getCorrectionCents();
    const bool singing = tuneOn && (hz > 60.0f) && (conf > 0.35f);

    // Top 2px Cyan indicator bar
    g.setColour(singing ? AlchemyTheme::auroraTeal() : (tuneOn ? AlchemyTheme::auroraTeal().withAlpha(0.45f) : AlchemyTheme::hairline()));
    g.fillRoundedRectangle(area.getX() + 12.0f, area.getY() + 1.0f, area.getWidth() - 24.0f, 2.0f, 1.0f);

    auto inner = area.reduced(12.0f, 8.0f);
    auto leftBox = inner.removeFromLeft(116.0f);

    // Target Note Display Box (hardware tuner screen)
    g.setColour(AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(leftBox, 7.0f);
    g.setColour(singing ? AlchemyTheme::auroraTeal().withAlpha(0.60f) : AlchemyTheme::hairline());
    g.drawRoundedRectangle(leftBox, 7.0f, 1.0f);

    const juce::String keyLabel = keyRootBox.getText() + " " + keyScaleBox.getText();
    if (singing)
    {
        const int tgtMidi = static_cast<int>(std::round(audioProcessor.getTargetMidi()));
        const juce::String tgtNote = juce::MidiMessage::getMidiNoteName(tgtMidi, true, true, 4);
        g.setColour(AlchemyTheme::auroraTeal());
        g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
        g.drawText(tgtNote, leftBox.removeFromTop(42.0f), juce::Justification::centred);
        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(juce::String(static_cast<int>(std::round(hz))) + " Hz  |  LOCK", leftBox, juce::Justification::centred);
    }
    else
    {
        g.setColour(tuneOn ? AlchemyTheme::textPrimary() : AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
        g.drawText(keyLabel, leftBox.removeFromTop(40.0f), juce::Justification::centred);
        g.setColour(tuneOn ? AlchemyTheme::auroraTeal() : AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
        g.drawText(tuneOn ? ("TUNE " + juce::String(static_cast<int>(std::round(macroTune))) + "%") : "BYPASSED", leftBox, juce::Justification::centred);
    }

    inner.removeFromLeft(12.0f);

    // Right side: Title + Precision Center-Zero Cents Meter + Status line
    auto hdr = inner.removeFromTop(18.0f);
    g.setColour(AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("STAGE 01  |  PERIOD-LOCKED AUTO-TUNE", hdr, juce::Justification::centredLeft);

    const juce::String sign = (cents >= 0.0f) ? "+" : "";
    g.setColour(singing ? AlchemyTheme::auroraTeal() : AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText(singing ? (sign + juce::String(static_cast<int>(std::round(cents))) + "c") : "READY", hdr, juce::Justification::centredRight);

    inner.removeFromTop(6.0f);
    auto gauge = inner.removeFromTop(14.0f);
    g.setColour(AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(gauge, 4.0f);

    // Scale tick marks (-50c, -25c, 0c, +25c, +50c)
    const float midX = gauge.getCentreX();
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawVerticalLine(static_cast<int>(midX), gauge.getY() - 2.0f, gauge.getBottom() + 2.0f);

    if (singing)
    {
        const float normC = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
        const float bw = std::abs(normC) * (gauge.getWidth() * 0.48f);
        const float bx = (normC >= 0.0f) ? midX : (midX - bw);
        g.setColour(AlchemyTheme::auroraTeal());
        g.fillRoundedRectangle(bx, gauge.getY() + 2.0f, std::max(4.0f, bw), gauge.getHeight() - 4.0f, 3.0f);
    }

    inner.removeFromTop(6.0f);
    g.setColour(AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(9.5f)));
    g.drawText(singing
                   ? ("Confidence: " + juce::String(static_cast<int>(conf * 100.0f)) + "%   |   Zero-Comb Consonant Bypass Active")
                   : ("Key " + keyLabel + "   |   Zero-Comb PSOLA + ZCR Consonant Guard"),
               inner, juce::Justification::centredLeft, true);
}

// =============================================================================
// Center-Bottom Module: Live Vocal EQ Curve + Dynamics GR Meters (Right in Main View!)
// =============================================================================
void PrateekVocalAlchemyAudioProcessorEditor::drawLiveEQAndGRModule(juce::Graphics& g, juce::Rectangle<float> area, bool active)
{
    g.setColour(AlchemyTheme::surfaceCard());
    g.fillRoundedRectangle(area, 10.0f);
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawRoundedRectangle(area, 10.0f, 1.0f);

    auto inner = area.reduced(12.0f, 9.0f);

    // Header
    auto hdr = inner.removeFromTop(16.0f);
    g.setColour(AlchemyTheme::textDim());
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("LIVE VOCAL EQ CURVE  (40 Hz - 18 kHz)", hdr, juce::Justification::centredLeft);
    g.setColour(active ? AlchemyTheme::auroraGold() : AlchemyTheme::textDim());
    g.drawText("NEVE + MAAG SILK", hdr, juce::Justification::centredRight);

    inner.removeFromTop(5.0f);

    // Live EQ Curve Scope
    auto grRow = inner.removeFromBottom(44.0f);
    inner.removeFromBottom(8.0f);
    auto eqArea = inner;

    g.setColour(AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(eqArea, 7.0f);
    g.setColour(AlchemyTheme::hairline());
    g.drawRoundedRectangle(eqArea, 7.0f, 1.0f);

    auto plot = eqArea.reduced(8.0f, 6.0f);
    const float midY = plot.getCentreY();
    g.setColour(AlchemyTheme::hairline());
    g.drawHorizontalLine(static_cast<int>(midY), plot.getX(), plot.getRight());

    const float gridFreqs[4] = { 100.0f, 500.0f, 2000.0f, 10000.0f };
    const char* gridLabels[4] = { "100", "500", "2k", "10k" };
    g.setFont(juce::Font(juce::FontOptions(8.5f)));
    for (int k = 0; k < 4; ++k)
    {
        const float u = std::log(gridFreqs[k] / 40.0f) / std::log(18000.0f / 40.0f);
        const float gx = plot.getX() + u * plot.getWidth();
        g.setColour(AlchemyTheme::hairline());
        g.drawVerticalLine(static_cast<int>(gx), plot.getY(), plot.getBottom() - 10.0f);
        g.setColour(AlchemyTheme::textDim());
        g.drawText(gridLabels[k], static_cast<int>(gx - 12.0f), static_cast<int>(plot.getBottom() - 10.0f), 24, 10, juce::Justification::centred);
    }

    const auto curveCol = active ? AlchemyTheme::auroraTeal() : AlchemyTheme::textDim();
    juce::Path curve, fillArea;
    constexpr int pts = 84;
    for (int i = 0; i <= pts; ++i)
    {
        const float u = static_cast<float>(i) / static_cast<float>(pts);
        const float freq = 40.0f * std::pow(18000.0f / 40.0f, u);
        const float db = juce::jlimit(-10.0f, 10.0f, audioProcessor.getEQCurveMagnitudeDb(freq));
        const float x = plot.getX() + u * plot.getWidth();
        const float y = midY - (db / 10.0f) * (plot.getHeight() * 0.38f);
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
    fillArea.lineTo(plot.getRight(), midY);
    fillArea.closeSubPath();

    juce::ColourGradient fillGrad(curveCol.withAlpha(0.24f), plot.getCentreX(), plot.getY(),
                                  curveCol.withAlpha(0.02f), plot.getCentreX(), plot.getBottom(), false);
    g.setGradientFill(fillGrad);
    g.fillPath(fillArea);
    g.setColour(curveCol);
    g.strokePath(curve, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Dual Dynamics Reduction Strip (1176+LA-2A GR | Dynamic De-Esser GR)
    auto drawMiniGr = [&](juce::Rectangle<float> box, const char* title, float grDb, juce::Colour col)
    {
        g.setColour(AlchemyTheme::surfaceInset());
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(AlchemyTheme::hairline());
        g.drawRoundedRectangle(box, 6.0f, 1.0f);

        auto r = box.reduced(8.0f, 5.0f);
        auto top = r.removeFromTop(14.0f);
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(8.5f, juce::Font::bold)));
        g.drawText(title, top, juce::Justification::centredLeft);

        g.setColour(col);
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("-" + juce::String(grDb, 1) + " dB", top, juce::Justification::centredRight);

        r.removeFromTop(5.0f);
        auto bar = r.removeFromTop(7.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(bar, 3.5f);
        const float frac = juce::jlimit(0.0f, 1.0f, grDb / 14.0f);
        if (frac > 0.01f)
        {
            g.setColour(col);
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * frac), 3.5f);
        }
    };

    const float halfW = (grRow.getWidth() - 10.0f) * 0.5f;
    drawMiniGr(grRow.removeFromLeft(halfW), "1176 + LA-2A GR", audioProcessor.getCompGainReductionDb(), AlchemyTheme::auroraGold());
    grRow.removeFromLeft(10.0f);
    drawMiniGr(grRow, "DYN DE-ESS / SILK", audioProcessor.getDeEssGainReductionDb(), AlchemyTheme::auroraViolet());
}

// =============================================================================
// LAB MODE — Completely Original 3-Zone VOXDNA Biotech Studio Console
// =============================================================================
void PrateekVocalAlchemyAudioProcessorEditor::drawLabWorkspace(juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    const float intensity = audioProcessor.apvts.getRawParameterValue("macro_intensity")
        ? audioProcessor.apvts.getRawParameterValue("macro_intensity")->load() * 0.01f : 0.65f;
    const float audioEnergy = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() * 1.35f + sigilPulse * 0.45f);
    const float pitchNorm = juce::jlimit(-1.0f, 1.0f, audioProcessor.getCorrectionCents() / 50.0f);

    const float gap = 12.0f;
    const float leftW = std::clamp(area.getWidth() * 0.29f, 276.0f, 324.0f);
    const float rightW = std::clamp(area.getWidth() * 0.30f, 286.0f, 336.0f);

    auto leftCol   = area.removeFromLeft(leftW);
    area.removeFromLeft(gap);
    auto rightCol  = area.removeFromRight(rightW);
    area.removeFromRight(gap);
    auto centerCol = area;

    // -------------------------------------------------------------------------
    // 1. LEFT WING: Artist DNA Identity Card + Conjurer + Live Signal Strand
    // -------------------------------------------------------------------------
    {
        const auto& preset = audioProcessor.presetManager.getCurrentPreset();

        // Card 1: Active Artist DNA Identity Plaque
        auto artistCard = leftCol.removeFromTop(154.0f);
        g.setColour(AlchemyTheme::surfaceCard());
        g.fillRoundedRectangle(artistCard, 10.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(artistCard, 10.0f, 1.0f);

        // Signature left vertical neon DNA bar on Artist Card
        {
            juce::ColourGradient vBar(AlchemyTheme::auroraGold(), artistCard.getX(), artistCard.getY() + 10.0f,
                                      AlchemyTheme::auroraTeal(), artistCard.getX(), artistCard.getBottom() - 10.0f, false);
            g.setGradientFill(vBar);
            g.fillRoundedRectangle(artistCard.getX() + 1.5f, artistCard.getY() + 12.0f, 3.2f, artistCard.getHeight() - 24.0f, 1.6f);
        }

        auto aIn = artistCard.reduced(14.0f, 10.0f);
        auto aTop = aIn.removeFromTop(24.0f);
        g.setColour(AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("VOCAL DNA PROFILE", aTop.withWidth(135.0f), juce::Justification::centredLeft);

        aIn.removeFromTop(6.0f);
        g.setColour(active ? AlchemyTheme::textPrimary() : AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(25.0f, juce::Font::bold)));
        g.drawText(preset.artist, aIn.removeFromTop(32.0f), juce::Justification::centredLeft, true);

        aIn.removeFromTop(4.0f);
        auto metaRow = aIn.removeFromTop(22.0f);
        g.setColour(AlchemyTheme::auroraTeal());
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(preset.scrollName, metaRow.withTrimmedRight(74.0f), juce::Justification::centredLeft, true);

        auto genrePill = metaRow.removeFromRight(68.0f).reduced(0.0f, 1.0f);
        g.setColour(AlchemyTheme::auroraViolet().withAlpha(0.18f));
        g.fillRoundedRectangle(genrePill, 4.5f);
        g.setColour(AlchemyTheme::auroraViolet());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(preset.genre, genrePill, juce::Justification::centred, true);

        aIn.removeFromTop(6.0f);
        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawFittedText(preset.tagline, aIn.toNearestInt(), juce::Justification::topLeft, 2);

        leftCol.removeFromTop(10.0f);

        // Card 2: Type-Any-Artist Conjurer
        auto conjCard = leftCol.removeFromTop(90.0f);
        g.setColour(AlchemyTheme::surfaceCard());
        g.fillRoundedRectangle(conjCard, 10.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(conjCard, 10.0f, 1.0f);

        auto cIn = conjCard.reduced(12.0f, 9.0f);
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("TYPE ANY ARTIST  |  INSTANT DNA CONJURER", cIn.removeFromTop(15.0f), juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f)));
        g.drawText("Future | Yaddi | Yeat | Weeknd | Drake | Arijit | Any name",
                   conjCard.reduced(12.0f, 7.0f).removeFromBottom(14.0f), juce::Justification::centredLeft, true);

        leftCol.removeFromTop(10.0f);

        // Card 3: Live Vocal Signal Strand + 1-Click Texture Switcher
        auto strandCard = leftCol;
        g.setColour(AlchemyTheme::surfaceCard());
        g.fillRoundedRectangle(strandCard, 10.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(strandCard, 10.0f, 1.0f);

        auto sIn = strandCard.reduced(12.0f, 10.0f);
        auto sHdr = sIn.removeFromTop(18.0f);
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("LIVE SIGNAL STRAND", sHdr, juce::Justification::centredLeft);
        g.setColour(AlchemyTheme::auroraTeal());
        g.drawText("AUTO-TUNE #1", sHdr, juce::Justification::centredRight);

        sIn.removeFromTop(6.0f);
        sIn.removeFromBottom(46.0f); // Reserved for textureCycleBtn at bottom of card

        struct StageMini { const char* num; const char* name; const char* enId; const char* valId; int acc; };
        static constexpr std::array<StageMini, 6> kStages {{
            { "01", "AUTO-TUNE",    "tune_on",  "macro_tune",      0 },
            { "02", "STUDIO EQ",    "eq_on",    "macro_air",       0 },
            { "03", "3-STAGE COMP", "comp_on",  "comp_amount",     2 },
            { "04", "DYN DE-ESS",   "deess_on", "deess_amount",    1 },
            { "05", "ADAA TEXTURE", "sat_on",   "sat_drive",       4 },
            { "06", "PLATE SPACE",  "rev_on",   "macro_space",     3 }
        }};

        const float rowH = sIn.getHeight() / 6.0f;
        for (int i = 0; i < 6; ++i)
        {
            auto r = sIn.removeFromTop(rowH).reduced(0.0f, 2.0f);
            const auto& st = kStages[static_cast<size_t>(i)];
            const bool en = active && audioProcessor.apvts.getRawParameterValue(st.enId)
                && audioProcessor.apvts.getRawParameterValue(st.enId)->load() > 0.5f;
            float norm = 0.0f;
            if (auto* param = audioProcessor.apvts.getParameter(st.valId))
                norm = juce::jlimit(0.0f, 1.0f, param->getValue());
            const auto col = en ? getAccentColour(st.acc) : AlchemyTheme::textDim();

            g.setColour(AlchemyTheme::surfaceInset());
            g.fillRoundedRectangle(r, 5.0f);

            // Status LED dot
            g.setColour(col);
            g.fillEllipse(r.getX() + 7.0f, r.getCentreY() - 2.6f, 5.2f, 5.2f);

            g.setColour(en ? AlchemyTheme::textPrimary() : AlchemyTheme::textDim());
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawText(juce::String(st.num) + " " + st.name, r.withTrimmedLeft(18.0f).withWidth(118.0f), juce::Justification::centredLeft);

            // Mini meter bar
            auto mBar = juce::Rectangle<float>(r.getX() + 138.0f, r.getCentreY() - 2.5f, std::max(24.0f, r.getWidth() - 180.0f), 5.0f);
            g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.08f));
            g.fillRoundedRectangle(mBar, 2.5f);
            if (en && norm > 0.01f)
            {
                g.setColour(col);
                g.fillRoundedRectangle(mBar.withWidth(mBar.getWidth() * norm), 2.5f);
            }

            g.setColour(en ? col : AlchemyTheme::textDim());
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawText(en ? (juce::String(static_cast<int>(std::round(norm * 100.0f))) + "%") : "OFF",
                       r.withTrimmedRight(8.0f).removeFromRight(34.0f), juce::Justification::centredRight);
        }
    }

    // -------------------------------------------------------------------------
    // 2. CENTER STAGE: Live 3D Vocal DNA Double-Helix + Pitch Lock + Live EQ/GR
    // -------------------------------------------------------------------------
    {
        // Panel A: 3D Animated Vocal DNA Double-Helix Scope
        auto helixBox = centerCol.removeFromTop(214.0f);
        AlchemyTheme::drawVocalDNAHelix(g, helixBox, animPhase, intensity, audioEnergy, pitchNorm, active);

        // Micro telemetry overlays inside scope corners
        g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.88f));
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("VOXDNA HELIX ENGINE", helixBox.reduced(12.0f, 8.0f).removeFromTop(14.0f), juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::textDim());
        g.drawText(active ? "LIVE BIO-VOCAL SYNTHESIS" : "SIGNAL BYPASSED",
                   helixBox.reduced(12.0f, 8.0f).removeFromTop(14.0f), juce::Justification::centredRight);

        // Analyze result banner toast inside top of helix scope if recently completed
        if (showAnalyzeBanner && audioProcessor.getLastAnalyzeSummary().isNotEmpty())
        {
            auto toast = helixBox.reduced(14.0f, 0.0f).withHeight(24.0f).withY(helixBox.getBottom() - 32.0f);
            g.setColour(AlchemyTheme::auroraMint().withAlpha(0.20f));
            g.fillRoundedRectangle(toast, 6.0f);
            g.setColour(AlchemyTheme::auroraMint().withAlpha(0.75f));
            g.drawRoundedRectangle(toast, 6.0f, 1.0f);
            g.setColour(AlchemyTheme::textPrimary());
            g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
            g.drawText("* " + audioProcessor.getLastAnalyzeSummary(), toast, juce::Justification::centred, true);
        }

        centerCol.removeFromTop(10.0f);

        // Panel B: Live Auto-Tune Pitch Lock Telemetry
        auto pitchBox = centerCol.removeFromTop(90.0f);
        drawLivePitchModule(g, pitchBox, active);

        centerCol.removeFromTop(10.0f);

        // Panel C: Live Vocal EQ Curve & Dynamics Reduction Meters
        drawLiveEQAndGRModule(g, centerCol, active);
    }

    // -------------------------------------------------------------------------
    // 3. RIGHT WING: 2x3 Hardware LED-Collar Macro Matrix Frame
    // -------------------------------------------------------------------------
    {
        g.setColour(AlchemyTheme::surfacePill());
        g.fillRoundedRectangle(rightCol, 10.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(rightCol, 10.0f, 1.0f);

        auto mHdr = rightCol.reduced(12.0f, 9.0f).removeFromTop(16.0f);
        g.setColour(AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("MACRO CONSOLE  (2x3)", mHdr, juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("DRAG | WHEEL | 2x RESET", mHdr, juce::Justification::centredRight);
    }
}

// =============================================================================
// Bottom Slim Hardware Status & A/B Footer Strip (Distinct from MUZE!)
// =============================================================================
void PrateekVocalAlchemyAudioProcessorEditor::drawBottomFooterBar(juce::Graphics& g, juce::Rectangle<float> bar)
{
    g.setColour(AlchemyTheme::surfacePill());
    g.fillRect(bar);
    g.setColour(AlchemyTheme::hairlineBright());
    g.drawHorizontalLine(static_cast<int>(bar.getY()), bar.getX(), bar.getRight());

    const int nextIdx = (audioProcessor.presetManager.getCurrentPresetIndex() + 1) % std::max(1, audioProcessor.presetManager.getNumPresets());
    const auto& nextPreset = audioProcessor.presetManager.getPreset(nextIdx);

    static const char* kTexNames[6] = { "TUBE", "TAPE", "ARCANE", "VELVET SILK", "CHROME FUZZ", "PSYCH GRAIN" };
    const int texIdx = audioProcessor.apvts.getRawParameterValue("sat_mode")
        ? juce::jlimit(0, 5, static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("sat_mode")->load())))
        : 0;
    const int tunePct = audioProcessor.apvts.getRawParameterValue("macro_tune")
        ? static_cast<int>(std::round(audioProcessor.apvts.getRawParameterValue("macro_tune")->load())) : 65;

    auto tickerArea = bar.withTrimmedLeft(238.0f).withTrimmedRight(195.0f);
    g.setColour(AlchemyTheme::textMuted());
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("TUNE " + juce::String(tunePct) + "%   |   " + juce::String(kTexNames[texIdx])
               + "   |   1176+LA-2A   |   LEXICON PLATE   |   NEXT: " + nextPreset.artist,
               tickerArea, juce::Justification::centred, true);

    auto verArea = bar.removeFromRight(186.0f).reduced(14.0f, 0.0f);
    g.setColour(AlchemyTheme::auroraGold());
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("v1.6.0  |  STUDIO MASTER", verArea, juce::Justification::centredRight);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAdvancedVisualizer(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(AlchemyTheme::surfaceInset());
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour(AlchemyTheme::hairline());
    g.drawRoundedRectangle(area, 8.0f, 1.0f);

    const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
    const auto specCol = getAccentColour(spec.accentKind);
    auto inner = area.reduced(12.0f, 8.0f);

    if (selectedChamber == 2)
    {
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText("LIVE VOCAL EQ CURVE  (40 Hz - 18 kHz)", inner.removeFromTop(14.0f), juce::Justification::centredLeft);

        const float midY = inner.getCentreY();
        g.setColour(AlchemyTheme::hairline());
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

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

        juce::Path curve, fillArea;
        const int pts = 84;
        for (int i = 0; i <= pts; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(pts);
            const float freq = 40.0f * std::pow(18000.0f / 40.0f, u);
            const float db = juce::jlimit(-12.0f, 12.0f, audioProcessor.getEQCurveMagnitudeDb(freq));
            const float x = inner.getX() + u * inner.getWidth();
            const float y = midY - (db / 12.0f) * (inner.getHeight() * 0.40f);
            if (i == 0) { curve.startNewSubPath(x, y); fillArea.startNewSubPath(x, midY); fillArea.lineTo(x, y); }
            else        { curve.lineTo(x, y);          fillArea.lineTo(x, y); }
        }
        fillArea.lineTo(inner.getRight(), midY);
        fillArea.closeSubPath();

        juce::ColourGradient fillGrad(specCol.withAlpha(0.24f), inner.getCentreX(), inner.getY(),
                                      specCol.withAlpha(0.02f), inner.getCentreX(), inner.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillArea);
        g.setColour(specCol);
        g.strokePath(curve, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (selectedChamber == 3 || selectedChamber == 4)
    {
        const bool isComp = (selectedChamber == 3);
        const float gr = isComp ? audioProcessor.getCompGainReductionDb() : audioProcessor.getDeEssGainReductionDb();
        g.setColour(AlchemyTheme::textDim());
        g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
        g.drawText(isComp ? "3-STAGE FET+OPTO GAIN REDUCTION" : "DYNAMIC PEAKING SIBILANCE GR", inner.removeFromTop(15.0f), juce::Justification::centredLeft);

        auto bar = inner.withSizeKeepingCentre(inner.getWidth(), 14.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(bar, 4.0f);
        const float frac = juce::jlimit(0.0f, 1.0f, gr / 14.0f);
        g.setColour(specCol);
        g.fillRoundedRectangle(bar.withX(bar.getRight() - bar.getWidth() * frac).withWidth(bar.getWidth() * frac), 4.0f);

        g.setColour(specCol);
        g.setFont(juce::Font(juce::FontOptions(14.0f, juce::Font::bold)));
        g.drawText("-" + juce::String(gr, 1) + " dB", inner.removeFromBottom(20.0f), juce::Justification::centredRight);
    }
    else if (selectedChamber == 0)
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

        g.setColour(locked ? AlchemyTheme::auroraTeal() : AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
        g.drawText(noteTxt, inner.removeFromTop(24.0f), juce::Justification::centred);

        auto gauge = inner.removeFromTop(14.0f).withSizeKeepingCentre(inner.getWidth() - 12.0f, 8.0f);
        g.setColour(AlchemyTheme::lightMode ? juce::Colour(0x180F172A) : juce::Colours::white.withAlpha(0.10f));
        g.fillRoundedRectangle(gauge, 3.0f);
        const float midX = gauge.getCentreX();
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawVerticalLine(static_cast<int>(midX), gauge.getY() - 3.0f, gauge.getBottom() + 3.0f);

        if (locked)
        {
            const float normC = juce::jlimit(-1.0f, 1.0f, cents / 50.0f);
            const float bw = std::abs(normC) * (gauge.getWidth() * 0.48f);
            const float bx = (normC >= 0.0f) ? midX : (midX - bw);
            g.setColour(AlchemyTheme::auroraTeal());
            g.fillRoundedRectangle(bx, gauge.getY(), std::max(3.0f, bw), gauge.getHeight(), 3.0f);
        }

        g.setColour(AlchemyTheme::textMuted());
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("Shift: " + juce::String(static_cast<int>(std::round(cents))) + " cents   |   Lock: " + juce::String(static_cast<int>(conf * 100.0f)) + "%",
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
        g.drawText("Soft-Knee Limiter GR: -" + juce::String(limGr, 1) + " dB\nStudio Master Zero-Noise DSP Engine",
                   inner, juce::Justification::centredLeft, true);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAnalyzeModalOverlay(juce::Graphics& g)
{
    if (!audioProcessor.isAnalyzing()) return;

    g.setColour(juce::Colours::black.withAlpha(0.66f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(360, 175).toFloat();
    g.setColour(AlchemyTheme::surfaceCard());
    g.fillRoundedRectangle(card, 10.0f);
    g.setColour(AlchemyTheme::auroraTeal().withAlpha(0.70f));
    g.drawRoundedRectangle(card, 10.0f, 1.2f);

    const float prog = audioProcessor.getAnalyzeProgress();
    g.setColour(AlchemyTheme::auroraGold());
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    g.drawText("V O X D N A   A U T O - A N A L Y Z E", card.reduced(20.0f, 16.0f).removeFromTop(18.0f), juce::Justification::centred);

    g.setColour(AlchemyTheme::textPrimary());
    g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
    const juce::String status = (prog < 0.45f) ? "Play your vocal to analyze..." : "Calibrating key, mud, air & de-ess...";
    g.drawText(status, card.reduced(20.0f, 44.0f).removeFromTop(24.0f), juce::Justification::centred);

    auto bar = card.withSizeKeepingCentre(280.0f, 7.0f).withY(card.getCentreY() + 2.0f);
    g.setColour(AlchemyTheme::hairline());
    g.fillRoundedRectangle(bar, 3.5f);
    g.setColour(AlchemyTheme::auroraTeal());
    g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.05f, 1.0f, prog)), 3.5f);
}

void PrateekVocalAlchemyAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // 1. Machined Carbon-Slate (or Titanium Lab) Studio Chassis Background
    juce::ColourGradient bg(AlchemyTheme::bgTop(), b.getCentreX(), 0.0f,
                            AlchemyTheme::bgBottom(), b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Subtle precision micro-dot hardware chassis texture
    g.setColour(AlchemyTheme::hairline().withAlpha(AlchemyTheme::lightMode ? 0.25f : 0.20f));
    for (float y = 72.0f; y < b.getBottom() - 52.0f; y += 26.0f)
        for (float x = 24.0f; x < b.getRight() - 24.0f; x += 26.0f)
            g.fillRect(x, y, 1.2f, 1.2f);

    // 2. Integrated Full-Width Top Studio Console Header
    drawTopConsoleBar(g, juce::Rectangle<float>(0.0f, 0.0f, b.getWidth(), 56.0f));

    // 3. Bottom Slim Studio Status & A/B Footer Bar
    drawBottomFooterBar(g, juce::Rectangle<float>(0.0f, b.getHeight() - 46.0f, b.getWidth(), 46.0f));

    if (!isAdvancedMode)
    {
        // 4a. LAB MODE — Original 3-Zone VOXDNA Biotech Studio Console
        auto workArea = juce::Rectangle<float>(16.0f, 66.0f, b.getWidth() - 32.0f, b.getHeight() - 122.0f);
        drawLabWorkspace(g, workArea);
    }
    else
    {
        // 4b. RACK MODE — 500-Series 12-Chamber Modular Hardware Rack
        const auto& preset = audioProcessor.presetManager.getCurrentPreset();
        g.setColour(AlchemyTheme::textPrimary());
        g.setFont(juce::Font(juce::FontOptions(14.5f, juce::Font::bold)));
        g.drawText(preset.artist + "   |   " + preset.scrollName, 20, 66, 440, 24, juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::auroraGold());
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText("12-SLOT 500-SERIES VOCAL RACK   (Click slot to inspect  |  Click ON/OFF to bypass)",
                   static_cast<int>(b.getWidth()) - 560, 68, 540, 20, juce::Justification::centredRight);

        // Signal patch lines between adjacent rack slots
        for (int row = 0; row < 2; ++row)
        {
            for (int col = 0; col < 5; ++col)
            {
                const int i = row * 6 + col;
                if (chamberCards[static_cast<size_t>(i)] && chamberCards[static_cast<size_t>(i + 1)])
                {
                    auto r1 = chamberCards[static_cast<size_t>(i)]->getBounds().toFloat();
                    auto r2 = chamberCards[static_cast<size_t>(i + 1)]->getBounds().toFloat();
                    g.setColour(AlchemyTheme::auroraGold().withAlpha(0.42f));
                    g.drawLine(r1.getRight(), r1.getCentreY(), r2.getX(), r2.getCentreY(), 1.6f);
                }
            }
        }

        // Lower Precision Inspector Deck
        auto inspRect = juce::Rectangle<float>(16.0f, b.getHeight() - 256.0f, b.getWidth() - 32.0f, 198.0f);
        g.setColour(AlchemyTheme::surfaceCard());
        g.fillRoundedRectangle(inspRect, 10.0f);
        g.setColour(AlchemyTheme::hairlineBright());
        g.drawRoundedRectangle(inspRect, 10.0f, 1.0f);

        const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
        const auto specCol = getAccentColour(spec.accentKind);
        g.setColour(specCol);
        g.fillRoundedRectangle(inspRect.getX() + 14.0f, inspRect.getY() + 1.0f, 140.0f, 2.4f, 1.2f);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText("CH-" + juce::String(selectedChamber + 1).paddedLeft('0', 2) + "   " + juce::String(spec.name) + "  MODULE",
                   inspRect.reduced(16.0f, 10.0f).removeFromTop(20.0f), juce::Justification::centredLeft);

        auto vizRect = inspRect.reduced(14.0f, 14.0f).removeFromRight(inspRect.getWidth() * 0.35f).withTrimmedBottom(44.0f);
        drawAdvancedVisualizer(g, vizRect);
    }

    drawAnalyzeModalOverlay(g);
}

void PrateekVocalAlchemyAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    const int w = bounds.getWidth();
    const int h = bounds.getHeight();

    // ---- Top Console Header Controls ----
    const int barY = 14;
    const int barH = 28;
    int rx = w - 16;

    powerToggleBtn.setBounds(rx - 40, barY + 2, 40, 24); rx -= 48;
    themeToggleBtn.setBounds(rx - 28, barY,     28, 28); rx -= 38;
    advModeBtn.setBounds    (rx - 58, barY,     58, barH); rx -= 60;
    simpleModeBtn.setBounds (rx - 52, barY,     52, barH); rx -= 62;
    analyzeBtn.setBounds    (rx - 84, barY,     84, barH); rx -= 92;
    vocalModeBox.setBounds  (rx - 84, barY,     84, barH); rx -= 90;
    keyScaleBox.setBounds   (rx - 66, barY,     66, barH); rx -= 70;
    keyRootBox.setBounds    (rx - 60, barY,     60, barH);

    // ---- Bottom Slim Footer A/B Switch ----
    const int footY = h - 37;
    dryVocalBtn.setBounds(16, footY, 98, 28);
    wetAlchemyBtn.setBounds(118, footY, 112, 28);

    if (!isAdvancedMode)
    {
        const int workTop = 66;
        const int workH   = h - 122;
        const int workW   = w - 32;
        const int leftW   = std::clamp(static_cast<int>(workW * 0.29f), 276, 324);
        const int rightW  = std::clamp(static_cast<int>(workW * 0.30f), 286, 336);
        const int leftX   = 16;
        const int rightX  = w - 16 - rightW;

        // Left Wing Card 1 inline preset navigation (top-right inside Artist Card!)
        const int navY = workTop + 10;
        const int cardRight = leftX + leftW - 12;
        openPresetsBtn.setBounds(cardRight - 86, navY, 86, 24);
        nextPresetBtn.setBounds (cardRight - 86 - 30, navY, 26, 24);
        prevPresetBtn.setBounds (cardRight - 86 - 60, navY, 26, 24);

        // Left Wing Card 2 Artist Conjurer input + button
        const int conjY = workTop + 154 + 10 + 28;
        const int conjInnerW = leftW - 24;
        const int conjBtnW = 78;
        artistInput.setBounds(leftX + 12, conjY, conjInnerW - conjBtnW - 6, 34);
        conjureBtn.setBounds(leftX + 12 + conjInnerW - conjBtnW, conjY, conjBtnW, 34);

        if (artistSuggestPopup)
            artistSuggestPopup->setBounds(leftX + 12, conjY + 37, conjInnerW, artistSuggestPopup->getHeight());

        // Left Wing Card 3 bottom 1-click Texture cycle button
        const int strandBottom = workTop + workH;
        textureCycleBtn.setBounds(leftX + 12, strandBottom - 46, leftW - 24, 34);

        // Right Wing 2x3 Hardware LED-Collar Macro Console Grid
        const int gridX = rightX + 8;
        const int gridY = workTop + 30;
        const int gridW = rightW - 16;
        const int gridH = workH - 38;
        const int cellW = gridW / 2;
        const int cellH = gridH / 3;

        for (int i = 0; i < 6; ++i)
        {
            const int col = i % 2;
            const int row = i / 2;
            if (macroColumns[static_cast<size_t>(i)])
                macroColumns[static_cast<size_t>(i)]->setBounds(
                    gridX + col * cellW,
                    gridY + row * cellH,
                    cellW, cellH);
        }
    }
    else
    {
        // Rack Mode 12-Chamber 2x6 500-Series Grid
        const int gridTop = 94;
        const int gridH = std::max(180, h - 366);
        const int rowH = (gridH - 12) / 2;
        const int gapX = 10;
        const int cardW = (w - 32 - gapX * 5) / 6;

        for (int r = 0; r < 2; ++r)
        {
            for (int c = 0; c < 6; ++c)
            {
                const int idx = r * 6 + c;
                if (chamberCards[static_cast<size_t>(idx)])
                    chamberCards[static_cast<size_t>(idx)]->setBounds(
                        16 + c * (cardW + gapX),
                        gridTop + r * (rowH + 12),
                        cardW, rowH);
            }
        }

        // Lower Precision Inspector Deck
        auto insp = juce::Rectangle<int>(32, h - 218, w - 64, 146);
        auto rightPane = insp.removeFromRight(static_cast<int>((w - 32) * 0.35f));
        insp.removeFromRight(18);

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

        const int optY = insp.getY() + 106;
        inspChoiceLabel.setBounds(insp.getX(), optY + 2, 68, 22);
        inspChoiceBox.setBounds(insp.getX() + 70, optY, 136, 24);
        inspToggleBtn.setBounds(insp.getX() + 220, optY, 124, 24);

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
