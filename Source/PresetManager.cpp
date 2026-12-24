#include "PresetManager.h"
#include <algorithm>
#include <cmath>

namespace
{
// Baseline studio vocal chain defaults so every preset only specifies musical overrides
std::map<juce::String, float> makeDefaultParams()
{
    return {
        // 6 Hero Macros (0..100%)
        { "macro_style",      60.0f },
        { "macro_intensity",  62.0f },
        { "macro_air",        68.0f },
        { "macro_body",       54.0f },
        { "macro_space",      44.0f },
        { "macro_tune",       65.0f },

        // Global
        { "vocal_mode",        0.0f }, // 0=Main, 1=Ad-Lib, 2=Double
        { "key_root",          6.0f }, // F#
        { "key_scale",         0.0f }, // Minor
        { "output_gain",       0.0f },
        { "stereo_width",      1.05f },
        { "bypass",            0.0f },

        // 1. Foundation
        { "found_on",          1.0f },
        { "found_hpf",        85.0f },
        { "found_gate",      -58.0f },
        { "found_clean",       0.32f },

        // 2. Auto-Tune
        { "tune_on",           1.0f },
        { "tune_speed",        0.65f },
        { "tune_humanize",     0.38f },
        { "tune_formant",      0.0f },

        // 3. EQ
        { "eq_on",             1.0f },
        { "eq_body",           0.8f },
        { "eq_mud",           -1.8f },
        { "eq_presence",       1.8f },
        { "eq_air",            3.2f },

        // 4. Dual Compressor
        { "comp_on",           1.0f },
        { "comp_amount",       0.56f },
        { "comp_ratio",        4.0f },
        { "comp_release",    110.0f },
        { "comp_mix",          0.92f },

        // 5. De-Esser
        { "deess_on",          1.0f },
        { "deess_amount",      0.52f },
        { "deess_freq",     6800.0f },

        // 6. Saturation
        { "sat_on",            1.0f },
        { "sat_drive",         0.36f },
        { "sat_warmth",        0.58f },
        { "sat_mode",          0.0f }, // 0=Tube, 1=Tape, 2=Arcane

        // 7. Doubler
        { "dbl_on",            0.0f },
        { "dbl_mix",           0.0f },
        { "dbl_detune",        0.35f },
        { "dbl_width",         0.85f },

        // 8. Harmony
        { "harm_on",           0.0f },
        { "harm_mix",          0.0f },
        { "harm_mode",         1.0f }, // 0=Sub, 1=HighOct, 2=Fifth, 3=Stack

        // 9. Ad-Lib Sculptor
        { "adlib_on",          0.0f },
        { "adlib_radio",       0.0f },
        { "adlib_pan_depth",   0.0f },
        { "adlib_pan_rate",    0.55f },

        // 10. Chorus
        { "chorus_on",         0.0f },
        { "chorus_mix",        0.0f },
        { "chorus_depth",      0.38f },

        // 11. Throw Delay
        { "delay_on",          1.0f },
        { "delay_mix",         0.20f },
        { "delay_fb",          0.32f },
        { "delay_div",         2.0f }, // 1/8D
        { "delay_pingpong",    1.0f },
        { "delay_duck",        0.65f },

        // 12. Astral Shimmer Reverb
        { "rev_on",            1.0f },
        { "rev_mix",           0.26f },
        { "rev_decay",         0.52f },
        { "rev_predelay",     28.0f },
        { "rev_shimmer",       0.18f },
        { "rev_duck",          0.55f },

        // Limiter
        { "lim_on",            1.0f }
    };
}
} // namespace

PresetManager::PresetManager()
{
    buildFactoryGrimoire();
    loadUserPresetsFromDisk();
}

