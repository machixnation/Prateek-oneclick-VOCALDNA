#include "PluginEditor.h"
#include <cmath>

namespace
{
struct ChamberSpec
{
    const char* name;
    const char* enableId;
    const char* primaryId;
    juce::Colour color;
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
        { "FOUNDATION",   "found_on",  "found_hpf",   AlchemyTheme::auroraTeal,
          { { "found_hpf", "Low Cut (Hz)" }, { "found_gate", "Noise Gate (dB)" }, { "found_clean", "Mud Clean" } } },
        { "AUTO-TUNE",    "tune_on",   "tune_speed",  AlchemyTheme::auroraViolet,
          { { "tune_speed", "Retune Speed" }, { "tune_humanize", "Humanize" }, { "tune_formant", "Formant Tilt" } } },
        { "VOCAL EQ",     "eq_on",     "eq_air",      AlchemyTheme::auroraTeal,
          { { "eq_body", "Body 210Hz (dB)" }, { "eq_mud", "Mud 370Hz (dB)" }, { "eq_presence", "Presence 3.3k (dB)" }, { "eq_air", "Celestial Air (dB)" } } },
        { "COMPRESSOR",   "comp_on",   "comp_amount", AlchemyTheme::auroraGold,
          { { "comp_amount", "Glue Amount" }, { "comp_ratio", "Ratio" }, { "comp_release", "Release (ms)" }, { "comp_mix", "Parallel Mix" } } },
        { "DE-ESSER",     "deess_on",  "deess_amount",AlchemyTheme::silverLight,
          { { "deess_amount", "Sibilance Cut" }, { "deess_freq", "Focus Band (Hz)" } } },
        { "SATURATION",   "sat_on",    "sat_drive",   AlchemyTheme::auroraCoral,
          { { "sat_drive", "Drive" }, { "sat_warmth", "Warmth" } },
          "sat_mode", "Voicing" },
        { "DOUBLER",      "dbl_on",    "dbl_mix",     AlchemyTheme::auroraMint,
          { { "dbl_mix", "Double Mix" }, { "dbl_detune", "Detune Cents" }, { "dbl_width", "Stereo Spread" } } },
        { "HARMONY",      "harm_on",   "harm_mix",    AlchemyTheme::auroraViolet,
          { { "harm_mix", "Harmony Mix" } },
          "harm_mode", "Interval" },
        { "AD-LIB FX",    "adlib_on",  "adlib_radio", AlchemyTheme::auroraGold,
          { { "adlib_radio", "Radio / Phone" }, { "adlib_pan_depth", "Auto-Pan Depth" }, { "adlib_pan_rate", "Orbit Rate (Hz)" } } },
        { "CHORUS",       "chorus_on", "chorus_mix",  AlchemyTheme::auroraTeal,
          { { "chorus_mix", "Dimension Mix" }, { "chorus_depth", "Mod Depth" } } },
        { "THROW DELAY",  "delay_on",  "delay_mix",   AlchemyTheme::auroraViolet,
          { { "delay_mix", "Delay Mix" }, { "delay_fb", "Feedback" }, { "delay_duck", "Vocal Ducking" } },
          "delay_div", "Sync", "delay_pingpong", "Ping-Pong" },
        { "ASTRAL REVERB","rev_on",    "rev_mix",     AlchemyTheme::auroraMint,
          { { "rev_mix", "Reverb Mix" }, { "rev_decay", "Decay Tail" }, { "rev_predelay", "Pre-Delay (ms)" }, { "rev_shimmer", "Celestial Shimmer" } } }
    }};
    return kSpecs;
}
} // namespace

