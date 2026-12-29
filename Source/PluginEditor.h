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

    // 0 = Lab Carbon Dark, 1 = Rack 12-Module Dark, 2 = Preset Vault Modal, 3 = Lab Titanium Light
    void setPreviewView(int viewIdx);

private:
    void timerCallback() override;

    // ---- Machined Hardware Rotary Encoder with 15-Segment LED Collar ----
    class MacroColumn : public juce::Component
    {
    public:
        MacroColumn(int iconIdx, const juce::String& title, const juce::String& paramId,
                    int accentKind, juce::AudioProcessorValueTreeState& state);

        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
        void mouseDoubleClick(const juce::MouseEvent& e) override;
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override  { repaint(); }

        void setPowerActive(bool on) { powerOn = on; repaint(); }

    private:
        float getValue() const;
        void setValue(float newVal);
        juce::Colour resolveAccent() const;

        int iconIndex = 0;
        juce::String labelText;
        juce::String paramID;
        int accentType = 0;
        juce::AudioProcessorValueTreeState& apvts;
        float dragStartValue = 50.0f;
        int dragStartY = 0;
        bool powerOn = true;
    };

    // ---- 500-Series Modular Hardware FX Card (Rack Mode) ----
    class ChamberNodeCard : public juce::Component
    {
    public:
        ChamberNodeCard(int index, const juce::String& name, const juce::String& enableParamId,
                        const juce::String& primaryParamId, int accentKind,
                        juce::AudioProcessorValueTreeState& state,
                        std::function<void(int)> onSelect);

        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseEnter(const juce::MouseEvent&) override { repaint(); }
        void mouseExit(const juce::MouseEvent&) override  { repaint(); }
        void setSelected(bool s) { selected = s; repaint(); }

    private:
        juce::Colour resolveAccent() const;

        int idx = 0;
        juce::String title;
        juce::String enableID;
        juce::String primaryID;
        int accentType = 0;
        juce::AudioProcessorValueTreeState& apvts;
        std::function<void(int)> selectCallback;
        bool selected = false;
    };

    // ---- VOXDNA Vault Floating Preset Browser Modal ----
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
        juce::TextButton saveNewBtn { "+ SAVE CURRENT DNA PRESET" };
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
    void applyThemeColours();
    void setAdvancedMode(bool adv);
    void selectChamber(int chamberIndex);
    void rebuildInspectorControls();
    void updatePresetDisplay();
    void stepPreset(int delta);
    void triggerArtistConjure();
    void syncBypassButtons();
    void drawTopConsoleBar(juce::Graphics& g, juce::Rectangle<float> area);
    void drawLabWorkspace(juce::Graphics& g, juce::Rectangle<float> area);
    void drawLivePitchModule(juce::Graphics& g, juce::Rectangle<float> area, bool active);
    void drawLiveEQAndGRModule(juce::Graphics& g, juce::Rectangle<float> area, bool active);
    void drawBottomFooterBar(juce::Graphics& g, juce::Rectangle<float> area);
    void drawAdvancedVisualizer(juce::Graphics& g, juce::Rectangle<float> area);
    void drawAnalyzeModalOverlay(juce::Graphics& g);

    PrateekVocalAlchemyAudioProcessor& audioProcessor;
    AlchemyLookAndFeel lookAndFeel;

    bool isAdvancedMode = false;
    int selectedChamber = 0; // Default 01 AUTO-TUNE in Rack Mode
    float animPhase = 0.0f;
    float sigilPulse = 0.0f;
    bool showAnalyzeBanner = false;
    int bannerTimerTicks = 0;

    // Top Console Header Controls
    juce::ComboBox keyRootBox, keyScaleBox, vocalModeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyRootAtt, keyScaleAtt, vocalModeAtt;
    juce::TextButton analyzeBtn { "+ ANALYZE" };
    juce::TextButton simpleModeBtn { "LAB" };
    juce::TextButton advModeBtn { "RACK" };
    juce::TextButton themeToggleBtn { "" };
    juce::TextButton powerToggleBtn { "" };

    // Left Wing Artist Vault & Texture Controls (Lab Mode)
    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton nextPresetBtn { ">" };
    juce::TextEditor artistInput;
    juce::TextButton conjureBtn { "CONJURE" };
    juce::TextButton openPresetsBtn { "VAULT (226)" };
    juce::TextButton textureCycleBtn { "TEX: VELVET SILK" };

    // Right Wing 2x3 Hardware LED-Collar Macro Console
    std::array<std::unique_ptr<MacroColumn>, 6> macroColumns;

    // Rack Mode 12-Chamber 500-Series Matrix & Inspector
    std::array<std::unique_ptr<ChamberNodeCard>, 12> chamberCards;
    std::array<juce::Slider, 4> inspSliders;
    std::array<juce::Label, 4>  inspLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 4> inspSliderAtts;
    juce::ComboBox inspChoiceBox;
    juce::Label inspChoiceLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inspChoiceAtt;
    juce::ToggleButton inspToggleBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> inspToggleAtt;

    // Global Out / Width sliders in Rack Inspector
    juce::Slider outGainSlider, widthSlider;
    juce::Label outGainLabel, widthLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outGainAtt, widthAtt;

    // Compact Studio Footer A/B Switch (RAW DRY | VOXDNA ON)
    juce::TextButton dryVocalBtn { "RAW DRY" };
    juce::TextButton wetAlchemyBtn { "VOXDNA ON" };

    // Analyze Modal Cancel button
    juce::TextButton cancelAnalyzeBtn { "Cancel" };

    // Floating Overlays
    std::unique_ptr<ArtistSuggestPopup> artistSuggestPopup;
    std::unique_ptr<PresetBrowserModal> presetBrowserModal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrateekVocalAlchemyAudioProcessorEditor)
};
