#pragma once

#include <JuceHeader.h>
#include <vector>
#include <map>

enum class VocalCategory : int
{
    All = 0,
    Main = 1,
    Adlib = 2,
    Double = 3,
    User = 4
};

struct VocalPreset
{
    juce::String id;
    juce::String artist;     // Hero display title (e.g. "THE WEEKND")
    juce::String scrollName; // Mystical subtitle (e.g. "Midnight Halo")
    juce::String genre;      // e.g. "R&B", "Trap", "Pop", "Bollywood", "Ad-Lib", "Double"
    juce::String tagline;    // Short sonic summary
    VocalCategory category = VocalCategory::Main;
    bool isUserPreset = false;
    bool isConjured = false;

    int keyRoot = 6;   // 0=C .. 11=B (6=F#)
    int scaleType = 0; // 0=Minor, 1=Major, 2=Dorian, 3=Phrygian, 4=Chromatic

    // Full parameter dictionary matching APVTS parameter IDs
    std::map<juce::String, float> params;
};

class PresetManager
{
public:
    PresetManager();

    int getNumPresets() const noexcept { return static_cast<int>(presets.size()); }
    const VocalPreset& getPreset(int index) const;
    int findPresetIndexById(const juce::String& id) const;
    int findBestMatchByArtist(const juce::String& query) const;

    // Fuzzy search by artist name, scroll title, genre, or tagline
    std::vector<int> searchPresets(const juce::String& query, VocalCategory catFilter = VocalCategory::All) const;

    // Apply preset to APVTS smoothly
    void applyPreset(int index, juce::AudioProcessorValueTreeState& apvts);
    int getCurrentPresetIndex() const noexcept { return currentIndex; }
    const VocalPreset& getCurrentPreset() const { return getPreset(currentIndex); }

    // Type-Any-Artist Oracle: matches factory preset OR conjures a tailored custom vocal chain
    int conjureAndApplyArtist(const juce::String& artistName,
                              VocalCategory modeHint,
                              juce::AudioProcessorValueTreeState& apvts);

    // User preset persistence
    int saveUserPreset(const juce::String& artistOrTitle,
                       const juce::String& subtitle,
                       VocalCategory category,
                       juce::AudioProcessorValueTreeState& apvts);
    void loadUserPresetsFromDisk();
    juce::File getUserPresetsDirectory() const;

    static juce::String getKeyName(int root, int scale);

private:
    void buildFactoryGrimoire();
    void addPreset(const juce::String& artist,
                   const juce::String& scroll,
                   const juce::String& genre,
                   const juce::String& tagline,
                   VocalCategory cat,
                   int keyRoot, int scale,
                   std::map<juce::String, float> overrides);

    std::vector<VocalPreset> presets;
    int currentIndex = 0;
};