// =============================================================================
// MacroColumn — Minimalist MUZE-style Drag-to-Scrub Hairline Column
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::MacroColumn(
    int iconIdx, const juce::String& title, const juce::String& paramId,
    juce::Colour accent, juce::AudioProcessorValueTreeState& state)
    : iconIndex(iconIdx), labelText(title), paramID(paramId), accentColour(accent), apvts(state)
{
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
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
        repaint();
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::MacroColumn::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    if (isMouseOver())
    {
        g.setColour(juce::Colours::white.withAlpha(0.035f));
        g.fillRoundedRectangle(b.reduced(3.0f), 8.0f);
    }

    const auto col = powerOn ? accentColour : AlchemyTheme::silverDim;
    const float val = getValue();

    // Top minimalist 1.5px glowing icon
    auto iconArea = b.removeFromTop(30.0f).withSizeKeepingCentre(24.0f, 24.0f);
    AlchemyTheme::drawMacroIcon(g, iconIndex, iconArea, col);

    // Tracked uppercase label
    g.setColour(AlchemyTheme::silverMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(labelText, b.removeFromTop(18.0f), juce::Justification::centred);

    // Bold tabular percentage
    g.setColour(powerOn ? AlchemyTheme::silverLight : AlchemyTheme::silverDim);
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText(juce::String(static_cast<int>(std::round(val))) + "%", b.removeFromTop(24.0f), juce::Justification::centred);

    // Subtle thin progress micro-bar at bottom of cell
    auto barArea = b.withSizeKeepingCentre(std::min(56.0f, b.getWidth() - 24.0f), 2.5f);
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillRoundedRectangle(barArea, 1.5f);
    g.setColour(col.withAlpha(0.85f));
    g.fillRoundedRectangle(barArea.withWidth(barArea.getWidth() * (val * 0.01f)), 1.5f);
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
// ChamberNodeCard — Clean MUZE-style Advanced Signal Chain Node
// =============================================================================
PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::ChamberNodeCard(
    int index, const juce::String& name, const juce::String& enableParamId,
    const juce::String& primaryParamId, juce::Colour accent,
    juce::AudioProcessorValueTreeState& state, std::function<void(int)> onSelect)
    : idx(index), title(name), enableID(enableParamId), primaryID(primaryParamId),
      accentCol(accent), apvts(state), selectCallback(std::move(onSelect))
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    const bool enabled = (apvts.getRawParameterValue(enableID) && apvts.getRawParameterValue(enableID)->load() > 0.5f);

    // Card surface
    g.setColour(enabled ? AlchemyTheme::surfaceCard.brighter(selected ? 0.08f : 0.0f)
                        : AlchemyTheme::surfaceCard.withAlpha(0.42f));
    g.fillRoundedRectangle(b, 12.0f);

    // Border highlight
    if (selected)
        g.setColour(AlchemyTheme::auroraGold.withAlpha(0.75f));
    else if (enabled)
        g.setColour(accentCol.withAlpha(0.32f));
    else
        g.setColour(AlchemyTheme::hairline);
    g.drawRoundedRectangle(b, 12.0f, selected ? 1.4f : 1.0f);

    // Top row: step index + glowing bypass dot
    g.setColour(AlchemyTheme::silverDim);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText(juce::String(idx + 1).paddedLeft('0', 2), b.reduced(10.0f, 6.0f), juce::Justification::topLeft);

    const float dotX = b.getRight() - 16.0f;
    const float dotY = b.getY() + 11.0f;
    if (enabled)
    {
        g.setColour(accentCol.withAlpha(0.28f));
        g.fillEllipse(dotX - 6.0f, dotY - 6.0f, 12.0f, 12.0f);
        g.setColour(accentCol);
    }
    else
    {
        g.setColour(AlchemyTheme::silverDim.withAlpha(0.45f));
    }
    g.fillEllipse(dotX - 3.5f, dotY - 3.5f, 7.0f, 7.0f);

    // Module Title
    g.setColour(enabled ? AlchemyTheme::silverLight : AlchemyTheme::silverDim);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText(title, b.reduced(6.0f, 0.0f).withTrimmedTop(22.0f).removeFromTop(18.0f), juce::Justification::centred);

    // Primary value readout
    juce::String readout = enabled ? "ON" : "OFF";
    if (enabled)
    {
        if (auto* param = apvts.getParameter(primaryID))
        {
            const float norm = param->getValue();
            readout = juce::String(static_cast<int>(std::round(norm * 100.0f))) + "%";
        }
    }
    g.setColour(enabled ? accentCol : AlchemyTheme::silverDim.withAlpha(0.55f));
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    g.drawText(readout, b.withTrimmedTop(42.0f).removeFromTop(18.0f), juce::Justification::centred);
}

void PrateekVocalAlchemyAudioProcessorEditor::ChamberNodeCard::mouseDown(const juce::MouseEvent& e)
{
    // Click on top-right power dot toggles bypass
    if (e.x >= getWidth() - 28 && e.y <= 26)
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
    g.setColour(juce::Colour(0xF50F1320));
    g.fillRoundedRectangle(b, 14.0f);
    g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.45f));
    g.drawRoundedRectangle(b.reduced(0.5f), 14.0f, 1.0f);

    int y = 4;
    const int rowH = 34;

    for (size_t i = 0; i < matches.size(); ++i)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        if (hoveredRow == static_cast<int>(i))
        {
            g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.14f));
            g.fillRoundedRectangle(rowRect.toFloat(), 8.0f);
        }

        const auto& p = processor.presetManager.getPreset(matches[i]);
        g.setColour(AlchemyTheme::silverLight);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(p.artist + "   |   " + p.scrollName, rowRect.reduced(10, 0).withTrimmedRight(72), juce::Justification::centredLeft, true);

        g.setColour(AlchemyTheme::auroraViolet);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(p.genre, rowRect.reduced(10, 0), juce::Justification::centredRight);

        y += rowH;
    }

    if (showConjureRow)
    {
        auto rowRect = juce::Rectangle<int>(4, y, getWidth() - 8, rowH);
        g.setColour(AlchemyTheme::auroraGold.withAlpha(hoveredRow == static_cast<int>(matches.size()) ? 0.24f : 0.14f));
        g.fillRoundedRectangle(rowRect.toFloat(), 8.0f);
        g.setColour(AlchemyTheme::auroraGold);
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
    searchBox.setTextToShowWhenEmpty("Search 160+ artists, ad-libs, doubles...", AlchemyTheme::silverDim);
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
    listBox.setRowHeight(40);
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
        b.setColour(juce::TextButton::buttonColourId, on ? AlchemyTheme::auroraTeal.withAlpha(0.24f) : AlchemyTheme::surfacePill);
        b.setColour(juce::TextButton::textColourOffId, on ? AlchemyTheme::auroraTeal : AlchemyTheme::silverMuted);
    };
    styleTab(tabAll, VocalCategory::All);
    styleTab(tabMain, VocalCategory::Main);
    styleTab(tabAdlib, VocalCategory::Adlib);
    styleTab(tabDouble, VocalCategory::Double);
    styleTab(tabUser, VocalCategory::User);

    listBox.updateContent();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::paint(juce::Graphics& g)
{
    // Dim backdrop
    g.setColour(juce::Colours::black.withAlpha(0.62f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(500, 500).toFloat();
    g.setColour(juce::Colour(0xFF0F131E));
    g.fillRoundedRectangle(card, 20.0f);
    g.setColour(AlchemyTheme::hairlineBright);
    g.drawRoundedRectangle(card, 20.0f, 1.2f);

    g.setColour(AlchemyTheme::silverMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("PRESETS  (" + juce::String(static_cast<int>(filteredIndices.size())) + ")",
               card.reduced(22.0f, 16.0f).removeFromTop(20.0f), juce::Justification::centredLeft);
}

void PrateekVocalAlchemyAudioProcessorEditor::PresetBrowserModal::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre(500, 500).reduced(20);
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
        g.setColour(isCurrent ? AlchemyTheme::auroraTeal.withAlpha(0.16f) : juce::Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(r, 9.0f);
    }

    g.setColour(isCurrent ? AlchemyTheme::auroraGold : AlchemyTheme::silverLight);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(p.artist + "   |   " + p.scrollName, r.reduced(12.0f, 2.0f).removeFromTop(18.0f).withTrimmedRight(110.0f), juce::Justification::centredLeft, true);

    g.setColour(AlchemyTheme::silverDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(p.tagline, r.reduced(12.0f, 2.0f).withTrimmedTop(17.0f).withTrimmedRight(110.0f), juce::Justification::centredLeft, true);

    // Category + Genre pill
    const juce::String badge = (p.category == VocalCategory::Adlib ? "AD-LIB"
                             : (p.category == VocalCategory::Double ? "DOUBLE" : p.genre));
    const auto badgeCol = (p.category == VocalCategory::Adlib) ? AlchemyTheme::auroraGold
                        : (p.category == VocalCategory::Double ? AlchemyTheme::auroraMint : AlchemyTheme::auroraViolet);
    g.setColour(badgeCol.withAlpha(0.18f));
    auto pill = r.removeFromRight(92.0f).withSizeKeepingCentre(82.0f, 20.0f);
    g.fillRoundedRectangle(pill, 10.0f);
    g.setColour(badgeCol);
    g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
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

    // Seed ambient obsidian stardust specks
    juce::Random rng(42);
    for (auto& s : stars)
    {
        s.x = rng.nextFloat();
        s.y = rng.nextFloat();
        s.speed = 0.0005f + rng.nextFloat() * 0.0012f;
        s.radius = 0.7f + rng.nextFloat() * 1.3f;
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
    analyzeBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1A2030));
    analyzeBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraTeal);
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
    prevPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfacePill);
    prevPresetBtn.onClick = [this]() { stepPreset(-1); };

    addAndMakeVisible(nextPresetBtn);
    nextPresetBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfacePill);
    nextPresetBtn.onClick = [this]() { stepPreset(1); };

    addAndMakeVisible(artistInput);
    artistInput.setIndents(14, 0);
    artistInput.setTextToShowWhenEmpty("Type artist name (Weeknd, Travis, SZA, Arijit...)", AlchemyTheme::silverDim);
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
    conjureBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::auroraTeal.withAlpha(0.22f));
    conjureBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::auroraGold);
    conjureBtn.onClick = [this]() { triggerArtistConjure(); };

    addAndMakeVisible(openPresetsBtn);
    openPresetsBtn.setColour(juce::TextButton::buttonColourId, AlchemyTheme::surfacePill);
    openPresetsBtn.setColour(juce::TextButton::textColourOffId, AlchemyTheme::silverLight);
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

    // 6 Hairline Runic Macro Columns
    struct MacroInfo { const char* title; const char* id; juce::Colour col; };
    const std::array<MacroInfo, 6> mDefs {{
        { "STYLE",     "macro_style",     AlchemyTheme::auroraViolet },
        { "INTENSITY", "macro_intensity", AlchemyTheme::auroraGold },
        { "AIR",       "macro_air",       AlchemyTheme::auroraTeal },
        { "BODY",      "macro_body",      AlchemyTheme::silverLight },
        { "SPACE",     "macro_space",     AlchemyTheme::auroraMint },
        { "TUNE",      "macro_tune",      AlchemyTheme::auroraViolet }
    }};
    for (int i = 0; i < 6; ++i)
    {
        macroColumns[static_cast<size_t>(i)] = std::make_unique<MacroColumn>(
            i, mDefs[static_cast<size_t>(i)].title, mDefs[static_cast<size_t>(i)].id,
            mDefs[static_cast<size_t>(i)].col, audioProcessor.apvts);
        addAndMakeVisible(*macroColumns[static_cast<size_t>(i)]);
    }

    // ---- Advanced Mode 12-Chamber Matrix & Inspector ----
    const auto& specs = getChamberSpecs();
    for (int i = 0; i < 12; ++i)
    {
        chamberCards[static_cast<size_t>(i)] = std::make_unique<ChamberNodeCard>(
            i, specs[static_cast<size_t>(i)].name, specs[static_cast<size_t>(i)].enableId,
            specs[static_cast<size_t>(i)].primaryId, specs[static_cast<size_t>(i)].color,
            audioProcessor.apvts, [this](int idx) { selectChamber(idx); });
        addChildComponent(*chamberCards[static_cast<size_t>(i)]);
    }

    for (int i = 0; i < 4; ++i)
    {
        auto& sl = inspSliders[static_cast<size_t>(i)];
        sl.setSliderStyle(juce::Slider::LinearHorizontal);
        sl.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 20);
        sl.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        sl.setColour(juce::Slider::textBoxTextColourId, AlchemyTheme::silverLight);
        addChildComponent(sl);

        auto& lb = inspLabels[static_cast<size_t>(i)];
        lb.setColour(juce::Label::textColourId, AlchemyTheme::silverMuted);
        lb.setFont(juce::Font(juce::FontOptions(11.5f)));
        addChildComponent(lb);
    }

    addChildComponent(inspChoiceBox);
    addChildComponent(inspChoiceLabel);
    inspChoiceLabel.setColour(juce::Label::textColourId, AlchemyTheme::silverMuted);
    inspChoiceLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    addChildComponent(inspToggleBtn);
    inspToggleBtn.setColour(juce::ToggleButton::textColourId, AlchemyTheme::silverLight);

    // Global Output / Stereo Width in Advanced Mode
    outGainSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    outGainSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    outGainSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    outGainLabel.setText("OUTPUT dB", juce::dontSendNotification);
    outGainLabel.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    outGainLabel.setColour(juce::Label::textColourId, AlchemyTheme::silverMuted);
    addChildComponent(outGainSlider);
    addChildComponent(outGainLabel);
    outGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts, "output_gain", outGainSlider);

    widthSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    widthSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
    widthSlider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    widthLabel.setText("WIDTH", juce::dontSendNotification);
    widthLabel.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    widthLabel.setColour(juce::Label::textColourId, AlchemyTheme::silverMuted);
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
    setAdvancedMode(false);
    selectChamber(2);
    updatePresetDisplay();
    syncBypassButtons();
    startTimerHz(30);
}