juce::String PresetManager::getKeyName(int root, int scale)
{
    static const char* kRoots[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    static const char* kScales[5] = { "min", "maj", "dor", "phr", "chr" };
    return juce::String(kRoots[juce::jlimit(0, 11, root)]) + " " + kScales[juce::jlimit(0, 4, scale)];
}

void PresetManager::addPreset(const juce::String& artist,
                              const juce::String& scroll,
                              const juce::String& genre,
                              const juce::String& tagline,
                              VocalCategory cat,
                              int keyRoot, int scale,
                              std::map<juce::String, float> overrides)
{
    VocalPreset p;
    p.id = artist.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789")
           + "_" + scroll.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
    p.artist = artist.toUpperCase();
    p.scrollName = scroll;
    p.genre = genre;
    p.tagline = tagline;
    p.category = cat;
    p.keyRoot = keyRoot;
    p.scaleType = scale;
    p.params = makeDefaultParams();

    p.params["key_root"] = static_cast<float>(keyRoot);
    p.params["key_scale"] = static_cast<float>(scale);
    p.params["vocal_mode"] = (cat == VocalCategory::Adlib) ? 1.0f : ((cat == VocalCategory::Double) ? 2.0f : 0.0f);

    for (const auto& kv : overrides)
        p.params[kv.first] = kv.second;

    presets.push_back(std::move(p));
}

void PresetManager::buildFactoryGrimoire()
{
    presets.clear();

    // =========================================================================
    // A. 40 ICONIC ARTIST MAIN VOCAL PRESETS
    // =========================================================================
    addPreset("The Weeknd", "Midnight Halo", "R&B", "Lush dark hall  |  Silky top air  |  Smooth synth polish", VocalCategory::Main, 6, 0, {
        { "macro_style", 68 }, { "macro_intensity", 66 }, { "macro_air", 78 }, { "macro_body", 60 }, { "macro_space", 68 }, { "macro_tune", 68 },
        { "tune_speed", 0.68f }, { "tune_humanize", 0.40f }, { "eq_body", 1.2f }, { "eq_air", 4.4f }, { "comp_amount", 0.62f },
        { "sat_drive", 0.34f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.16f },
        { "delay_mix", 0.24f }, { "delay_fb", 0.38f }, { "rev_mix", 0.38f }, { "rev_decay", 0.68f }, { "rev_shimmer", 0.28f }
    });

    addPreset("Travis Scott", "Astral Auto", "Trap", "0ms hard pitch lock  |  Psychedelic ping-pong  |  Wide shimmer", VocalCategory::Main, 1, 0, {
        { "macro_style", 86 }, { "macro_intensity", 84 }, { "macro_air", 82 }, { "macro_body", 54 }, { "macro_space", 74 }, { "macro_tune", 97 },
        { "tune_speed", 0.98f }, { "tune_humanize", 0.06f }, { "eq_presence", 2.8f }, { "eq_air", 4.8f }, { "comp_amount", 0.76f },
        { "sat_drive", 0.56f }, { "sat_mode", 2.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.18f },
        { "delay_mix", 0.36f }, { "delay_fb", 0.48f }, { "delay_div", 2.0f }, { "rev_mix", 0.42f }, { "rev_decay", 0.72f }, { "rev_shimmer", 0.35f }
    });

    addPreset("Billie Eilish", "Obsidian Whisper", "Alt Pop", "Ultra-close ASMR breath  |  Deep velvet low-mid  |  Surgical de-ess", VocalCategory::Main, 7, 0, {
        { "macro_style", 40 }, { "macro_intensity", 46 }, { "macro_air", 90 }, { "macro_body", 74 }, { "macro_space", 24 }, { "macro_tune", 36 },
        { "found_hpf", 55.0f }, { "tune_speed", 0.34f }, { "tune_humanize", 0.78f }, { "eq_body", 3.2f }, { "eq_air", 6.2f },
        { "comp_amount", 0.70f }, { "deess_amount", 0.80f }, { "sat_drive", 0.22f }, { "sat_mode", 0.0f },
        { "delay_mix", 0.08f }, { "rev_mix", 0.14f }, { "rev_decay", 0.30f }, { "rev_shimmer", 0.08f }
    });

    addPreset("SZA", "Velvet Aura", "R&B", "Warm triode body  |  Dreamy neo-soul mist  |  Natural glide", VocalCategory::Main, 3, 0, {
        { "macro_style", 64 }, { "macro_intensity", 58 }, { "macro_air", 68 }, { "macro_body", 76 }, { "macro_space", 60 }, { "macro_tune", 56 },
        { "tune_speed", 0.54f }, { "tune_humanize", 0.58f }, { "eq_body", 2.8f }, { "eq_mud", -2.2f }, { "eq_air", 3.4f },
        { "comp_amount", 0.58f }, { "sat_drive", 0.46f }, { "sat_warmth", 0.82f }, { "sat_mode", 0.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.14f }, { "rev_mix", 0.34f }, { "rev_decay", 0.62f }, { "rev_shimmer", 0.20f }
    });

    addPreset("Drake", "Nocturne Gold", "Hip-Hop", "Warm chest punch  |  OVO dark plate  |  Controlled melodic tune", VocalCategory::Main, 10, 0, {
        { "macro_style", 58 }, { "macro_intensity", 74 }, { "macro_air", 60 }, { "macro_body", 78 }, { "macro_space", 46 }, { "macro_tune", 66 },
        { "tune_speed", 0.66f }, { "tune_humanize", 0.42f }, { "eq_body", 2.6f }, { "eq_presence", 2.0f }, { "eq_air", 2.2f },
        { "comp_amount", 0.72f }, { "comp_ratio", 5.0f }, { "sat_drive", 0.42f }, { "sat_mode", 1.0f },
        { "delay_mix", 0.18f }, { "delay_div", 0.0f }, { "rev_mix", 0.28f }, { "rev_decay", 0.52f }, { "rev_shimmer", 0.06f }
    });

    addPreset("Taylor Swift", "Celestial Pop", "Pop", "Radio-ready gloss  |  Crisp airy top  |  Silky studio glue", VocalCategory::Main, 2, 1, {
        { "macro_style", 58 }, { "macro_intensity", 64 }, { "macro_air", 84 }, { "macro_body", 56 }, { "macro_space", 44 }, { "macro_tune", 50 },
        { "tune_speed", 0.48f }, { "tune_humanize", 0.64f }, { "eq_presence", 2.4f }, { "eq_air", 5.2f }, { "comp_amount", 0.64f },
        { "deess_amount", 0.62f }, { "sat_drive", 0.30f }, { "sat_mode", 0.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.12f },
        { "delay_mix", 0.16f }, { "rev_mix", 0.24f }, { "rev_decay", 0.48f }, { "rev_shimmer", 0.16f }
    });

    addPreset("Ariana Grande", "Siren Crown", "Pop", "Angelic 12kHz sparkle  |  Silky whistle headroom  |  Celestial shimmer", VocalCategory::Main, 4, 1, {
        { "macro_style", 74 }, { "macro_intensity", 62 }, { "macro_air", 94 }, { "macro_body", 48 }, { "macro_space", 66 }, { "macro_tune", 60 },
        { "found_hpf", 105.0f }, { "tune_speed", 0.58f }, { "tune_humanize", 0.52f }, { "eq_air", 6.8f }, { "comp_amount", 0.60f },
        { "deess_amount", 0.68f }, { "sat_drive", 0.28f }, { "sat_mode", 2.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.18f },
        { "rev_mix", 0.38f }, { "rev_decay", 0.66f }, { "rev_shimmer", 0.38f }
    });

    addPreset("Don Toliver", "Nebula Glide", "Trap", "Syrupy vocal formant  |  Wide ping-pong nebula  |  Locked harmony", VocalCategory::Main, 9, 0, {
        { "macro_style", 86 }, { "macro_intensity", 78 }, { "macro_air", 76 }, { "macro_body", 60 }, { "macro_space", 84 }, { "macro_tune", 94 },
        { "tune_speed", 0.94f }, { "tune_humanize", 0.12f }, { "tune_formant", -0.18f }, { "comp_amount", 0.72f },
        { "sat_drive", 0.50f }, { "sat_mode", 2.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.22f },
        { "delay_mix", 0.38f }, { "delay_fb", 0.52f }, { "rev_mix", 0.46f }, { "rev_decay", 0.78f }, { "rev_shimmer", 0.40f }
    });

    addPreset("Playboi Carti", "Eclipse Rage", "Rage", "Molten Arcane overdrive  |  Razor-fast pitch snap  |  Bright aggressive cut", VocalCategory::Main, 4, 3, {
        { "macro_style", 92 }, { "macro_intensity", 95 }, { "macro_air", 86 }, { "macro_body", 48 }, { "macro_space", 54 }, { "macro_tune", 98 },
        { "found_hpf", 115.0f }, { "tune_speed", 0.99f }, { "tune_humanize", 0.04f }, { "tune_formant", 0.22f },
        { "eq_presence", 4.2f }, { "eq_air", 5.5f }, { "comp_amount", 0.86f }, { "comp_ratio", 7.5f },
        { "sat_drive", 0.82f }, { "sat_mode", 2.0f }, { "delay_mix", 0.28f }, { "rev_mix", 0.30f }, { "rev_decay", 0.56f }
    });

    addPreset("Yeat", "Bell Crucible", "Rage", "Hyper-compressed front punch  |  Hard alien autotune  |  Dark grit", VocalCategory::Main, 0, 0, {
        { "macro_style", 94 }, { "macro_intensity", 92 }, { "macro_air", 80 }, { "macro_body", 60 }, { "macro_space", 60 }, { "macro_tune", 96 },
        { "tune_speed", 0.97f }, { "tune_humanize", 0.05f }, { "eq_presence", 3.6f }, { "comp_amount", 0.88f }, { "comp_ratio", 8.0f },
        { "sat_drive", 0.76f }, { "sat_mode", 2.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.24f }, { "delay_mix", 0.30f }, { "rev_mix", 0.32f }
    });

    addPreset("Frank Ocean", "Blonde Mist", "R&B", "Warm analog tape  |  Featherweight intimacy  |  Organic pitch", VocalCategory::Main, 5, 1, {
        { "macro_style", 52 }, { "macro_intensity", 48 }, { "macro_air", 72 }, { "macro_body", 68 }, { "macro_space", 54 }, { "macro_tune", 40 },
        { "tune_speed", 0.38f }, { "tune_humanize", 0.74f }, { "eq_body", 2.0f }, { "eq_air", 3.2f }, { "comp_amount", 0.48f },
        { "sat_drive", 0.44f }, { "sat_warmth", 0.85f }, { "sat_mode", 1.0f }, { "rev_mix", 0.32f }, { "rev_decay", 0.58f }, { "rev_shimmer", 0.14f }
    });

    addPreset("Future", "Pluto Chamber", "Trap", "Heavy trap autotune  |  Gritty low-mid weight  |  Slap + dark hall", VocalCategory::Main, 2, 0, {
        { "macro_style", 80 }, { "macro_intensity", 84 }, { "macro_air", 70 }, { "macro_body", 66 }, { "macro_space", 60 }, { "macro_tune", 95 },
        { "tune_speed", 0.96f }, { "tune_humanize", 0.08f }, { "eq_body", 2.2f }, { "eq_presence", 2.8f }, { "comp_amount", 0.78f },
        { "sat_drive", 0.58f }, { "sat_mode", 0.0f }, { "delay_mix", 0.28f }, { "delay_fb", 0.42f }, { "rev_mix", 0.34f }, { "rev_decay", 0.62f }
    });

    addPreset("Sabrina Carpenter", "Starlight Silk", "Pop", "Glossy modern pop top  |  Tight compression  |  Bright shimmer", VocalCategory::Main, 10, 1, {
        { "macro_style", 64 }, { "macro_intensity", 68 }, { "macro_air", 88 }, { "macro_body", 52 }, { "macro_space", 46 }, { "macro_tune", 62 },
        { "eq_presence", 2.6f }, { "eq_air", 5.8f }, { "comp_amount", 0.68f }, { "deess_amount", 0.64f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.14f },
        { "delay_mix", 0.18f }, { "rev_mix", 0.24f }, { "rev_shimmer", 0.22f }
    });

    addPreset("Olivia Rodrigo", "Violet Edge", "Pop", "Pop-rock tube crunch  |  Raw emotional presence  |  Tight plate", VocalCategory::Main, 9, 1, {
        { "macro_style", 70 }, { "macro_intensity", 78 }, { "macro_air", 76 }, { "macro_body", 58 }, { "macro_space", 40 }, { "macro_tune", 44 },
        { "tune_speed", 0.42f }, { "tune_humanize", 0.68f }, { "eq_presence", 3.4f }, { "comp_amount", 0.74f },
        { "sat_drive", 0.62f }, { "sat_mode", 0.0f }, { "delay_mix", 0.16f }, { "delay_div", 4.0f }, { "rev_mix", 0.22f }
    });

    addPreset("Tate McRae", "Neon Pulse", "Pop", "Breathy dark pop sheen  |  Punchy sidechain delay  |  Crisp air", VocalCategory::Main, 1, 0, {
        { "macro_style", 72 }, { "macro_intensity", 72 }, { "macro_air", 86 }, { "macro_body", 54 }, { "macro_space", 56 }, { "macro_tune", 70 },
        { "eq_air", 5.4f }, { "comp_amount", 0.70f }, { "sat_drive", 0.38f }, { "sat_mode", 2.0f },
        { "delay_mix", 0.26f }, { "delay_duck", 0.80f }, { "rev_mix", 0.30f }, { "rev_shimmer", 0.24f }
    });

    addPreset("Post Malone", "Stardust Vibrato", "Pop/Trap", "Wide vibrato-friendly tune  |  Warm grit  |  Lush stereo arena", VocalCategory::Main, 0, 1, {
        { "macro_style", 76 }, { "macro_intensity", 76 }, { "macro_air", 74 }, { "macro_body", 66 }, { "macro_space", 78 }, { "macro_tune", 84 },
        { "tune_speed", 0.84f }, { "tune_humanize", 0.34f }, { "comp_amount", 0.70f }, { "sat_drive", 0.48f }, { "sat_mode", 1.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.18f }, { "delay_mix", 0.30f }, { "rev_mix", 0.42f }, { "rev_decay", 0.72f }, { "rev_shimmer", 0.26f }
    });

    addPreset("Brent Faiyaz", "Satin Smoke", "R&B", "Silky dark mid-range  |  Vintage tape warmth  |  Intimate room", VocalCategory::Main, 8, 0, {
        { "macro_style", 54 }, { "macro_intensity", 56 }, { "macro_air", 62 }, { "macro_body", 78 }, { "macro_space", 52 }, { "macro_tune", 50 },
        { "eq_body", 3.0f }, { "eq_presence", 1.2f }, { "comp_amount", 0.56f }, { "sat_drive", 0.48f }, { "sat_mode", 1.0f },
        { "rev_mix", 0.30f }, { "rev_decay", 0.54f }
    });

    addPreset("Summer Walker", "Honey Mist", "R&B", "Warm breathy R&B  |  Soft optical leveling  |  Velvet tail", VocalCategory::Main, 5, 0, {
        { "macro_style", 58 }, { "macro_intensity", 54 }, { "macro_air", 76 }, { "macro_body", 72 }, { "macro_space", 58 }, { "macro_tune", 52 },
        { "eq_body", 2.4f }, { "eq_air", 4.2f }, { "comp_amount", 0.58f }, { "deess_amount", 0.66f }, { "sat_drive", 0.32f },
        { "rev_mix", 0.34f }, { "rev_decay", 0.60f }, { "rev_shimmer", 0.18f }
    });

    addPreset("PARTYNEXTDOOR", "Onyx Afterhours", "R&B", "Moody Toronto tune  |  Filtered lush echoes  |  Midnight synth space", VocalCategory::Main, 6, 0, {
        { "macro_style", 78 }, { "macro_intensity", 68 }, { "macro_air", 66 }, { "macro_body", 68 }, { "macro_space", 74 }, { "macro_tune", 88 },
        { "tune_speed", 0.88f }, { "tune_humanize", 0.20f }, { "sat_drive", 0.42f }, { "sat_mode", 1.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.20f }, { "delay_mix", 0.32f }, { "rev_mix", 0.40f }, { "rev_decay", 0.70f }
    });

    addPreset("Lil Uzi Vert", "Hypernova", "Trap", "Bright futuristic pitch  |  Crisp high-energy cut  |  Wide echo", VocalCategory::Main, 11, 0, {
        { "macro_style", 84 }, { "macro_intensity", 84 }, { "macro_air", 88 }, { "macro_body", 46 }, { "macro_space", 60 }, { "macro_tune", 94 },
        { "found_hpf", 110.0f }, { "tune_speed", 0.95f }, { "tune_humanize", 0.08f }, { "eq_presence", 3.4f }, { "eq_air", 5.6f },
        { "comp_amount", 0.78f }, { "sat_drive", 0.54f }, { "sat_mode", 2.0f }, { "delay_mix", 0.30f }, { "rev_mix", 0.32f }
    });

    addPreset("Kendrick Lamar", "Obsidian Verse", "Hip-Hop", "Razor-dry lyrical punch  |  Surgical 1176 bite  |  Zero mud", VocalCategory::Main, 1, 0, {
        { "macro_style", 48 }, { "macro_intensity", 86 }, { "macro_air", 70 }, { "macro_body", 72 }, { "macro_space", 18 }, { "macro_tune", 12 },
        { "tune_on", 0.0f }, { "eq_mud", -3.4f }, { "eq_presence", 3.5f }, { "comp_amount", 0.84f }, { "comp_ratio", 6.5f },
        { "sat_drive", 0.52f }, { "sat_mode", 0.0f }, { "delay_on", 0.0f }, { "rev_mix", 0.10f }, { "rev_decay", 0.24f }
    });

    addPreset("A$AP Rocky", "Clouded Chrome", "Hip-Hop", "Hazy pitched swagger  |  Tape saturation  |  Wide psychedelic delay", VocalCategory::Main, 7, 0, {
        { "macro_style", 76 }, { "macro_intensity", 74 }, { "macro_air", 66 }, { "macro_body", 70 }, { "macro_space", 66 }, { "macro_tune", 56 },
        { "sat_drive", 0.52f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.18f },
        { "delay_mix", 0.30f }, { "delay_fb", 0.44f }, { "rev_mix", 0.36f }, { "rev_decay", 0.64f }
    });

    addPreset("Tyler The Creator", "Analog Prism", "Hip-Hop", "Warm tape character  |  Vibrant vintage chorus  |  Crisp punch", VocalCategory::Main, 3, 1, {
        { "macro_style", 72 }, { "macro_intensity", 72 }, { "macro_air", 68 }, { "macro_body", 72 }, { "macro_space", 42 }, { "macro_tune", 34 },
        { "sat_drive", 0.58f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.22f }, { "delay_mix", 0.14f }, { "rev_mix", 0.22f }
    });

    addPreset("Lana Del Rey", "Cinematic Veil", "Indie", "Vintage cathedral plate  |  Dreamy golden ribbon warmth", VocalCategory::Main, 8, 1, {
        { "macro_style", 68 }, { "macro_intensity", 50 }, { "macro_air", 72 }, { "macro_body", 74 }, { "macro_space", 88 }, { "macro_tune", 30 },
        { "tune_speed", 0.28f }, { "tune_humanize", 0.82f }, { "eq_body", 2.8f }, { "sat_drive", 0.42f }, { "sat_mode", 1.0f },
        { "delay_mix", 0.24f }, { "rev_mix", 0.52f }, { "rev_decay", 0.84f }, { "rev_shimmer", 0.28f }
    });

    addPreset("Dua Lipa", "Disco Prism", "Pop", "Punchy club vocal  |  Sparkling top shelf  |  Tight stereo double", VocalCategory::Main, 11, 0, {
        { "macro_style", 68 }, { "macro_intensity", 78 }, { "macro_air", 86 }, { "macro_body", 62 }, { "macro_space", 48 }, { "macro_tune", 60 },
        { "eq_presence", 3.0f }, { "eq_air", 5.4f }, { "comp_amount", 0.76f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.18f },
        { "delay_mix", 0.20f }, { "rev_mix", 0.26f }, { "rev_shimmer", 0.20f }
    });

    addPreset("Bruno Mars", "Golden Vintage", "Pop", "Classic 70s console tube  |  Bold dynamic punch  |  Slapback magic", VocalCategory::Main, 2, 0, {
        { "macro_style", 66 }, { "macro_intensity", 78 }, { "macro_air", 78 }, { "macro_body", 70 }, { "macro_space", 44 }, { "macro_tune", 32 },
        { "tune_speed", 0.30f }, { "tune_humanize", 0.80f }, { "sat_drive", 0.56f }, { "sat_mode", 0.0f },
        { "delay_mix", 0.22f }, { "delay_div", 4.0f }, { "rev_mix", 0.26f }, { "rev_decay", 0.46f }
    });

    addPreset("Adele", "Grand Cathedral", "Pop", "Rich orchestral body  |  Uncompressed breath  |  Majestic concert hall", VocalCategory::Main, 0, 0, {
        { "macro_style", 54 }, { "macro_intensity", 60 }, { "macro_air", 74 }, { "macro_body", 78 }, { "macro_space", 72 }, { "macro_tune", 24 },
        { "tune_speed", 0.22f }, { "tune_humanize", 0.88f }, { "eq_body", 3.0f }, { "comp_amount", 0.52f }, { "sat_drive", 0.34f },
        { "rev_mix", 0.42f }, { "rev_decay", 0.76f }, { "rev_shimmer", 0.18f }
    });

    addPreset("Bad Bunny", "Solar Fuego", "Latin/Trap", "Thick baritone presence  |  Tight modern tune  |  Rhythmic 1/8 delay", VocalCategory::Main, 4, 0, {
        { "macro_style", 74 }, { "macro_intensity", 80 }, { "macro_air", 76 }, { "macro_body", 76 }, { "macro_space", 52 }, { "macro_tune", 84 },
        { "tune_speed", 0.84f }, { "eq_body", 2.8f }, { "eq_presence", 2.8f }, { "comp_amount", 0.76f }, { "sat_drive", 0.48f },
        { "delay_mix", 0.24f }, { "delay_div", 1.0f }, { "rev_mix", 0.28f }
    });

    addPreset("Justin Bieber", "Crystal Pop", "Pop", "Effortless silky pop sheen  |  Smooth pitch polish  |  Clean air", VocalCategory::Main, 7, 1, {
        { "macro_style", 62 }, { "macro_intensity", 66 }, { "macro_air", 84 }, { "macro_body", 58 }, { "macro_space", 52 }, { "macro_tune", 68 },
        { "eq_air", 5.0f }, { "comp_amount", 0.64f }, { "sat_drive", 0.30f }, { "delay_mix", 0.20f }, { "rev_mix", 0.28f }, { "rev_shimmer", 0.22f }
    });

    addPreset("Rihanna", "Diamond Gloss", "Pop/R&B", "Commanding forward vocal  |  Rich harmonics  |  Wide glossy halo", VocalCategory::Main, 11, 0, {
        { "macro_style", 70 }, { "macro_intensity", 78 }, { "macro_air", 82 }, { "macro_body", 66 }, { "macro_space", 56 }, { "macro_tune", 62 },
        { "eq_presence", 3.0f }, { "eq_air", 4.8f }, { "comp_amount", 0.74f }, { "sat_drive", 0.46f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.14f },
        { "delay_mix", 0.24f }, { "rev_mix", 0.32f }
    });

    // Iconic Indian / Bollywood / Punjabi Vocal Chains
    addPreset("Arijit Singh", "Soul Sanctum", "Bollywood", "Silky tube emotion  |  Velvet low-mids  |  Lush orchestral hall", VocalCategory::Main, 9, 0, {
        { "macro_style", 62 }, { "macro_intensity", 58 }, { "macro_air", 78 }, { "macro_body", 74 }, { "macro_space", 74 }, { "macro_tune", 44 },
        { "tune_speed", 0.42f }, { "tune_humanize", 0.72f }, { "eq_body", 2.4f }, { "eq_presence", 1.8f }, { "eq_air", 4.4f },
        { "comp_amount", 0.56f }, { "sat_drive", 0.34f }, { "sat_warmth", 0.78f }, { "sat_mode", 0.0f },
        { "delay_mix", 0.22f }, { "delay_duck", 0.78f }, { "rev_mix", 0.42f }, { "rev_decay", 0.74f }, { "rev_shimmer", 0.26f }
    });

    addPreset("AP Dhillon", "Midnight Synth", "Punjabi", "Retro synthwave gloss  |  Crisp melodic tune  |  Wide chorus echo", VocalCategory::Main, 6, 0, {
        { "macro_style", 76 }, { "macro_intensity", 72 }, { "macro_air", 82 }, { "macro_body", 58 }, { "macro_space", 70 }, { "macro_tune", 82 },
        { "tune_speed", 0.82f }, { "tune_humanize", 0.26f }, { "eq_air", 4.8f }, { "comp_amount", 0.68f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.20f }, { "delay_mix", 0.30f }, { "rev_mix", 0.38f }, { "rev_decay", 0.66f }, { "rev_shimmer", 0.28f }
    });

    addPreset("Diljit Dosanjh", "Solar Anthem", "Punjabi", "Bold arena vocal punch  |  Golden tube shine  |  Crisp presence", VocalCategory::Main, 7, 1, {
        { "macro_style", 70 }, { "macro_intensity", 82 }, { "macro_air", 80 }, { "macro_body", 72 }, { "macro_space", 52 }, { "macro_tune", 66 },
        { "eq_body", 2.2f }, { "eq_presence", 3.0f }, { "eq_air", 4.6f }, { "comp_amount", 0.76f }, { "sat_drive", 0.46f },
        { "delay_mix", 0.22f }, { "rev_mix", 0.30f }, { "rev_decay", 0.56f }
    });

    addPreset("King", "Royal Mirage", "Indian Pop", "Modern glossy R&B-pop vocal  |  Smooth air  |  Ducking throw delay", VocalCategory::Main, 2, 0, {
        { "macro_style", 68 }, { "macro_intensity", 70 }, { "macro_air", 84 }, { "macro_body", 62 }, { "macro_space", 58 }, { "macro_tune", 74 },
        { "eq_air", 5.0f }, { "comp_amount", 0.66f }, { "delay_mix", 0.26f }, { "delay_duck", 0.76f }, { "rev_mix", 0.32f }, { "rev_shimmer", 0.22f }
    });

    addPreset("Divine", "Gully Iron", "Hip-Hop", "Hard Mumbai rap punch  |  Aggressive FET bite  |  Zero wash", VocalCategory::Main, 4, 0, {
        { "macro_style", 52 }, { "macro_intensity", 90 }, { "macro_air", 72 }, { "macro_body", 76 }, { "macro_space", 16 }, { "macro_tune", 10 },
        { "tune_on", 0.0f }, { "eq_body", 2.4f }, { "eq_presence", 4.0f }, { "comp_amount", 0.88f }, { "comp_ratio", 7.0f },
        { "sat_drive", 0.64f }, { "sat_mode", 0.0f }, { "delay_on", 0.0f }, { "rev_mix", 0.08f }
    });

    addPreset("Prateek Kuhad", "Amber Acoustic", "Indie", "Intimate organic ribbon tone  |  Delicate room air  |  Warm tape", VocalCategory::Main, 0, 1, {
        { "macro_style", 46 }, { "macro_intensity", 44 }, { "macro_air", 72 }, { "macro_body", 70 }, { "macro_space", 48 }, { "macro_tune", 22 },
        { "tune_speed", 0.20f }, { "tune_humanize", 0.88f }, { "sat_drive", 0.32f }, { "sat_mode", 1.0f },
        { "delay_mix", 0.12f }, { "rev_mix", 0.28f }, { "rev_decay", 0.52f }
    });

    addPreset("Tame Impala", "Astral Phaser", "Psych", "Dreamy psychedelic tape  |  Lush chorus swirl  |  Infinite echo halo", VocalCategory::Main, 2, 2, {
        { "macro_style", 90 }, { "macro_intensity", 64 }, { "macro_air", 74 }, { "macro_body", 56 }, { "macro_space", 90 }, { "macro_tune", 42 },
        { "sat_drive", 0.54f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.42f }, { "chorus_depth", 0.72f },
        { "delay_mix", 0.42f }, { "delay_fb", 0.58f }, { "rev_mix", 0.50f }, { "rev_decay", 0.82f }, { "rev_shimmer", 0.34f }
    });

    addPreset("Coldplay", "Skyline Shimmer", "Alt Rock", "Anthemic wide stadium reverb  |  Silky shimmer halo  |  Warm chest", VocalCategory::Main, 5, 1, {
        { "macro_style", 66 }, { "macro_intensity", 64 }, { "macro_air", 80 }, { "macro_body", 68 }, { "macro_space", 82 }, { "macro_tune", 36 },
        { "rev_mix", 0.48f }, { "rev_decay", 0.80f }, { "rev_shimmer", 0.42f }, { "delay_mix", 0.28f }
    });

    addPreset("Ed Sheeran", "Acoustic Hearth", "Pop", "Natural forward clarity  |  Subtle warmth  |  Tight room glue", VocalCategory::Main, 4, 1, {
        { "macro_style", 48 }, { "macro_intensity", 60 }, { "macro_air", 74 }, { "macro_body", 68 }, { "macro_space", 36 }, { "macro_tune", 28 },
        { "tune_speed", 0.26f }, { "tune_humanize", 0.84f }, { "comp_amount", 0.60f }, { "sat_drive", 0.30f }, { "rev_mix", 0.22f }, { "rev_decay", 0.40f }
    });

    addPreset("Eminem", "Razor Double", "Hip-Hop", "Hyper-articulate rap cut  |  Fast FET slam  |  Classic subtle micro-double", VocalCategory::Main, 9, 0, {
        { "macro_style", 64 }, { "macro_intensity", 92 }, { "macro_air", 78 }, { "macro_body", 64 }, { "macro_space", 22 }, { "macro_tune", 0 },
        { "tune_on", 0.0f }, { "eq_presence", 4.4f }, { "comp_amount", 0.88f }, { "comp_ratio", 8.0f }, { "sat_drive", 0.58f },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.20f }, { "dbl_detune", 0.22f }, { "rev_mix", 0.12f }
    });

    // =========================================================================
    // B. 15 DEDICATED AD-LIB PRESETS (Radio, Throw, Auto-Pan, Shimmer, Hype)
    // =========================================================================
    addPreset("Travis Ad-Lib", "Astral Throw", "Ad-Lib", "Wide ping-pong 1/8D throw  |  Hard autotune  |  Shimmer orbit", VocalCategory::Adlib, 1, 0, {
        { "macro_style", 90 }, { "macro_intensity", 82 }, { "macro_air", 76 }, { "macro_body", 34 }, { "macro_space", 88 }, { "macro_tune", 98 },
        { "found_hpf", 180.0f }, { "tune_speed", 0.99f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.42f }, { "adlib_pan_depth", 0.55f }, { "adlib_pan_rate", 0.65f },
        { "delay_mix", 0.54f }, { "delay_fb", 0.62f }, { "delay_div", 2.0f }, { "rev_mix", 0.56f }, { "rev_decay", 0.82f }, { "rev_shimmer", 0.48f }, { "stereo_width", 1.45f }
    });

    addPreset("Radio Megaphone", "Vintage Vox", "Ad-Lib", "Classic telephone bandpass  |  Tube megaphone crunch  |  Slap echo", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 88 }, { "macro_intensity", 84 }, { "macro_air", 32 }, { "macro_body", 20 }, { "macro_space", 54 }, { "macro_tune", 70 },
        { "found_hpf", 240.0f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.92f }, { "adlib_pan_depth", 0.25f },
        { "sat_drive", 0.74f }, { "sat_mode", 0.0f }, { "delay_mix", 0.36f }, { "delay_div", 1.0f }, { "rev_mix", 0.30f }
    });

    addPreset("Telephone Throw", "Hotline Echo", "Ad-Lib", "Crisp lo-fi phone filter  |  Long quarter-note ping-pong tails", VocalCategory::Adlib, 6, 0, {
        { "macro_style", 84 }, { "macro_intensity", 74 }, { "macro_air", 28 }, { "macro_body", 18 }, { "macro_space", 76 }, { "macro_tune", 80 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.88f }, { "delay_mix", 0.52f }, { "delay_fb", 0.58f }, { "delay_div", 0.0f }, { "rev_mix", 0.40f }
    });

    addPreset("Carti Vamp Ad-Lib", "Crimson Echo", "Ad-Lib", "Hyper-driven screech presence  |  Fast pan  |  Huge dark cave", VocalCategory::Adlib, 4, 3, {
        { "macro_style", 95 }, { "macro_intensity", 96 }, { "macro_air", 84 }, { "macro_body", 28 }, { "macro_space", 82 }, { "macro_tune", 98 },
        { "found_hpf", 210.0f }, { "tune_speed", 0.99f }, { "tune_formant", 0.30f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.35f }, { "adlib_pan_depth", 0.75f }, { "adlib_pan_rate", 1.2f },
        { "sat_drive", 0.86f }, { "sat_mode", 2.0f }, { "delay_mix", 0.48f }, { "delay_fb", 0.55f }, { "rev_mix", 0.48f }, { "rev_decay", 0.78f }
    });

    addPreset("Lunar Orbit", "Swirling Halo", "Ad-Lib", "Hypnotic stereo auto-pan  |  Ethereal octave shimmer  |  Floating mist", VocalCategory::Adlib, 9, 0, {
        { "macro_style", 92 }, { "macro_intensity", 64 }, { "macro_air", 88 }, { "macro_body", 32 }, { "macro_space", 92 }, { "macro_tune", 78 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.25f }, { "adlib_pan_depth", 0.88f }, { "adlib_pan_rate", 0.45f },
        { "harm_on", 1.0f }, { "harm_mix", 0.32f }, { "harm_mode", 1.0f }, { "rev_mix", 0.62f }, { "rev_decay", 0.88f }, { "rev_shimmer", 0.65f }, { "stereo_width", 1.6f }
    });

    addPreset("Whisper Ghost", "Shadow Breath", "Ad-Lib", "Ultra-airy whispered ad-lib  |  Wide chorus  |  Soft cathedral", VocalCategory::Adlib, 7, 0, {
        { "macro_style", 76 }, { "macro_intensity", 52 }, { "macro_air", 96 }, { "macro_body", 24 }, { "macro_space", 84 }, { "macro_tune", 48 },
        { "found_hpf", 220.0f }, { "eq_air", 8.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.48f }, { "rev_mix", 0.58f }, { "rev_decay", 0.84f }, { "rev_shimmer", 0.52f }
    });

    addPreset("Hype Wide Shout", "Arena Callout", "Ad-Lib", "Big stereo hype double  |  Punchy limiter  |  Stadium slapback", VocalCategory::Adlib, 2, 0, {
        { "macro_style", 78 }, { "macro_intensity", 90 }, { "macro_air", 78 }, { "macro_body", 52 }, { "macro_space", 68 }, { "macro_tune", 40 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.68f }, { "dbl_width", 1.0f }, { "comp_amount", 0.85f }, { "delay_mix", 0.34f }, { "delay_div", 4.0f }, { "rev_mix", 0.42f }
    });

    addPreset("Submerged Cave", "Abyssal Ad-Lib", "Ad-Lib", "Dark underwater tone  |  Deep sub octave  |  Massive cavern tail", VocalCategory::Adlib, 3, 0, {
        { "macro_style", 88 }, { "macro_intensity", 66 }, { "macro_air", 18 }, { "macro_body", 82 }, { "macro_space", 92 }, { "macro_tune", 84 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.58f }, { "harm_on", 1.0f }, { "harm_mix", 0.44f }, { "harm_mode", 0.0f },
        { "eq_air", -4.5f }, { "rev_mix", 0.66f }, { "rev_decay", 0.90f }, { "rev_shimmer", 0.12f }
    });

    addPreset("Ping-Pong Spark", "1/8 Bounce", "Ad-Lib", "Tight stereo L-R bounce  |  Clean tucked lead-safe EQ", VocalCategory::Adlib, 5, 0, {
        { "macro_style", 74 }, { "macro_intensity", 72 }, { "macro_air", 82 }, { "macro_body", 36 }, { "macro_space", 78 }, { "macro_tune", 76 },
        { "found_hpf", 170.0f }, { "delay_mix", 0.56f }, { "delay_fb", 0.54f }, { "delay_div", 1.0f }, { "delay_pingpong", 1.0f }, { "rev_mix", 0.34f }
    });

    addPreset("Neon Dimension", "80s Chorus Ad-Lib", "Ad-Lib", "Lush 4-voice Dimension chorus  |  Bright pop echo", VocalCategory::Adlib, 10, 1, {
        { "macro_style", 82 }, { "macro_intensity", 66 }, { "macro_air", 86 }, { "macro_body", 44 }, { "macro_space", 74 }, { "macro_tune", 72 },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.65f }, { "chorus_depth", 0.78f }, { "delay_mix", 0.36f }, { "rev_mix", 0.42f }, { "rev_shimmer", 0.30f }
    });

    addPreset("Siren Backing", "Celestial Choir", "Ad-Lib", "High-octave + fifth angelic shimmer  |  Dreamy floating mist", VocalCategory::Adlib, 9, 2, {
        { "macro_style", 94 }, { "macro_intensity", 60 }, { "macro_air", 92 }, { "macro_body", 38 }, { "macro_space", 94 }, { "macro_tune", 82 },
        { "harm_on", 1.0f }, { "harm_mix", 0.55f }, { "harm_mode", 2.0f }, { "rev_mix", 0.68f }, { "rev_decay", 0.90f }, { "rev_shimmer", 0.72f }
    });

    addPreset("Street Slapback", "Raw Corner", "Ad-Lib", "Gritty hip-hop slapback ad-lib  |  Fast punch  |  Wide edges", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 68 }, { "macro_intensity", 86 }, { "macro_air", 66 }, { "macro_body", 58 }, { "macro_space", 44 }, { "macro_tune", 20 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.38f }, { "sat_drive", 0.62f }, { "delay_mix", 0.40f }, { "delay_div", 4.0f }, { "rev_mix", 0.22f }
    });

    addPreset("Bollywood Ethereal", "Aalap Mist", "Ad-Lib", "Floating classical backing  |  Velvet shimmer  |  Wide panning", VocalCategory::Adlib, 9, 0, {
        { "macro_style", 82 }, { "macro_intensity", 54 }, { "macro_air", 86 }, { "macro_body", 52 }, { "macro_space", 90 }, { "macro_tune", 50 },
        { "adlib_on", 1.0f }, { "adlib_pan_depth", 0.48f }, { "adlib_pan_rate", 0.30f },
        { "delay_mix", 0.40f }, { "delay_fb", 0.52f }, { "rev_mix", 0.64f }, { "rev_decay", 0.88f }, { "rev_shimmer", 0.56f }
    });

    addPreset("Midnight Radio", "Lo-Fi Static", "Ad-Lib", "Warm tape filtered ad-lib  |  Subtle swirl  |  Nostalgic bloom", VocalCategory::Adlib, 8, 0, {
        { "macro_style", 80 }, { "macro_intensity", 64 }, { "macro_air", 34 }, { "macro_body", 48 }, { "macro_space", 68 }, { "macro_tune", 68 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.74f }, { "sat_drive", 0.58f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.32f }, { "rev_mix", 0.44f }
    });

    addPreset("1/16 Stutter Throw", "Kinetic Echo", "Ad-Lib", "Fast 1/16 rhythmic trap bounce  |  Crisp filtered presence", VocalCategory::Adlib, 1, 0, {
        { "macro_style", 86 }, { "macro_intensity", 80 }, { "macro_air", 80 }, { "macro_body", 38 }, { "macro_space", 72 }, { "macro_tune", 92 },
        { "delay_mix", 0.52f }, { "delay_fb", 0.60f }, { "delay_div", 3.0f }, { "delay_pingpong", 1.0f }, { "rev_mix", 0.34f }
    });

    // =========================================================================
    // C. 12 DEDICATED VOCAL DOUBLE & HARMONY STACK PRESETS
    // =========================================================================
    addPreset("Pop Wide Double", "Stereo Silk", "Double", "Ultra-wide L/R chorus stack  |  Clean center pocket for lead", VocalCategory::Double, 2, 1, {
        { "macro_style", 72 }, { "macro_intensity", 68 }, { "macro_air", 86 }, { "macro_body", 48 }, { "macro_space", 54 }, { "macro_tune", 76 },
        { "found_hpf", 130.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.88f }, { "dbl_detune", 0.42f }, { "dbl_width", 1.0f },
        { "comp_amount", 0.74f }, { "rev_mix", 0.32f }, { "stereo_width", 1.55f }
    });

    addPreset("Tight Studio Stack", "Micro Unison", "Double", "Precision subtle detune  |  Zero phase wash  |  Thick hook glue", VocalCategory::Double, 6, 0, {
        { "macro_style", 58 }, { "macro_intensity", 72 }, { "macro_air", 78 }, { "macro_body", 60 }, { "macro_space", 34 }, { "macro_tune", 72 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.72f }, { "dbl_detune", 0.24f }, { "dbl_width", 0.85f }, { "comp_amount", 0.72f }, { "rev_mix", 0.20f }
    });

    addPreset("R&B Velvet Double", "Warm Satin Stack", "Double", "Lush warm R&B backing layers  |  Tube sheen  |  Soft chorus", VocalCategory::Double, 3, 0, {
        { "macro_style", 68 }, { "macro_intensity", 58 }, { "macro_air", 70 }, { "macro_body", 72 }, { "macro_space", 62 }, { "macro_tune", 62 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.84f }, { "dbl_detune", 0.38f }, { "dbl_width", 0.95f },
        { "sat_drive", 0.44f }, { "sat_mode", 0.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.24f }, { "rev_mix", 0.38f }
    });

    addPreset("Sub-Octave Double", "Obsidian Chest", "Double", "Deep -12st sub octave + wide stereo double  |  Massive hook weight", VocalCategory::Double, 1, 0, {
        { "macro_style", 84 }, { "macro_intensity", 78 }, { "macro_air", 62 }, { "macro_body", 84 }, { "macro_space", 50 }, { "macro_tune", 86 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.76f }, { "dbl_width", 0.92f },
        { "harm_on", 1.0f }, { "harm_mix", 0.56f }, { "harm_mode", 0.0f }, { "rev_mix", 0.30f }
    });

    addPreset("Angelic High Octave", "Celestial Layer", "Double", "+12st silky upper octave shimmer  |  Wide dreamy stereo halo", VocalCategory::Double, 4, 1, {
        { "macro_style", 86 }, { "macro_intensity", 62 }, { "macro_air", 94 }, { "macro_body", 38 }, { "macro_space", 78 }, { "macro_tune", 74 },
        { "found_hpf", 150.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.78f }, { "dbl_width", 1.0f },
        { "harm_on", 1.0f }, { "harm_mix", 0.58f }, { "harm_mode", 1.0f }, { "rev_mix", 0.48f }, { "rev_shimmer", 0.46f }
    });

    addPreset("Gospel Stereo Choir", "Cathedral Ensemble", "Double", "Full Octave Stack (-12/+12) + Wide Double + Chorus + Hall", VocalCategory::Double, 5, 1, {
        { "macro_style", 92 }, { "macro_intensity", 72 }, { "macro_air", 84 }, { "macro_body", 72 }, { "macro_space", 84 }, { "macro_tune", 66 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.92f }, { "dbl_detune", 0.58f }, { "dbl_width", 1.0f },
        { "harm_on", 1.0f }, { "harm_mix", 0.52f }, { "harm_mode", 3.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.38f }, { "rev_mix", 0.54f }, { "rev_decay", 0.80f }, { "rev_shimmer", 0.38f }, { "stereo_width", 1.65f }
    });

    addPreset("Trap Hook Double", "Wide Auto-Stack", "Double", "Hard-tuned wide stereo hook layer  |  Crispy top  |  Ping-pong bed", VocalCategory::Double, 10, 0, {
        { "macro_style", 84 }, { "macro_intensity", 84 }, { "macro_air", 84 }, { "macro_body", 50 }, { "macro_space", 66 }, { "macro_tune", 96 },
        { "tune_speed", 0.97f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.88f }, { "dbl_detune", 0.46f }, { "dbl_width", 1.0f },
        { "delay_mix", 0.30f }, { "rev_mix", 0.36f }
    });

    addPreset("Indie Tape Double", "Analog Chorus Bed", "Double", "Lo-fi warm tape unison  |  Organic pitch drift  |  Cozy width", VocalCategory::Double, 0, 1, {
        { "macro_style", 70 }, { "macro_intensity", 58 }, { "macro_air", 64 }, { "macro_body", 68 }, { "macro_space", 56 }, { "macro_tune", 34 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.80f }, { "dbl_detune", 0.52f }, { "sat_drive", 0.54f }, { "sat_mode", 1.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.32f }, { "rev_mix", 0.34f }
    });

    addPreset("Astral Fifth Stack", "Anthem Harmony", "Double", "Epic +7 semitone fifth harmony + wide stereo double", VocalCategory::Double, 9, 0, {
        { "macro_style", 88 }, { "macro_intensity", 74 }, { "macro_air", 82 }, { "macro_body", 58 }, { "macro_space", 72 }, { "macro_tune", 80 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.74f }, { "harm_on", 1.0f }, { "harm_mix", 0.54f }, { "harm_mode", 2.0f },
        { "rev_mix", 0.44f }, { "rev_decay", 0.72f }, { "rev_shimmer", 0.34f }
    });

    addPreset("Whisper L/R Backing", "Airy Side Pocket", "Double", "High-passed silky whisper sides  |  Zero clash with center vocal", VocalCategory::Double, 7, 0, {
        { "macro_style", 74 }, { "macro_intensity", 54 }, { "macro_air", 96 }, { "macro_body", 20 }, { "macro_space", 60 }, { "macro_tune", 58 },
        { "found_hpf", 220.0f }, { "eq_air", 7.6f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.94f }, { "dbl_detune", 0.44f }, { "dbl_width", 1.0f },
        { "deess_amount", 0.78f }, { "rev_mix", 0.36f }, { "stereo_width", 1.6f }
    });

    addPreset("Octave Anthem Wall", "Full Dual-Octave", "Double", "Huge chorus wall combining sub-octave + high-octave + wide double", VocalCategory::Double, 7, 1, {
        { "macro_style", 90 }, { "macro_intensity", 84 }, { "macro_air", 86 }, { "macro_body", 74 }, { "macro_space", 70 }, { "macro_tune", 82 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.86f }, { "harm_on", 1.0f }, { "harm_mix", 0.62f }, { "harm_mode", 3.0f },
        { "sat_drive", 0.50f }, { "sat_mode", 2.0f }, { "rev_mix", 0.42f }, { "rev_shimmer", 0.32f }
    });

    addPreset("Dreamy Chorus Double", "Nebula Unison", "Double", "Silky BBD Dimension chorus + wide micro-detune + soft delay", VocalCategory::Double, 6, 0, {
        { "macro_style", 82 }, { "macro_intensity", 62 }, { "macro_air", 84 }, { "macro_body", 56 }, { "macro_space", 76 }, { "macro_tune", 68 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.78f }, { "dbl_detune", 0.48f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.52f }, { "chorus_depth", 0.68f }, { "delay_mix", 0.28f }, { "rev_mix", 0.46f }
    });
}

