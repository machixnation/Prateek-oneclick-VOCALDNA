#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/AlchemyLookAndFeel.h"

#include <array>
#include <vector>

class PrateekVocalAlchemyAudioProcessorEditor : public juce::AudioProcessorEditor,
                                                private juce::Timer
{
public:
    explicit PrateekVocalAlchemyAudioProcessorEditor(PrateekVocalAlchemyAudioProcessor&);
    ~PrateekVocalAlchemyAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;

    // 0 = Simple Mode, 1 = Advanced 12-Chamber Mode, 2 = Floating Preset Modal
    void setPreviewView(int viewIdx);

private:
    void timerCallback() override;

    // ---- Custom MUZE-style Drag-to-Scrub Macro Column ----
    class MacroColumn : public juce::Component
    {
    public:
        MacroColumn(int iconIdx, const juce::String& title, const juce::String& paramId,
                    juce::Colour accent, juce::AudioProcessorValueTreeState& state);

        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
        void mouseDoubleClick(const juce::MouseEvent& e) override;

        void setPowerActive(bool on) { powerOn = on; repaint(); }

    private:
        float getValue() const;
        void setValue(float newVal);

        int iconIndex = 0;
        juce::String labelText;
        juce::String paramID;
        juce::Colour accentColour;
        juce::AudioProcessorValueTreeState& apvts;
        float dragStartValue = 50.0f;
        int dragStartY = 0;
        bool powerOn = true;
    };

    // ---- Custom 12-Chamber Signal Flow Node Card (Advanced Mode) ----
    class ChamberNodeCard : public juce::Component
    {
    public:
        ChamberNodeCard(int index, const juce::String& name, const juce::String& enableParamId,
                        const juce::String& primaryParamId, juce::Colour accent,
                        juce::AudioProcessorValueTreeState& state,
                        std::function<void(int)> onSelect);

        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void setSelected(bool s) { selected = s; repaint(); }

    private:
        int idx = 0;
        juce::String title;
        juce::String enableID;
        juce::String primaryID;
        juce::Colour accentCol;
        juce::AudioProcessorValueTreeState& apvts;
        std::function<void(int)> selectCallback;
        bool selected = false;
    };

    // ---- Clean MUZE-style Floating Preset Browser Modal ----
    class PresetBrowserModal : public juce::Component,
                               private juce::ListBoxModel
    {
    public:
        PresetBrowserModal(PrateekVocalAlchemyAudioProcessor& proc,
                           std::function<void()> onPresetPicked,
                           std::function<void()> onClose);

        void paint(juce::Graphics& g) override;
        void resized() override;
        void refreshList();

    private:
        int getNumRows() override { return static_cast<int>(filteredIndices.size()); }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override;
        void listBoxItemClicked(int row, const juce::MouseEvent&) override;

        PrateekVocalAlchemyAudioProcessor& processor;
        std::function<void()> onPicked;
        std::function<void()> onDismiss;

        VocalCategory activeCat = VocalCategory::All;
        std::vector<int> filteredIndices;

        juce::TextEditor searchBox;
        juce::TextButton tabAll { "ALL" }, tabMain { "MAIN" }, tabAdlib { "AD-LIBS" }, tabDouble { "DOUBLE" }, tabUser { "USER" };
        juce::TextButton closeBtn { "X" };
        juce::TextButton saveNewBtn { "+ SAVE CURRENT AS NEW PRESET" };
        juce::ListBox listBox;
    };

    // ---- Inline Artist Search Autocomplete Popup ----
    class ArtistSuggestPopup : public juce::Component
    {
    public:
        ArtistSuggestPopup(PrateekVocalAlchemyAudioProcessor& proc,
                           std::function<void(int)> onPickPreset,
                           std::function<void(const juce::String&)> onConjure);

        void updateQuery(const juce::String& q);
        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseMove(const juce::MouseEvent& e) override;

    private:
        PrateekVocalAlchemyAudioProcessor& processor;
        std::function<void(int)> pickCallback;
        std::function<void(const juce::String&)> conjureCallback;
        juce::String currentQuery;
        std::vector<int> matches;
        bool showConjureRow = false;
        int hoveredRow = -1;
    };

    // ---- Helpers ----
    void setAdvancedMode(bool adv);
    void selectChamber(int chamberIndex);
    void rebuildInspectorControls();
    void updatePresetDisplay();
    void stepPreset(int delta);
    void triggerArtistConjure();
    void syncBypassButtons();
    void drawTopPillBar(juce::Graphics& g, juce::Rectangle<float> area);
    void drawSimpleCenterpiece(juce::Graphics& g, juce::Rectangle<float> area);
    void drawAdvancedVisualizer(juce::Graphics& g, juce::Rectangle<float> area);
    void drawAnalyzeModalOverlay(juce::Graphics& g);

    PrateekVocalAlchemyAudioProcessor& audioProcessor;
    AlchemyLookAndFeel lookAndFeel;

    bool isAdvancedMode = false;
    int selectedChamber = 2; // Default EQ in Advanced
    float animPhase = 0.0f;
    float sigilPulse = 0.0f;
    bool showAnalyzeBanner = false;
    int bannerTimerTicks = 0;

    struct StarSpeck { float x, y, speed, radius; int colIdx; };
    std::array<StarSpeck, 30> stars {};

    // Top Floating Pill Bar Controls
    juce::ComboBox keyRootBox, keyScaleBox, vocalModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyRootAtt, keyScaleAtt, vocalModeAtt;
    juce::TextButton analyzeBtn { "+ ANALYZE" };
    juce::TextButton simpleModeBtn { "SIMPLE" };
    juce::TextButton advModeBtn { "ADVANCED" };
    juce::TextButton powerToggleBtn { "" };

    // Simple Mode Controls
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton nextPresetBtn { ">" };
    juce::TextEditor artistInput;
    juce::TextButton conjureBtn { "CONJURE" };
    juce::TextButton openPresetsBtn { "PRESETS" };

    std::array<std::unique_ptr<MacroColumn>, 6> macroColumns;

    // Advanced Mode 12-Chamber Matrix & Inspector
    std::array<std::unique_ptr<ChamberNodeCard>, 12> chamberCards;
    std::array<juce::Slider, 4> inspSliders;
    std::array<juce::Label, 4>  inspLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 4> inspSliderAtts;
    juce::ComboBox inspChoiceBox;
    juce::Label inspChoiceLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inspChoiceAtt;
    juce::ToggleButton inspToggleBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> inspToggleAtt;

    // Global Out / Width sliders in Advanced Inspector
    juce::Slider outGainSlider, widthSlider;
    juce::Label outGainLabel, widthLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt, widthAtt;

    // Bottom A/B Bar (DRY VOCAL | WITH oneclick VOCALDNA)
    juce::TextButton dryVocalBtn { juce::String::fromUTF8("DRY VOCAL  \xc2\xb7  raw signal") };
    juce::TextButton wetAlchemyBtn { juce::String::fromUTF8("WITH oneclick VOCALDNA  \xc2\xb7  active chain") };

    // Analyze Modal Cancel button
    juce::TextButton cancelAnalyzeBtn { "Cancel" };

    // Floating Overlays
    std::unique_ptr<ArtistSuggestPopup> artistSuggestPopup;
    std::unique_ptr<PresetBrowserModal> presetBrowserModal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrateekVocalAlchemyAudioProcessorEditor)
};