PrateekVocalAlchemyAudioProcessorEditor::~PrateekVocalAlchemyAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void PrateekVocalAlchemyAudioProcessorEditor::setPreviewView(int viewIdx)
{
    if (viewIdx == 1)
    {
        if (presetBrowserModal) presetBrowserModal->setVisible(false);
        setAdvancedMode(true);
        selectChamber(2); // VOCAL EQ with live curve
    }
    else if (viewIdx == 2)
    {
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
    simpleModeBtn.setColour(juce::TextButton::buttonColourId, !adv ? AlchemyTheme::silverLight : juce::Colours::transparentBlack);
    simpleModeBtn.setColour(juce::TextButton::textColourOffId, !adv ? AlchemyTheme::bgObsidian : AlchemyTheme::silverMuted);
    advModeBtn.setColour(juce::TextButton::buttonColourId, adv ? AlchemyTheme::silverLight : juce::Colours::transparentBlack);
    advModeBtn.setColour(juce::TextButton::textColourOffId, adv ? AlchemyTheme::bgObsidian : AlchemyTheme::silverMuted);

    prevPresetBtn.setVisible(!adv);
    nextPresetBtn.setVisible(!adv);
    artistInput.setVisible(!adv);
    conjureBtn.setVisible(!adv);
    openPresetsBtn.setVisible(!adv);
    if (artistSuggestPopup && adv)
        artistSuggestPopup->setVisible(false);

    for (auto& mc : macroColumns)
        mc->setVisible(!adv);

    for (auto& card : chamberCards)
        card->setVisible(adv);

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
        chamberCards[static_cast<size_t>(i)]->setSelected(i == selectedChamber);
    if (isAdvancedMode)
        rebuildInspectorControls();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::rebuildInspectorControls()
{
    const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];

    // Reset attachments before rebinding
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
            sl.setColour(juce::Slider::trackColourId, spec.color);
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
    for (auto& mc : macroColumns) mc->repaint();
    for (auto& c : chamberCards) c->repaint();
    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::syncBypassButtons()
{
    const bool bypassed = audioProcessor.apvts.getRawParameterValue("bypass")
        && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f;

    for (auto& mc : macroColumns)
        mc->setPowerActive(!bypassed);

    dryVocalBtn.setToggleState(bypassed, juce::dontSendNotification);
    dryVocalBtn.setColour(juce::TextButton::buttonColourId, bypassed ? juce::Colour(0xFF202534) : AlchemyTheme::surfacePill.withAlpha(0.7f));
    dryVocalBtn.setColour(juce::TextButton::textColourOffId, bypassed ? juce::Colours::white : AlchemyTheme::silverMuted);

    wetAlchemyBtn.setToggleState(!bypassed, juce::dontSendNotification);
    wetAlchemyBtn.setColour(juce::TextButton::buttonColourId, !bypassed ? juce::Colour(0xFF132229) : AlchemyTheme::surfacePill.withAlpha(0.55f));
    wetAlchemyBtn.setColour(juce::TextButton::textColourOffId, !bypassed ? AlchemyTheme::auroraTeal : AlchemyTheme::silverDim);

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

    // Track Auto-Analyze completion toast
    const bool analyzing = audioProcessor.isAnalyzing();
    if (cancelAnalyzeBtn.isVisible() && !analyzing)
    {
        cancelAnalyzeBtn.setVisible(false);
        showAnalyzeBanner = true;
        bannerTimerTicks = 150; // ~5 seconds
        updatePresetDisplay();
    }
    if (bannerTimerTicks > 0 && --bannerTimerTicks == 0)
        showAnalyzeBanner = false;

    for (auto& mc : macroColumns)
        if (mc->isVisible()) mc->repaint();
    for (auto& c : chamberCards)
        if (c->isVisible()) c->repaint();

    repaint();
}

void PrateekVocalAlchemyAudioProcessorEditor::mouseDown(const juce::MouseEvent& e)
{
    if (artistSuggestPopup && artistSuggestPopup->isVisible() && !artistSuggestPopup->getBounds().contains(e.getPosition()))
        artistSuggestPopup->setVisible(false);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawTopPillBar(juce::Graphics& g, juce::Rectangle<float> bar)
{
    // Floating frosted-glass pill bar
    g.setColour(AlchemyTheme::surfacePill.withAlpha(0.92f));
    g.fillRoundedRectangle(bar, bar.getHeight() * 0.5f);
    g.setColour(AlchemyTheme::hairlineBright);
    g.drawRoundedRectangle(bar, bar.getHeight() * 0.5f, 1.0f);

    // Left sigil crest + VOCAL ALCHEMY wordmark
    const float cx = bar.getX() + 22.0f;
    const float cy = bar.getCentreY();
    g.setColour(AlchemyTheme::auroraTeal);
    g.drawEllipse(cx - 8.5f, cy - 8.5f, 17.0f, 17.0f, 1.2f);
    juce::Path tri;
    tri.startNewSubPath(cx, cy - 6.0f);
    tri.lineTo(cx + 5.5f, cy + 4.5f);
    tri.lineTo(cx - 5.5f, cy + 4.5f);
    tri.closeSubPath();
    g.setColour(AlchemyTheme::auroraGold);
    g.strokePath(tri, juce::PathStrokeType(1.2f));
    g.setColour(AlchemyTheme::auroraViolet);
    g.fillEllipse(cx - 1.8f, cy - 0.5f, 3.6f, 3.6f);

    g.setColour(AlchemyTheme::silverLight);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("Prateek oneclick VOCALDNA", static_cast<int>(bar.getX() + 36.0f), static_cast<int>(bar.getY()), 205, static_cast<int>(bar.getHeight()), juce::Justification::centredLeft);

    // 18-Segment Fine MUZE-style Horizontal Level Meter
    const float meterX = bar.getX() + 240.0f;
    const float meterW = std::max(68.0f, bar.getWidth() * 0.12f);
    const float level = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() * 1.35f);
    const int numSegs = 18;
    const float segGap = meterW / static_cast<float>(numSegs);
    for (int i = 0; i < numSegs; ++i)
    {
        const float frac = static_cast<float>(i + 1) / static_cast<float>(numSegs);
        const bool lit = (level >= frac * 0.85f);
        auto segCol = juce::Colours::white.withAlpha(0.12f);
        if (lit)
            segCol = (i >= 14) ? AlchemyTheme::auroraGold : ((i >= 9) ? AlchemyTheme::auroraViolet : AlchemyTheme::auroraTeal);

        g.setColour(segCol);
        g.fillRoundedRectangle(meterX + static_cast<float>(i) * segGap, cy - 6.5f, std::max(2.0f, segGap * 0.45f), 13.0f, 1.0f);
    }

    // Power Toggle Switch visual overlay over powerToggleBtn
    auto pb = powerToggleBtn.getBounds().toFloat();
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    g.setColour(active ? AlchemyTheme::auroraMint : juce::Colour(0xFF2B3242));
    g.fillRoundedRectangle(pb, pb.getHeight() * 0.5f);
    const float thumbD = pb.getHeight() - 4.0f;
    const float thumbX = active ? (pb.getRight() - thumbD - 2.0f) : (pb.getX() + 2.0f);
    g.setColour(juce::Colours::white);
    g.fillEllipse(thumbX, pb.getY() + 2.0f, thumbD, thumbD);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawSimpleCenterpiece(juce::Graphics& g, juce::Rectangle<float> area)
{
    const bool active = !(audioProcessor.apvts.getRawParameterValue("bypass") && audioProcessor.apvts.getRawParameterValue("bypass")->load() > 0.5f);
    const float intensity = audioProcessor.apvts.getRawParameterValue("macro_intensity")
        ? audioProcessor.apvts.getRawParameterValue("macro_intensity")->load() * 0.01f : 0.65f;
    const float audioEnergy = juce::jlimit(0.0f, 1.0f, audioProcessor.getOutputLevel() + sigilPulse * 0.5f);

    // Refined Whisper-Thin Glowing Astral Sigil centered cleanly behind typography
    const float sigilR = std::min(area.getWidth() * 0.24f, area.getHeight() * 0.47f);
    AlchemyTheme::drawAstralSigil(g, { area.getCentreX(), area.getCentreY() - 8.0f }, sigilR, animPhase, intensity, audioEnergy, active);

    const auto& preset = audioProcessor.presetManager.getCurrentPreset();
    const int nextIdx = (audioProcessor.presetManager.getCurrentPresetIndex() + 1) % std::max(1, audioProcessor.presetManager.getNumPresets());
    const auto& nextPreset = audioProcessor.presetManager.getPreset(nextIdx);

    // Tracked micro-label: INSPIRED BY
    g.setColour(AlchemyTheme::silverMuted);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText("I N S P I R E D   B Y", area.withHeight(20.0f).withY(area.getCentreY() - 96.0f), juce::Justification::centred);

    // GIANT Bold Uppercase Artist Name (MUZE centerpiece signature!)
    g.setColour(active ? juce::Colours::white : AlchemyTheme::silverMuted);
    g.setFont(juce::Font(juce::FontOptions(44.0f, juce::Font::bold)));
    g.drawText(preset.artist, area.reduced(90.0f, 0.0f).withHeight(52.0f).withY(area.getCentreY() - 74.0f), juce::Justification::centred, true);

    // Mystical Scroll Subtitle + Genre Tag
    g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.88f));
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.drawText(preset.scrollName + "   |   " + preset.genre + "   |   " + preset.tagline,
               area.reduced(80.0f, 0.0f).withHeight(20.0f).withY(area.getCentreY() - 18.0f), juce::Justification::centred, true);

    // Analyze Result Summary Toast (if recently analyzed)
    if (showAnalyzeBanner && audioProcessor.getLastAnalyzeSummary().isNotEmpty())
    {
        auto toast = area.withSizeKeepingCentre(470.0f, 24.0f).withY(area.getY() + 6.0f);
        g.setColour(AlchemyTheme::auroraMint.withAlpha(0.16f));
        g.fillRoundedRectangle(toast, 12.0f);
        g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.55f));
        g.drawRoundedRectangle(toast, 12.0f, 1.0f);
        g.setColour(AlchemyTheme::silverLight);
        g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        g.drawText("*  " + audioProcessor.getLastAnalyzeSummary(), toast, juce::Justification::centred, true);
    }

    // Bottom Next-Preset Hint
    g.setColour(AlchemyTheme::silverDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("TAP  >  FOR  " + nextPreset.artist + "    |    OR TYPE ANY ARTIST NAME ABOVE",
               area.withHeight(18.0f).withY(area.getBottom() - 26.0f), juce::Justification::centred);
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAdvancedVisualizer(juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour(juce::Colour(0xFF0A0D16));
    g.fillRoundedRectangle(area, 12.0f);
    g.setColour(AlchemyTheme::hairline);
    g.drawRoundedRectangle(area, 12.0f, 1.0f);

    const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
    auto inner = area.reduced(12.0f, 8.0f);

    if (selectedChamber == 2) // VOCAL EQ — Real Exact Frequency Response Curve!
    {
        g.setColour(AlchemyTheme::silverDim);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText("LIVE VOCAL EQ CURVE  (40 Hz - 18 kHz)", inner.removeFromTop(14.0f), juce::Justification::centredLeft);

        const float midY = inner.getCentreY();
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawHorizontalLine(static_cast<int>(midY), inner.getX(), inner.getRight());

        juce::Path curve;
        const int pts = 80;
        for (int i = 0; i <= pts; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(pts);
            const float freq = 40.0f * std::pow(18000.0f / 40.0f, u);
            const float db = juce::jlimit(-12.0f, 12.0f, audioProcessor.getEQCurveMagnitudeDb(freq));
            const float x = inner.getX() + u * inner.getWidth();
            const float y = midY - (db / 12.0f) * (inner.getHeight() * 0.45f);
            if (i == 0) curve.startNewSubPath(x, y);
            else        curve.lineTo(x, y);
        }
        g.setColour(AlchemyTheme::auroraTeal);
        g.strokePath(curve, juce::PathStrokeType(2.0f));
    }
    else if (selectedChamber == 3 || selectedChamber == 4) // COMPRESSOR or DE-ESSER GR Meter
    {
        const bool isComp = (selectedChamber == 3);
        const float gr = isComp ? audioProcessor.getCompGainReductionDb() : audioProcessor.getDeEssGainReductionDb();
        g.setColour(AlchemyTheme::silverDim);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(isComp ? "DUAL FET+OPTO GAIN REDUCTION" : "SIBILANCE BAND REDUCTION", inner.removeFromTop(16.0f), juce::Justification::centredLeft);

        auto bar = inner.withSizeKeepingCentre(inner.getWidth(), 14.0f);
        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.fillRoundedRectangle(bar, 7.0f);
        const float frac = juce::jlimit(0.0f, 1.0f, gr / 18.0f);
        g.setColour(spec.color);
        g.fillRoundedRectangle(bar.withX(bar.getRight() - bar.getWidth() * frac).withWidth(bar.getWidth() * frac), 7.0f);

        g.setColour(spec.color);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("-" + juce::String(gr, 1) + " dB", inner.removeFromBottom(18.0f), juce::Justification::centredRight);
    }
    else if (selectedChamber == 1) // AUTO-TUNE Pitch Telemetry
    {
        g.setColour(AlchemyTheme::silverDim);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText("ASTRAL PITCH TRACKER", inner.removeFromTop(16.0f), juce::Justification::centredLeft);

        const float hz = audioProcessor.getDetectedPitchHz();
        const float cents = audioProcessor.getCorrectionCents();
        const juce::String noteTxt = (hz > 60.0f)
            ? (juce::MidiMessage::getMidiNoteName(static_cast<int>(std::round(audioProcessor.getDetectedMidi())), true, true, 4)
               + "  (" + juce::String(static_cast<int>(hz)) + " Hz)")
            : "Waiting for vocal...";

        g.setColour(AlchemyTheme::auroraViolet);
        g.setFont(juce::Font(juce::FontOptions(16.0f, juce::Font::bold)));
        g.drawText(noteTxt, inner.removeFromTop(26.0f), juce::Justification::centred);

        g.setColour(AlchemyTheme::silverMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("Correction: " + juce::String(cents, 0) + " cents", inner, juce::Justification::centred);
    }
    else
    {
        // Clean chamber telemetry & active signal glow
        g.setColour(spec.color);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(spec.name, inner.removeFromTop(20.0f), juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::silverMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        const float limGr = audioProcessor.getLimiterGainReductionDb();
        g.drawText("Peak Limiter GR: -" + juce::String(limGr, 1) + " dB    |    Zero-Click Realtime DSP",
                   inner, juce::Justification::centredLeft, true);
    }
}

void PrateekVocalAlchemyAudioProcessorEditor::drawAnalyzeModalOverlay(juce::Graphics& g)
{
    if (!audioProcessor.isAnalyzing()) return;

    g.setColour(juce::Colours::black.withAlpha(0.62f));
    g.fillRect(getLocalBounds());

    auto card = getLocalBounds().withSizeKeepingCentre(360, 175).toFloat();
    g.setColour(juce::Colour(0xFF121724));
    g.fillRoundedRectangle(card, 18.0f);
    g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.55f));
    g.drawRoundedRectangle(card, 18.0f, 1.2f);

    const float prog = audioProcessor.getAnalyzeProgress();
    g.setColour(AlchemyTheme::auroraTeal);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("A N A L Y Z E", card.reduced(20.0f, 16.0f).removeFromTop(18.0f), juce::Justification::centred);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
    const juce::String status = (prog < 0.45f) ? "Play your vocal to analyze..." : "Sculpting key, mud, air & de-ess...";
    g.drawText(status, card.reduced(20.0f, 44.0f).removeFromTop(24.0f), juce::Justification::centred);

    auto bar = card.withSizeKeepingCentre(280.0f, 7.0f).withY(card.getCentreY() + 2.0f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.fillRoundedRectangle(bar, 3.5f);
    g.setColour(AlchemyTheme::auroraMint);
    g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * juce::jlimit(0.05f, 1.0f, prog)), 3.5f);
}

void PrateekVocalAlchemyAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // 1. Matte Obsidian Smoked Glass Background with Whisper-Soft Aurora Mist
    juce::ColourGradient bg(AlchemyTheme::bgObsidian, b.getCentreX(), 0.0f,
                            AlchemyTheme::bgObsidianDeep, b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Soft ambient teal & violet aurora mist
    {
        juce::ColourGradient mist1(AlchemyTheme::auroraTeal.withAlpha(0.06f), b.getWidth() * 0.25f, b.getHeight() * 0.30f,
                                   juce::Colours::transparentBlack, b.getWidth() * 0.65f, b.getHeight() * 0.70f, true);
        g.setGradientFill(mist1);
        g.fillRect(b);

        juce::ColourGradient mist2(AlchemyTheme::auroraViolet.withAlpha(0.07f), b.getWidth() * 0.76f, b.getHeight() * 0.40f,
                                   juce::Colours::transparentBlack, b.getWidth() * 0.35f, b.getHeight() * 0.85f, true);
        g.setGradientFill(mist2);
        g.fillRect(b);
    }

    // Microscopic drifting stardust specks
    for (const auto& s : stars)
    {
        const auto c = (s.colIdx == 0) ? AlchemyTheme::auroraTeal
                     : (s.colIdx == 1) ? AlchemyTheme::auroraViolet : AlchemyTheme::auroraGold;
        g.setColour(c.withAlpha(0.28f));
        g.fillEllipse(s.x * b.getWidth(), s.y * b.getHeight(), s.radius * 2.0f, s.radius * 2.0f);
    }

    // 2. Floating Top Pill Bar
    drawTopPillBar(g, juce::Rectangle<float>(18.0f, 14.0f, b.getWidth() - 36.0f, 44.0f));

    if (!isAdvancedMode)
    {
        // 3a. SIMPLE MODE Centerpiece
        auto centerArea = juce::Rectangle<float>(18.0f, 68.0f, b.getWidth() - 36.0f, b.getHeight() - 246.0f);
        drawSimpleCenterpiece(g, centerArea);

        // Ultra-thin 1px hairline divider above 6-column macro strip
        const float stripTop = b.getHeight() - 172.0f;
        g.setColour(AlchemyTheme::hairline);
        g.drawHorizontalLine(static_cast<int>(stripTop), 22.0f, b.getWidth() - 22.0f);

        // Thin vertical dividers between the 6 macro columns
        const float colW = (b.getWidth() - 44.0f) / 6.0f;
        for (int i = 1; i < 6; ++i)
        {
            const float x = 22.0f + static_cast<float>(i) * colW;
            g.drawVerticalLine(static_cast<int>(x), stripTop + 10.0f, stripTop + 92.0f);
        }
    }
    else
    {
        // 3b. ADVANCED MODE — Signal Chain Header, Connecting Aurora Lines & Inspector Surface
        const auto& preset = audioProcessor.presetManager.getCurrentPreset();
        g.setColour(AlchemyTheme::silverLight);
        g.setFont(juce::Font(juce::FontOptions(15.0f, juce::Font::bold)));
        g.drawText(preset.artist + "   |   " + preset.scrollName, 24, 70, 420, 24, juce::Justification::centredLeft);

        g.setColour(AlchemyTheme::silverDim);
        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        g.drawText("12-CHAMBER ALCHEMY SIGNAL CHAIN  (Click node to edit  |  Click dot to bypass)",
                   static_cast<int>(b.getWidth()) - 520, 72, 496, 20, juce::Justification::centredRight);

        // Draw subtle glowing horizontal signal lines between adjacent chamber cards
        for (int row = 0; row < 2; ++row)
        {
            for (int col = 0; col < 5; ++col)
            {
                const int i = row * 6 + col;
                auto r1 = chamberCards[static_cast<size_t>(i)]->getBounds().toFloat();
                auto r2 = chamberCards[static_cast<size_t>(i + 1)]->getBounds().toFloat();
                g.setColour(AlchemyTheme::auroraTeal.withAlpha(0.35f));
                g.drawLine(r1.getRight(), r1.getCentreY(), r2.getX(), r2.getCentreY(), 1.5f);
            }
        }

        // Precision Inspector Deck Background
        auto inspRect = juce::Rectangle<float>(20.0f, b.getHeight() - 246.0f, b.getWidth() - 40.0f, 168.0f);
        g.setColour(AlchemyTheme::surfaceCard.withAlpha(0.90f));
        g.fillRoundedRectangle(inspRect, 16.0f);
        g.setColour(AlchemyTheme::hairlineBright);
        g.drawRoundedRectangle(inspRect, 16.0f, 1.0f);

        const auto& spec = getChamberSpecs()[static_cast<size_t>(selectedChamber)];
        g.setColour(spec.color);
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(juce::String(spec.name) + "  CHAMBER", inspRect.reduced(16.0f, 10.0f).removeFromTop(20.0f), juce::Justification::centredLeft);

        // Right-hand live visualizer box
        auto vizRect = inspRect.reduced(14.0f, 14.0f).removeFromRight(inspRect.getWidth() * 0.34f).withTrimmedBottom(44.0f);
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
    int rx = w - 28;

    powerToggleBtn.setBounds(rx - 40, barY + 4, 40, 20); rx -= 52;
    advModeBtn.setBounds(rx - 78, barY, 78, barH); rx -= 80;
    simpleModeBtn.setBounds(rx - 66, barY, 66, barH); rx -= 78;
    analyzeBtn.setBounds(rx - 88, barY, 88, barH); rx -= 98;
    vocalModeBox.setBounds(rx - 84, barY, 84, barH); rx -= 92;
    keyScaleBox.setBounds(rx - 64, barY, 64, barH); rx -= 68;
    keyRootBox.setBounds(rx - 56, barY, 56, barH);

    // ---- Bottom A/B Comparison Strip ----
    const int abY = h - 58;
    const int abW = (w - 56) / 2;
    dryVocalBtn.setBounds(22, abY, abW, 40);
    wetAlchemyBtn.setBounds(34 + abW, abY, abW, 40);

    if (!isAdvancedMode)
    {
        const int centerTop = 68;
        const int centerH = h - 246;
        const int midY = centerTop + centerH / 2;

        prevPresetBtn.setBounds(36, midY - 22, 42, 42);
        nextPresetBtn.setBounds(w - 78, midY - 22, 42, 42);

        // Centered Artist Search + Conjure + Presets row
        const int searchW = 285;
        const int conjW = 86;
        const int presW = 104;
        const int totalW = searchW + conjW + presW + 16;
        const int sx = (w - totalW) / 2;
        const int sy = midY + 14;

        artistInput.setBounds(sx, sy, searchW, 32);
        conjureBtn.setBounds(sx + searchW + 8, sy, conjW, 32);
        openPresetsBtn.setBounds(sx + searchW + conjW + 16, sy, presW, 32);

        if (artistSuggestPopup)
            artistSuggestPopup->setBounds(sx, sy + 36, searchW + conjW + 8, artistSuggestPopup->getHeight());

        // Bottom 6-Column Hairline Macro Strip
        const int stripY = h - 166;
        const int colW = (w - 44) / 6;
        for (int i = 0; i < 6; ++i)
            if (macroColumns[static_cast<size_t>(i)])
                macroColumns[static_cast<size_t>(i)]->setBounds(22 + i * colW, stripY, colW, 92);
    }
    else
    {
        // 12-Chamber 2x6 Matrix
        const int gridTop = 100;
        const int gridH = std::max(148, h - 364);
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

        // Precision Inspector Deck (left 62% controls, right 34% visualizer + output/width)
        auto insp = juce::Rectangle<int>(36, h - 210, w - 72, 124);
        auto rightPane = insp.removeFromRight(static_cast<int>((w - 40) * 0.34f));
        insp.removeFromRight(18);

        // Up to 4 sliders in 2x2 grid
        const int halfW = (insp.getWidth() - 16) / 2;
        for (int i = 0; i < 4; ++i)
        {
            const int col = i % 2;
            const int row = i / 2;
            const int sx = insp.getX() + col * (halfW + 16);
            const int sy = insp.getY() + row * 46;
            inspLabels[static_cast<size_t>(i)].setBounds(sx, sy, halfW, 16);
            inspSliders[static_cast<size_t>(i)].setBounds(sx, sy + 16, halfW, 26);
        }

        // Optional mode ComboBox / Ping-Pong toggle on row 3
        const int optY = insp.getY() + 94;
        inspChoiceLabel.setBounds(insp.getX(), optY + 2, 68, 22);
        inspChoiceBox.setBounds(insp.getX() + 70, optY, 130, 24);
        inspToggleBtn.setBounds(insp.getX() + 216, optY, 120, 24);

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