const VocalPreset& PresetManager::getPreset(int index) const
{
    const int safe = juce::jlimit(0, std::max(0, static_cast<int>(presets.size()) - 1), index);
    return presets[static_cast<size_t>(safe)];
}

int PresetManager::findPresetIndexById(const juce::String& id) const
{
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        if (presets[static_cast<size_t>(i)].id == id)
            return i;
    return -1;
}

int PresetManager::findBestMatchByArtist(const juce::String& query) const
{
    const juce::String q = query.trim().toLowerCase();
    if (q.isEmpty()) return -1;

    // 1. Exact artist match
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        if (presets[static_cast<size_t>(i)].artist.toLowerCase() == q)
            return i;

    // 2. Prefix match on artist
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        if (presets[static_cast<size_t>(i)].artist.toLowerCase().startsWith(q))
            return i;

    // 3. Substring match on artist or scroll name
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
    {
        const auto& p = presets[static_cast<size_t>(i)];
        if (p.artist.toLowerCase().contains(q) || p.scrollName.toLowerCase().contains(q))
            return i;
    }
    return -1;
}

std::vector<int> PresetManager::searchPresets(const juce::String& query, VocalCategory catFilter) const
{
    const juce::String q = query.trim().toLowerCase();
    std::vector<int> result;

    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
    {
        const auto& p = presets[static_cast<size_t>(i)];
        if (catFilter != VocalCategory::All)
        {
            if (catFilter == VocalCategory::User)
            {
                if (!p.isUserPreset && !p.isConjured) continue;
            }
            else if (p.category != catFilter)
            {
                continue;
            }
        }

        if (q.isEmpty() ||
            p.artist.toLowerCase().contains(q) ||
            p.scrollName.toLowerCase().contains(q) ||
            p.genre.toLowerCase().contains(q) ||
            p.tagline.toLowerCase().contains(q))
        {
            result.push_back(i);
        }
    }
    return result;
}

void PresetManager::applyPreset(int index, juce::AudioProcessorValueTreeState& apvts)
{
    if (presets.empty()) return;
    currentIndex = juce::jlimit(0, static_cast<int>(presets.size()) - 1, index);
    const auto& preset = presets[static_cast<size_t>(currentIndex)];

    for (const auto& kv : preset.params)
    {
        if (auto* param = apvts.getParameter(kv.first))
        {
            const float norm = param->convertTo0to1(kv.second);
            param->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, norm));
        }
    }
}

int PresetManager::conjureAndApplyArtist(const juce::String& artistName,
                                         VocalCategory modeHint,
                                         juce::AudioProcessorValueTreeState& apvts)
{
    const juce::String clean = artistName.trim();
    if (clean.isEmpty())
        return currentIndex;

    // If an exact/strong match exists in the Grimoire, load it directly!
    const int exactIdx = findBestMatchByArtist(clean);
    if (exactIdx >= 0)
    {
        const auto& match = presets[static_cast<size_t>(exactIdx)];
        if (match.artist.equalsIgnoreCase(clean) ||
            (clean.length() >= 4 && match.artist.toLowerCase().contains(clean.toLowerCase())))
        {
            applyPreset(exactIdx, apvts);
            return exactIdx;
        }
    }

    // Deterministic Arcane Artist Conjurer: crafts a musically balanced custom chain for ANY artist name!
    uint32_t h = 2166136261u;
    const juce::String lower = clean.toLowerCase();
    for (int i = 0; i < lower.length(); ++i)
    {
        h ^= static_cast<uint32_t>(lower[i]);
        h *= 16777619u;
    }

    auto rng = [&](uint32_t salt, float lo, float hi) -> float
    {
        uint32_t x = h ^ (salt * 2654435761u);
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
        const float u = static_cast<float>(x & 0xFFFFu) / 65535.0f;
        return lo + u * (hi - lo);
    };

    // Smart acoustic hint detection from artist/style keywords
    const bool hintTrap   = lower.contains("lil ") || lower.contains("young ") || lower.contains("trap") || lower.contains("metro") || lower.contains("gunna") || lower.contains("21 ") || lower.contains("migos");
    const bool hintRock   = lower.contains("rock") || lower.contains("metal") || lower.contains("punk") || lower.contains("kurt") || lower.contains("linkin") || lower.contains("radiohead");
    const bool hintBallad = lower.contains("shreya") || lower.contains("atif") || lower.contains("sonu") || lower.contains("singh") || lower.contains("soul") || lower.contains("sam ") || lower.contains("celine");
    const bool hintAdlib  = (modeHint == VocalCategory::Adlib) || lower.contains("adlib") || lower.contains("ad-lib") || lower.contains("radio");
    const bool hintDouble = (modeHint == VocalCategory::Double) || lower.contains("double") || lower.contains("choir") || lower.contains("stack");

    const int root  = static_cast<int>(h % 12u);
    const int scale = (hintBallad || ((h >> 4) & 1u) == 0u) ? 0 : 1;

    float tuneVal  = hintTrap ? rng(1, 86.0f, 97.0f) : (hintRock ? rng(1, 18.0f, 44.0f) : rng(1, 46.0f, 82.0f));
    float airVal   = rng(2, 64.0f, 92.0f);
    float bodyVal  = rng(3, 48.0f, 78.0f);
    float intenVal = hintRock ? rng(4, 74.0f, 90.0f) : rng(4, 54.0f, 82.0f);
    float spaceVal = hintBallad ? rng(5, 62.0f, 84.0f) : rng(5, 36.0f, 76.0f);
    float styleVal = rng(6, 52.0f, 88.0f);

    static const char* kScrolls[6] = { "Arcane Signature", "Astral Halo", "Obsidian Aura", "Celestial Chain", "Velvet Flame", "Nebula Voice" };
    VocalPreset custom;
    custom.id = "conjured_" + clean.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789") + "_" + juce::String(h % 9999u);
    custom.artist = clean.toUpperCase();
    custom.scrollName = kScrolls[(h >> 8) % 6u];
    custom.genre = hintAdlib ? "Conjured Ad-Lib" : (hintDouble ? "Conjured Double" : "Conjured Artist");
    custom.tagline = "Custom Vocal Alchemy chain conjured for " + clean;
    custom.category = hintAdlib ? VocalCategory::Adlib : (hintDouble ? VocalCategory::Double : VocalCategory::Main);
    custom.isConjured = true;
    custom.keyRoot = root;
    custom.scaleType = scale;
    custom.params = makeDefaultParams();

    custom.params["vocal_mode"] = hintAdlib ? 1.0f : (hintDouble ? 2.0f : 0.0f);
    custom.params["key_root"] = static_cast<float>(root);
    custom.params["key_scale"] = static_cast<float>(scale);

    custom.params["macro_style"] = styleVal;
    custom.params["macro_intensity"] = intenVal;
    custom.params["macro_air"] = airVal;
    custom.params["macro_body"] = bodyVal;
    custom.params["macro_space"] = spaceVal;
    custom.params["macro_tune"] = tuneVal;

    custom.params["tune_speed"] = tuneVal * 0.01f;
    custom.params["tune_humanize"] = juce::jlimit(0.08f, 0.80f, 1.0f - tuneVal * 0.0085f);
    custom.params["eq_body"] = (bodyVal - 50.0f) * 0.09f;
    custom.params["eq_air"] = (airVal - 30.0f) * 0.085f;
    custom.params["comp_amount"] = juce::jlimit(0.42f, 0.84f, intenVal * 0.009f);
    custom.params["sat_drive"] = juce::jlimit(0.24f, 0.72f, intenVal * 0.0072f);
    custom.params["sat_mode"] = hintRock ? 0.0f : (hintTrap ? 2.0f : 1.0f);
    custom.params["delay_mix"] = juce::jlimit(0.14f, 0.48f, spaceVal * 0.0046f);
    custom.params["rev_mix"] = juce::jlimit(0.18f, 0.56f, spaceVal * 0.0058f);
    custom.params["rev_decay"] = juce::jlimit(0.36f, 0.82f, spaceVal * 0.0085f);
    custom.params["rev_shimmer"] = juce::jlimit(0.10f, 0.45f, styleVal * 0.0042f);

    if (hintAdlib)
    {
        custom.params["adlib_on"] = 1.0f;
        custom.params["adlib_radio"] = rng(9, 0.35f, 0.75f);
        custom.params["adlib_pan_depth"] = rng(10, 0.35f, 0.75f);
        custom.params["delay_mix"] = 0.46f;
        custom.params["rev_mix"] = 0.48f;
    }
    if (hintDouble)
    {
        custom.params["dbl_on"] = 1.0f;
        custom.params["dbl_mix"] = 0.84f;
        custom.params["dbl_detune"] = rng(11, 0.32f, 0.56f);
        custom.params["dbl_width"] = 0.96f;
        custom.params["stereo_width"] = 1.50f;
    }

    presets.insert(presets.begin(), std::move(custom));
    applyPreset(0, apvts);
    return 0;
}

juce::File PresetManager::getUserPresetsDirectory() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("Prateek Audio")
                   .getChildFile("Vocal Alchemy")
                   .getChildFile("Presets");
    dir.createDirectory();
    return dir;
}

int PresetManager::saveUserPreset(const juce::String& artistOrTitle,
                                  const juce::String& subtitle,
                                  VocalCategory category,
                                  juce::AudioProcessorValueTreeState& apvts)
{
    const juce::String cleanName = artistOrTitle.trim().isNotEmpty() ? artistOrTitle.trim() : "Custom Alchemy";
    VocalPreset userP;
    userP.id = "user_" + cleanName.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789")
               + "_" + juce::String(juce::Time::currentTimeMillis() % 100000);
    userP.artist = cleanName.toUpperCase();
    userP.scrollName = subtitle.trim().isNotEmpty() ? subtitle.trim() : "User Scroll";
    userP.genre = "User";
    userP.tagline = "Saved custom Vocal Alchemy preset";
    userP.category = (category == VocalCategory::All || category == VocalCategory::User) ? VocalCategory::Main : category;
    userP.isUserPreset = true;

    auto stateTree = apvts.copyState();
    for (int i = 0; i < stateTree.getNumChildren(); ++i)
    {
        auto child = stateTree.getChild(i);
        const auto pid = child.getProperty("id").toString();
        const float val = static_cast<float>(child.getProperty("value", 0.0f));
        if (pid.isNotEmpty())
            userP.params[pid] = val;
    }
    userP.keyRoot = static_cast<int>(std::round(userP.params["key_root"]));
    userP.scaleType = static_cast<int>(std::round(userP.params["key_scale"]));

    // Save to XML file on disk
    auto xml = std::make_unique<juce::XmlElement>("VocalAlchemyPreset");
    xml->setAttribute("id", userP.id);
    xml->setAttribute("artist", userP.artist);
    xml->setAttribute("scrollName", userP.scrollName);
    xml->setAttribute("category", static_cast<int>(userP.category));
    xml->setAttribute("keyRoot", userP.keyRoot);
    xml->setAttribute("scaleType", userP.scaleType);

    auto* paramsXml = xml->createNewChildElement("Params");
    for (const auto& kv : userP.params)
        paramsXml->setAttribute(kv.first, static_cast<double>(kv.second));

    auto targetFile = getUserPresetsDirectory().getChildFile(userP.id + ".vapreset");
    xml->writeTo(targetFile);

    presets.insert(presets.begin(), std::move(userP));
    currentIndex = 0;
    return 0;
}

void PresetManager::loadUserPresetsFromDisk()
{
    auto dir = getUserPresetsDirectory();
    if (!dir.isDirectory()) return;

    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.vapreset");
    for (const auto& f : files)
    {
        auto xml = juce::XmlDocument::parse(f);
        if (!xml || !xml->hasTagName("VocalAlchemyPreset")) continue;

        VocalPreset p;
        p.id = xml->getStringAttribute("id", f.getFileNameWithoutExtension());
        p.artist = xml->getStringAttribute("artist", "USER PRESET").toUpperCase();
        p.scrollName = xml->getStringAttribute("scrollName", "User Scroll");
        p.genre = "User";
        p.tagline = "Saved user Vocal Alchemy preset";
        p.category = static_cast<VocalCategory>(xml->getIntAttribute("category", 1));
        p.keyRoot = xml->getIntAttribute("keyRoot", 6);
        p.scaleType = xml->getIntAttribute("scaleType", 0);
        p.isUserPreset = true;
        p.params = makeDefaultParams();

        if (auto* paramsXml = xml->getChildByName("Params"))
        {
            for (int a = 0; a < paramsXml->getNumAttributes(); ++a)
            {
                const auto name = paramsXml->getAttributeName(a);
                p.params[name] = static_cast<float>(paramsXml->getDoubleAttribute(name, 0.0));
            }
        }
        presets.insert(presets.begin(), std::move(p));
    }
}
