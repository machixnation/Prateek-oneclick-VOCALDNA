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

        // 1. Foundation (Smooth 18 dB/oct studio HPF at 75 Hz — preserves full chest warmth!)
        { "found_on",          1.0f },
        { "found_hpf",        75.0f },
        { "found_gate",      -70.0f },
        { "found_clean",       0.20f },

        // 2. Auto-Tune
        { "tune_on",           1.0f },
        { "tune_speed",        0.65f },
        { "tune_humanize",     0.35f },
        { "tune_formant",      0.0f },

        // 3. Split Studio EQ (Pre-Comp Mud/Boxiness + Post-Comp Neve Body/Presence/Maag Air)
        { "eq_on",             1.0f },
        { "eq_body",           0.8f },
        { "eq_mud",           -1.8f },
        { "eq_presence",       1.4f },
        { "eq_air",            2.6f },

        // 4. 3-Stage Commercial Dynamics (1176 + LA-2A + Phase-Coherent Parallel NY Punch)
        { "comp_on",           1.0f },
        { "comp_amount",       0.52f },
        { "comp_ratio",        4.0f },
        { "comp_release",    105.0f },
        { "comp_mix",          0.94f },

        // 5. True 3-Band Dynamic Peaking De-Esser & Soothe2-Style Resonance Smoother
        { "deess_on",          1.0f },
        { "deess_amount",      0.46f },
        { "deess_freq",     6500.0f },

        // 6. Full-ADAA Saturation & Unique Vocal Texture
        { "sat_on",            1.0f },
        { "sat_drive",         0.20f },
        { "sat_warmth",        0.58f },
        { "sat_mode",          3.0f }, // Velvet Silk default

        // 7. Doubler
        { "dbl_on",            0.0f },
        { "dbl_mix",           0.0f },
        { "dbl_detune",        0.30f },
        { "dbl_width",         0.85f },

        // 8. Harmony
        { "harm_on",           0.0f },
        { "harm_mix",          0.0f },
        { "harm_mode",         1.0f },

        // 9. Ad-Lib Sculptor
        { "adlib_on",          0.0f },
        { "adlib_radio",       0.0f },
        { "adlib_pan_depth",   0.0f },
        { "adlib_pan_rate",    0.55f },

        // 10. Roland Dimension-D Chorus
        { "chorus_on",         0.0f },
        { "chorus_mix",        0.0f },
        { "chorus_depth",      0.34f },

        // 11. Throw Delay
        { "delay_on",          1.0f },
        { "delay_mix",         0.12f },
        { "delay_fb",          0.26f },
        { "delay_div",         2.0f },
        { "delay_pingpong",    1.0f },
        { "delay_duck",        0.78f },

        // 12. Lexicon 480L / Dattorro Studio Vocal Plate Reverb (Abbey Road 320Hz-6.5kHz return)
        { "rev_on",            1.0f },
        { "rev_mix",           0.18f },
        { "rev_decay",         0.48f },
        { "rev_predelay",     36.0f },
        { "rev_shimmer",       0.03f },
        { "rev_duck",          0.68f },

        // Limiter
        { "lim_on",            1.0f }
    };
}

// Helper to build a rich calibrated parameter map from concise sonic dimensions
struct ArtistRecipe
{
    const char* artist;
    const char* scroll;
    const char* genre;
    const char* tagline;
    int keyRoot;
    int scale;
    float style, intensity, air, body, space, tune;
    int satMode;       // 0=Tube, 1=Tape, 2=Arcane, 3=VelvetSilk, 4=ChromeFuzz, 5=PsychGrain
    float dblMix;      // 0..1
    float chorusMix;   // 0..1
    float shimmer;     // 0..1
    float formant;     // -0.4..+0.4
    int delayDiv;      // 0=1/4, 1=1/8, 2=1/8D, 3=1/16, 4=Slap
};

std::map<juce::String, float> recipeToParams(const ArtistRecipe& r)
{
    const bool useTune = r.tune >= 18.0f;
    // Studio pre-delay: 16-24ms for tight Trap/Rap rooms, 34-50ms for lush Pop/R&B plates so vocals POP upfront!
    const float studioPreDelay = juce::jlimit(16.0f, 52.0f, 14.0f + r.space * 0.44f);
    return {
        { "macro_style",      r.style },
        { "macro_intensity",  r.intensity },
        { "macro_air",        r.air },
        { "macro_body",       r.body },
        { "macro_space",      r.space },
        { "macro_tune",       r.tune },

        { "found_hpf",        juce::jlimit(66.0f, 98.0f, 102.0f - r.body * 0.44f) },
        { "found_gate",      -70.0f },
        { "tune_on",          useTune ? 1.0f : 0.0f },
        { "tune_speed",       r.tune * 0.01f },
        { "tune_humanize",    juce::jlimit(0.06f, 0.85f, 1.00f - r.tune * 0.0092f) },
        { "tune_formant",     r.formant * 0.72f },

        { "eq_body",          (r.body - 52.0f) * 0.065f },
        { "eq_mud",          -1.2f - (r.intensity * 0.014f) },
        { "eq_presence",      (r.intensity - 40.0f) * 0.044f },
        { "eq_air",           (r.air - 36.0f) * 0.056f },

        { "comp_amount",      juce::jlimit(0.38f, 0.74f, 0.16f + r.intensity * 0.0062f) },
        { "comp_ratio",       juce::jlimit(2.8f, 6.8f, 2.2f + r.intensity * 0.046f) },
        { "deess_amount",     juce::jlimit(0.36f, 0.70f, 0.28f + r.air * 0.0040f) },

        { "sat_drive",        juce::jlimit(0.08f, 0.38f, r.intensity * 0.0038f) },
        { "sat_warmth",       juce::jlimit(0.35f, 0.82f, r.body * 0.0095f) },
        { "sat_mode",         static_cast<float>(r.satMode) },

        { "dbl_on",           r.dblMix > 0.02f ? 1.0f : 0.0f },
        { "dbl_mix",          r.dblMix * 0.72f },
        { "chorus_on",        r.chorusMix > 0.02f ? 1.0f : 0.0f },
        { "chorus_mix",       r.chorusMix * 0.68f },

        { "delay_on",         r.space > 18.0f ? 1.0f : 0.0f },
        { "delay_mix",        juce::jlimit(0.0f, 0.20f, r.space * 0.0022f) },
        { "delay_fb",         juce::jlimit(0.14f, 0.42f, 0.12f + r.space * 0.0030f) },
        { "delay_div",        static_cast<float>(r.delayDiv) },
        { "delay_duck",       0.78f },

        { "rev_on",           r.space > 12.0f ? 1.0f : 0.0f },
        { "rev_mix",          juce::jlimit(0.06f, 0.28f, r.space * 0.0030f) },
        { "rev_decay",        juce::jlimit(0.24f, 0.74f, 0.18f + r.space * 0.0058f) },
        { "rev_predelay",     studioPreDelay },
        { "rev_shimmer",      r.shimmer * 0.24f },
        { "rev_duck",         0.68f }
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
    // A. 122 ICONIC ARTIST MAIN VOCAL PRESETS (EVERY MAJOR GENRE & ERA)
    // =========================================================================
    static const std::vector<ArtistRecipe> kArtistRecipes = {
        // ---- FLAGSHIP MODERN ICONS ----
        { "The Weeknd",       "Midnight Halo",     "R&B",       "Velvet Silk sheen | Lush dark hall | Silky top air",      6, 0,  68, 66, 78, 60, 68, 68, 3, 0.00f, 0.16f, 0.28f,  0.00f, 2 },
        { "Travis Scott",     "Astral Auto",       "Trap",      "0ms hard pitch lock | Psychedelic ping-pong | Shimmer",   1, 0,  86, 84, 82, 54, 74, 97, 4, 0.18f, 0.00f, 0.35f,  0.00f, 2 },
        { "Future",           "Pluto Chamber",     "Trap",      "Chrome Fuzz grit | Heavy trap autotune | Dark hall",      2, 0,  82, 84, 72, 66, 60, 96, 4, 0.00f, 0.00f, 0.18f, -0.08f, 2 },
        { "Yaddi (Lil Yachty)","Concrete Psych",   "Psych Trap","Psych Grain tape warble | Dreamy chorus | Melodic tune",  7, 0,  84, 68, 76, 62, 72, 90, 5, 0.14f, 0.28f, 0.30f,  0.04f, 2 },
        { "Yeat",             "Bell Crucible",     "Rage",      "Chrome Fuzz rage bite | Front punch | Alien autotune",    0, 0,  94, 92, 80, 60, 60, 97, 4, 0.24f, 0.00f, 0.22f, -0.10f, 1 },
        { "Billie Eilish",    "Obsidian Whisper",  "Alt Pop",   "Ultra-close ASMR breath | Velvet low-mid | Surgical air", 7, 0,  40, 46, 90, 74, 24, 36, 3, 0.00f, 0.00f, 0.08f,  0.00f, 4 },
        { "SZA",              "Velvet Aura",       "R&B",       "Velvet Silk body | Dreamy neo-soul mist | Natural glide", 3, 0,  64, 58, 68, 76, 60, 56, 3, 0.00f, 0.14f, 0.20f,  0.00f, 2 },
        { "Drake",            "Nocturne Gold",     "Hip-Hop",   "Warm chest punch | OVO dark plate | Controlled tune",      10, 0,  58, 74, 60, 78, 46, 66, 1, 0.00f, 0.00f, 0.08f,  0.00f, 0 },
        { "Taylor Swift",     "Celestial Pop",     "Pop",       "Radio-ready gloss | Velvet Silk air | Studio glue",       2, 1,  58, 64, 84, 56, 44, 50, 3, 0.12f, 0.00f, 0.16f,  0.00f, 2 },
        { "Ariana Grande",    "Siren Crown",       "Pop",       "Angelic 12kHz Velvet Silk | Whistle headroom | Halo",     4, 1,  74, 62, 94, 48, 66, 60, 3, 0.18f, 0.00f, 0.38f,  0.05f, 2 },
        { "Don Toliver",      "Nebula Glide",      "Trap",      "Psych Grain syrupy formant | Wide ping-pong nebula",      9, 0,  86, 78, 76, 60, 84, 94, 5, 0.00f, 0.22f, 0.40f, -0.18f, 2 },
        { "Playboi Carti",    "Eclipse Rage",      "Rage",      "Chrome Fuzz overdrive | Razor-fast snap | Bright cut",    4, 3,  92, 95, 86, 48, 54, 98, 4, 0.00f, 0.00f, 0.18f,  0.22f, 1 },

        // ---- POP (20+ ICONS) ----
        { "Sabrina Carpenter","Starlight Silk",    "Pop",       "Glossy modern pop top | Tight comp | Bright shimmer",      10, 1,  64, 68, 88, 52, 46, 62, 0, 0.14f, 0.00f, 0.22f,  0.05f, 2 },
        { "Olivia Rodrigo",   "Violet Edge",       "Pop",       "Pop-rock tube crunch | Raw emotional presence | Tight plate",9, 1,  70, 78, 76, 58, 40, 44, 0, 0.00f, 0.00f, 0.12f,  0.00f, 4 },
        { "Tate McRae",       "Neon Pulse",        "Pop",       "Breathy dark pop sheen | Ducking delay | Crisp air",        1, 0,  72, 72, 86, 54, 56, 70, 2, 0.12f, 0.00f, 0.24f,  0.00f, 2 },
        { "Dua Lipa",         "Disco Prism",       "Pop",       "Punchy club vocal | Sparkling top shelf | Stereo double",  11, 0,  68, 78, 86, 62, 48, 60, 0, 0.18f, 0.00f, 0.20f,  0.00f, 1 },
        { "Justin Bieber",    "Crystal Pop",       "Pop",       "Effortless silky pop sheen | Smooth pitch | Clean air",     7, 1,  62, 66, 84, 58, 52, 68, 0, 0.10f, 0.00f, 0.22f,  0.00f, 2 },
        { "Bruno Mars",       "Golden Vintage",    "Pop",       "Classic 70s console tube | Bold dynamic punch | Slapback",  2, 0,  66, 78, 78, 70, 44, 32, 0, 0.00f, 0.00f, 0.12f,  0.00f, 4 },
        { "Adele",            "Grand Cathedral",   "Pop",       "Rich orchestral body | Uncompressed breath | Concert hall", 0, 0,  54, 60, 74, 78, 72, 24, 0, 0.00f, 0.00f, 0.18f,  0.00f, 0 },
        { "Ed Sheeran",       "Acoustic Hearth",   "Pop",       "Natural forward clarity | Subtle warmth | Tight room glue", 4, 1,  48, 60, 74, 68, 36, 28, 1, 0.00f, 0.00f, 0.08f,  0.00f, 4 },
        { "Rihanna",          "Diamond Gloss",     "Pop/R&B",   "Commanding forward vocal | Rich harmonics | Wide halo",    11, 0,  70, 78, 82, 66, 56, 62, 0, 0.14f, 0.00f, 0.20f,  0.00f, 2 },
        { "Lady Gaga",        "Chrome Diva",       "Pop",       "Arena power vocal | Bold midrange drive | Stadium shimmer", 0, 0,  74, 82, 84, 68, 60, 56, 0, 0.16f, 0.00f, 0.26f,  0.00f, 1 },
        { "Charli XCX",       "Hyper Brat",        "Hyperpop",  "Razor-tuned club gloss | Bright Arcane exciter | Tight air",6, 0,  90, 88, 92, 46, 50, 96, 2, 0.22f, 0.16f, 0.24f,  0.14f, 3 },
        { "Chappell Roan",    "Velvet Cabaret",    "Pop",       "Theatrical soaring top | Warm 80s plate | Expressive air",  7, 1,  68, 72, 86, 64, 58, 42, 0, 0.12f, 0.14f, 0.22f,  0.00f, 2 },
        { "Benson Boone",     "Skyline Belt",      "Pop",       "Huge anthemic chorus belt | Lush cathedral tail | Crisp",   5, 1,  66, 76, 82, 66, 74, 46, 0, 0.14f, 0.00f, 0.32f,  0.00f, 0 },
        { "Gracie Abrams",    "Bedroom Ribbon",    "Indie Pop", "Close whispered acoustic intimacy | Soft tape glow",        2, 1,  44, 48, 82, 66, 44, 34, 1, 0.00f, 0.00f, 0.16f,  0.00f, 2 },
        { "Harry Styles",     "Sunset Tape",       "Pop",       "Warm 70s analog tape | Slapback glow | Golden chorus",      4, 1,  64, 64, 76, 70, 54, 36, 1, 0.14f, 0.18f, 0.18f,  0.00f, 4 },
        { "Shawn Mendes",     "Silver Acoustic",   "Pop",       "Clean bright chest | Smooth optical compression | Airy",    9, 0,  56, 64, 82, 64, 48, 46, 0, 0.00f, 0.00f, 0.16f,  0.00f, 2 },
        { "Miley Cyrus",      "Smoky Velvet",      "Pop/Rock",  "Raspy analog tube grit | Forward midrange punch | Plate",   9, 0,  68, 78, 76, 72, 46, 38, 0, 0.00f, 0.00f, 0.12f, -0.06f, 4 },
        { "Doja Cat",         "Cyber Pop",         "Pop/Rap",   "Ultra-crisp vocal cut | Tight slap & throw | Glossy top",   3, 0,  78, 80, 88, 56, 52, 74, 2, 0.16f, 0.00f, 0.22f,  0.08f, 1 },
        { "The Kid LAROI",    "Heartbreak Glow",   "Pop/Trap",  "Modern melodic pop-trap | Bright air | Ducking echo",       5, 0,  74, 76, 86, 56, 58, 82, 2, 0.14f, 0.00f, 0.24f,  0.04f, 2 },
        { "Sam Smith",        "Cathedral Silk",    "Pop/Soul",  "Velvet falsetto glow | Rich low-mid | Majestic hall",       9, 0,  58, 58, 80, 74, 76, 44, 0, 0.00f, 0.00f, 0.30f,  0.00f, 0 },
        { "Michael Jackson",  "Thriller Console",  "Pop",       "Iconic 80s analog punch | Crisp 4kHz bite | Tight plate",   6, 0,  64, 80, 84, 64, 42, 20, 1, 0.10f, 0.12f, 0.14f,  0.00f, 4 },
        { "Katy Perry",       "Firework Gloss",    "Pop",       "Big bright pop sheen | Wide chorus stack | Arena reverb",   8, 1,  68, 76, 88, 60, 56, 56, 0, 0.20f, 0.00f, 0.24f,  0.00f, 1 },

        // ---- R&B / SOUL (16+ ICONS) ----
        { "Frank Ocean",      "Blonde Mist",       "R&B",       "Warm analog tape | Featherweight intimacy | Organic pitch", 5, 1,  52, 48, 72, 68, 54, 40, 1, 0.00f, 0.00f, 0.14f,  0.00f, 2 },
        { "Brent Faiyaz",     "Satin Smoke",       "R&B",       "Silky dark mid-range | Vintage tape warmth | Cozy room",    8, 0,  54, 56, 62, 78, 52, 50, 1, 0.00f, 0.00f, 0.10f, -0.05f, 2 },
        { "Summer Walker",    "Honey Mist",        "R&B",       "Warm breathy R&B | Soft optical leveling | Velvet tail",    5, 0,  58, 54, 76, 72, 58, 52, 0, 0.00f, 0.12f, 0.18f,  0.00f, 2 },
        { "PARTYNEXTDOOR",    "Onyx Afterhours",   "R&B",       "Moody Toronto tune | Filtered echoes | Midnight synth",     6, 0,  78, 68, 66, 68, 74, 88, 1, 0.00f, 0.20f, 0.24f, -0.08f, 2 },
        { "Bryson Tiller",    "Trapsoul Velvet",   "R&B/Trap",  "Dark trapsoul polish | Smooth chest | Wide lush plate",     1, 0,  70, 70, 72, 70, 64, 76, 1, 0.00f, 0.14f, 0.20f,  0.00f, 2 },
        { "Daniel Caesar",    "Freudian Hall",     "R&B",       "Warm gospel-soul reverb | Silky natural pitch | Tube glow", 2, 1,  56, 52, 74, 74, 72, 34, 0, 0.00f, 0.00f, 0.24f,  0.00f, 0 },
        { "Giveon",           "Baritone Obsidian", "R&B",       "Deep resonant baritone warmth | Velvet plate | Clean air", 10, 0,  50, 56, 66, 86, 60, 32, 0, 0.00f, 0.00f, 0.14f, -0.10f, 0 },
        { "Kehlani",          "Rose Quartz",       "R&B",       "Silky modern R&B sheen | Tight comp | Crisp airy top",      3, 0,  64, 66, 82, 64, 54, 64, 0, 0.12f, 0.00f, 0.20f,  0.00f, 2 },
        { "H.E.R.",           "Midnight Silk",     "R&B",       "Warm intimate tube tone | Lush dark space | Smooth glide",  6, 0,  60, 56, 74, 74, 64, 48, 0, 0.00f, 0.12f, 0.22f,  0.00f, 2 },
        { "Kali Uchis",       "Telepatia Dream",   "R&B/Pop",   "Dreamy vintage chorus | Ethereal shimmer | Breathy air",    7, 0,  78, 54, 84, 64, 78, 52, 1, 0.14f, 0.28f, 0.36f,  0.04f, 2 },
        { "Tyla",             "Amapiano Silk",     "Afro/R&B",  "Glossy airy whisper | Crisp rhythm delay | Tight sparkle",  9, 0,  68, 62, 88, 56, 54, 64, 2, 0.12f, 0.00f, 0.22f,  0.06f, 1 },
        { "Chris Brown",      "Breezy Shine",      "R&B/Pop",   "Ultra-clean athletic pop-R&B | Crisp tune | Glossy air",    1, 0,  70, 72, 86, 62, 56, 78, 2, 0.16f, 0.00f, 0.24f,  0.00f, 2 },
        { "Usher",            "Confessions Gold",  "R&B",       "Classic silky 2000s R&B | Warm tube | Velvety hall",       10, 0,  62, 68, 80, 68, 54, 52, 0, 0.12f, 0.00f, 0.18f,  0.00f, 2 },
        { "Beyonce",          "Sovereign Crown",   "R&B/Pop",   "Commanding studio power | Rich harmonics | Wide stack",     4, 1,  68, 78, 84, 70, 56, 36, 0, 0.18f, 0.00f, 0.22f,  0.00f, 1 },
        { "Amy Winehouse",    "Back To Tape",      "Soul",      "Vintage 60s ribbon & tape | Spring-like room | Warm grit",  2, 0,  64, 66, 56, 76, 48, 12, 1, 0.00f, 0.00f, 0.06f, -0.05f, 4 },
        { "Stevie Wonder",    "Motown Sun",        "Soul",      "Golden analog warmth | Natural dynamic joy | Lush chamber", 3, 1,  56, 64, 72, 74, 46, 10, 0, 0.00f, 0.00f, 0.08f,  0.00f, 4 },

        // ---- TRAP / MELODIC RAP / FUTURE / YADDI / YEAT ERAS ----
        { "Future (Monster)", "Dark Atlanta",      "Trap",      "Heavy Chrome Fuzz grit | Raspy low-mid | Hard lock",      2, 0,  86, 88, 68, 72, 54, 97, 4, 0.10f, 0.00f, 0.16f, -0.12f, 1 },
        { "Future (HNDRXX)",  "Melodic Pluto",     "Trap/R&B",  "Velvet Silk croon | Lush dark hall | Smooth trap tune",   5, 0,  78, 72, 78, 66, 74, 92, 3, 0.00f, 0.14f, 0.28f, -0.04f, 2 },
        { "Lil Yachty",       "Let's Start Here",  "Psych Rock","Psych Grain analog flutter | Lush Pink Floyd hall | Warm",  9, 0,  88, 64, 74, 68, 82, 72, 5, 0.12f, 0.30f, 0.36f,  0.00f, 2 },
        { "Yaddi Melodic",    "Boat Auto-Croon",   "Trap",      "Bright playful hard lock | Velvet Silk top | 1/8D echo",  3, 0,  80, 76, 86, 56, 62, 95, 3, 0.14f, 0.12f, 0.24f,  0.08f, 2 },
        { "Yeat (2093)",      "Dystopian Vox",     "Rage",      "Dark Chrome Fuzz cyberpunk grit | Deep formant | Arena",  1, 0,  94, 90, 74, 68, 72, 96, 4, 0.22f, 0.16f, 0.28f, -0.18f, 2 },
        { "Yeat (Up 2 Me)",   "Twizzy Overdrive",  "Rage",      "Aggressive front rage stack | Instant 0ms lock | Bright", 0, 0,  96, 94, 84, 56, 54, 98, 4, 0.26f, 0.00f, 0.20f, -0.06f, 1 },
        { "Lil Uzi Vert",     "Hypernova",         "Trap",      "Bright futuristic pitch | Crisp high-energy | Wide echo",  11, 0,  84, 84, 88, 46, 60, 94, 2, 0.14f, 0.00f, 0.24f,  0.10f, 1 },
        { "Post Malone",      "Stardust Vibrato",  "Pop/Trap",  "Wide vibrato-friendly tune | Warm grit | Lush arena",       0, 1,  76, 76, 74, 66, 78, 84, 1, 0.00f, 0.18f, 0.26f,  0.00f, 2 },
        { "Lil Baby",         "Atlanta Crisp",     "Trap",      "Punchy fast autotune | Razor presence | Clean tight tail",  6, 0,  72, 82, 82, 58, 44, 92, 2, 0.00f, 0.00f, 0.12f,  0.00f, 1 },
        { "Gunna",            "Drip Silk",         "Trap",      "Silky smooth melodic tune | Crisp airy top | Clean bounce", 1, 0,  76, 74, 84, 60, 56, 90, 2, 0.12f, 0.00f, 0.20f,  0.00f, 2 },
        { "Young Thug",       "Slime Alchemy",     "Trap",      "Expressive bright autotune | Elastic presence | Spacey",    4, 0,  84, 78, 86, 52, 62, 95, 2, 0.00f, 0.14f, 0.26f,  0.12f, 2 },
        { "21 Savage",        "Dagger Dry",        "Trap",      "Ice-cold dry vocal punch | Heavy 1176 bite | Dark chest",   9, 0,  50, 86, 68, 76, 22, 16, 0, 0.00f, 0.00f, 0.04f, -0.10f, 4 },
        { "Juice WRLD",       "999 Astral",        "Emo Trap",  "Emotional bright autotune | Wide shimmer reverb | Clean",   7, 0,  78, 76, 84, 58, 72, 92, 2, 0.14f, 0.00f, 0.34f,  0.04f, 2 },
        { "XXXTENTACION",     "Raw Eclipse",       "Emo Trap",  "Intimate lo-fi grit | Raw emotional punch | Dark room",     4, 0,  74, 84, 70, 68, 52, 42, 0, 0.16f, 0.00f, 0.16f,  0.00f, 4 },
        { "Kid Cudi",         "Moon Hum",          "Psych Trap","Deep humming baritone | Huge cosmic shimmer | Warm tape",   0, 0,  78, 62, 66, 82, 86, 54, 1, 0.20f, 0.22f, 0.44f, -0.12f, 0 },
        { "Roddy Ricch",      "Box Gold",          "Trap",      "Clean forward melodic trap | Tight pitch lock | Glossy",    10, 0, 74, 78, 84, 60, 54, 90, 2, 0.00f, 0.00f, 0.20f,  0.00f, 2 },
        { "Polo G",           "Piano Cry",         "Trap",      "Emotional melodic clarity | Crisp presence | Warm hall",    7, 0,  68, 76, 82, 62, 60, 86, 0, 0.00f, 0.00f, 0.22f,  0.00f, 2 },
        { "Trippie Redd",     "Neon Howl",         "Emo Trap",  "Screaming bright tube drive | Wide echo | Shimmer space",   3, 0,  86, 86, 84, 56, 72, 88, 2, 0.18f, 0.16f, 0.32f,  0.08f, 2 },
        { "Ty Dolla $ign",    "Hook Velvet",       "R&B/Trap",  "Rich silky chorus lead | Warm stacked harmonics | Lush",    5, 0,  72, 70, 82, 72, 62, 76, 0, 0.24f, 0.14f, 0.24f,  0.00f, 2 },
        { "Nav",              "XO Chrome",         "Trap",      "Zero-ms clean robotic lock | Glossy high-end | Wide pad",   6, 0,  82, 74, 84, 54, 68, 98, 2, 0.00f, 0.18f, 0.28f,  0.04f, 2 },
        { "Metro Vocal",      "Heroes Chamber",    "Trap",      "Cinematic dark trap vocal | Deep low-mid | Cathedral tail", 1, 0,  80, 78, 76, 70, 74, 88, 1, 0.16f, 0.00f, 0.32f, -0.12f, 2 },
        { "Dom Corleo",       "Underground Haze",  "Trap/Rage", "Hazy atmospheric autotune | Wide stereo echo | Dark shine", 8, 0,  86, 80, 82, 54, 72, 95, 2, 0.18f, 0.16f, 0.30f,  0.06f, 1 },

        // ---- RAGE / PLUGG / HYPERPOP (10 ICONS) ----
        { "Ken Carson",       "Chaos Crucible",    "Rage",      "Aggressive saturation bite | 0ms hard tune | Bright cut",     1, 3,  92, 94, 88, 52, 48, 98, 2, 0.18f, 0.00f, 0.16f,  0.14f, 1 },
        { "Destroy Lonely",   "No Stylist Mist",   "Rage",      "Dark ambient rage vocal | Wide reverb halo | Locked tune",  6, 0,  88, 82, 78, 58, 76, 96, 2, 0.14f, 0.18f, 0.34f, -0.06f, 2 },
        { "SoFaygo",          "Pink Starlight",    "Rage/Pop",  "Bright melodic airy rage | Sparkling top | Shimmer delay",  9, 0,  86, 78, 90, 50, 68, 95, 2, 0.16f, 0.14f, 0.34f,  0.12f, 2 },
        { "Summrs",           "Pluggnb Cloud",     "Pluggnb",   "Airy pluggnb crystal sheen | Fast tune | Dreamy echo",      4, 1,  82, 70, 90, 52, 68, 94, 2, 0.14f, 0.16f, 0.34f,  0.08f, 2 },
        { "Autumn!",          "Twinuzis Air",      "Pluggnb",   "Clean silky pluggnb vocal | High shimmer | Tight bounce",   7, 1,  80, 72, 88, 54, 62, 93, 2, 0.12f, 0.12f, 0.28f,  0.04f, 1 },
        { "PinkPantheress",   "UK Garage Silk",    "Hyperpop",  "Whisper-light dreamy vocal | Clean soft air | Cozy width",  2, 1,  66, 54, 90, 52, 56, 58, 1, 0.18f, 0.18f, 0.26f,  0.08f, 3 },
        { "Bladee",           "Drain Crystal",     "Hyperpop",  "Icy ethereal autotune | Heavy shimmer wash | Glassy top",  11, 0,  94, 72, 90, 42, 84, 98, 2, 0.22f, 0.26f, 0.50f,  0.16f, 2 },
        { "Glaive",           "Hyper Glitch",      "Hyperpop",  "Crisp high-energy pop-rage | Bright formant | Punchy",      5, 1,  88, 86, 92, 48, 52, 95, 2, 0.20f, 0.14f, 0.24f,  0.18f, 3 },
        { "100 gecs",         "Neon Overdrive",    "Hyperpop",  "Extreme Arcane drive | Formant pitch snap | Wild width",    0, 1,  96, 94, 94, 42, 54, 99, 2, 0.28f, 0.22f, 0.26f,  0.34f, 3 },
        { "Nettspend",        "Static Youth",      "Rage",      "Raw crunchy rage vocal | Aggressive high-mid | Fast lock",  4, 0,  90, 92, 86, 52, 46, 96, 2, 0.16f, 0.00f, 0.16f,  0.12f, 1 },

        // ---- HIP-HOP / RAP (12+ ICONS) ----
        { "Kendrick Lamar",   "Obsidian Verse",    "Hip-Hop",   "Razor-dry lyrical punch | Surgical 1176 bite | Zero mud",   1, 0,  48, 86, 70, 72, 18, 10, 0, 0.00f, 0.00f, 0.04f,  0.00f, 4 },
        { "Eminem",           "Razor Double",      "Hip-Hop",   "Hyper-articulate rap cut | Fast FET slam | Micro-double",   9, 0,  64, 92, 78, 64, 22,  0, 0, 0.20f, 0.00f, 0.06f,  0.00f, 4 },
        { "A$AP Rocky",       "Clouded Chrome",    "Hip-Hop",   "Hazy pitched swagger | Tape saturation | Psychedelic echo", 7, 0,  76, 74, 66, 70, 66, 56, 1, 0.00f, 0.18f, 0.24f, -0.06f, 2 },
        { "Tyler The Creator","Analog Prism",      "Hip-Hop",   "Warm tape character | Vintage chorus | Crisp punch",        3, 1,  72, 72, 68, 72, 42, 34, 1, 0.00f, 0.22f, 0.12f, -0.06f, 4 },
        { "J. Cole",          "Dreamville Warmth", "Hip-Hop",   "Natural warm console rap | Honest chest | Subtle room",     2, 0,  50, 78, 70, 76, 24, 10, 1, 0.00f, 0.00f, 0.06f,  0.00f, 4 },
        { "Kanye West",       "Graduation Gold",   "Hip-Hop",   "Bold iconic vocal punch | Warm 808s tune option | Grand",   5, 0,  72, 84, 78, 70, 48, 68, 0, 0.14f, 0.00f, 0.20f,  0.00f, 0 },
        { "Jay-Z",            "Blueprint Console", "Hip-Hop",   "Classic NYC SSL clarity | Confident low-mid | Dry impact", 10, 0,  48, 82, 72, 78, 16,  0, 0, 0.00f, 0.00f, 0.04f,  0.00f, 4 },
        { "Nas",              "Illmatic Tape",     "Hip-Hop",   "Golden-era warm tape | Crisp boom-bap cut | Tight room",    4, 0,  52, 80, 68, 74, 20,  0, 1, 0.00f, 0.00f, 0.04f,  0.00f, 4 },
        { "Lil Wayne",        "Carter Tune",       "Hip-Hop",   "Iconic raspy autotune bite | Crisp presence | Slap echo",   7, 0,  76, 84, 80, 62, 44, 86, 2, 0.12f, 0.00f, 0.14f,  0.06f, 1 },
        { "Central Cee",      "London Drill",      "UK Drill",  "Ultra-present crisp UK vocal | Surgical low cut | Tight",   1, 0,  58, 86, 82, 66, 26, 24, 0, 0.00f, 0.00f, 0.06f,  0.00f, 3 },
        { "Stormzy",          "Heavy Grime",       "UK Rap",    "Massive baritone authority | Heavy FET glue | Dark punch",  4, 0,  54, 88, 72, 82, 24, 10, 0, 0.12f, 0.00f, 0.06f, -0.08f, 4 },
        { "Nicki Minaj",      "Pink Diamond",      "Hip-Hop",   "Bright sharp presence | Punchy pop-rap glue | Glossy air", 11, 0,  68, 86, 88, 56, 38, 48, 2, 0.14f, 0.00f, 0.16f,  0.06f, 1 },

        // ---- BOLLYWOOD / PUNJABI / INDIAN POP & RAP (16 ICONS) ----
        { "Arijit Singh",     "Soul Sanctum",      "Bollywood", "Silky tube emotion | Velvet low-mids | Orchestral hall",    9, 0,  62, 58, 78, 74, 74, 44, 0, 0.00f, 0.00f, 0.26f,  0.00f, 2 },
        { "AP Dhillon",       "Midnight Synth",    "Punjabi",   "Retro synthwave gloss | Crisp melodic tune | Chorus echo",  6, 0,  76, 72, 82, 58, 70, 82, 1, 0.00f, 0.20f, 0.28f,  0.00f, 2 },
        { "Diljit Dosanjh",   "Solar Anthem",      "Punjabi",   "Bold arena vocal punch | Golden tube shine | Crisp cut",    7, 1,  70, 82, 80, 72, 52, 66, 0, 0.12f, 0.00f, 0.18f,  0.00f, 1 },
        { "King",             "Royal Mirage",      "Indian Pop","Modern glossy R&B-pop vocal | Smooth air | Ducking throw",  2, 0,  68, 70, 84, 62, 58, 74, 2, 0.10f, 0.00f, 0.22f,  0.00f, 2 },
        { "Divine",           "Gully Iron",        "Desi Rap",  "Hard Mumbai rap punch | Aggressive FET bite | Zero wash",   4, 0,  52, 90, 72, 76, 16,  0, 0, 0.00f, 0.00f, 0.04f,  0.00f, 4 },
        { "Prateek Kuhad",    "Amber Acoustic",    "Indie",     "Intimate organic ribbon tone | Delicate room | Warm tape",  0, 1,  46, 44, 72, 70, 48, 22, 1, 0.00f, 0.00f, 0.12f,  0.00f, 2 },
        { "Shreya Ghoshal",   "Celestial Velvet",  "Bollywood", "Pure crystalline classical air | Silky shimmer | Zero grit",  2, 1,  60, 52, 92, 58, 72, 32, 0, 0.00f, 0.00f, 0.34f,  0.00f, 0 },
        { "Atif Aslam",       "Sufi Flame",        "Bollywood", "Soaring passionate high-mid | Rich hall | Warm tube glow",  9, 0,  66, 70, 80, 70, 72, 46, 0, 0.00f, 0.00f, 0.24f,  0.00f, 2 },
        { "Sonu Nigam",       "Golden Playback",   "Bollywood", "Ultra-clear dynamic playback | Balanced body | Lush plate", 5, 1,  56, 62, 84, 68, 62, 24, 0, 0.00f, 0.00f, 0.20f,  0.00f, 0 },
        { "KK",               "Eternal Arena",     "Bollywood", "Rock-ballad tube warmth | Commanding belt | Grand hall",    4, 0,  64, 74, 80, 70, 68, 28, 0, 0.00f, 0.00f, 0.22f,  0.00f, 0 },
        { "Darshan Raval",    "Monsoon Air",       "Indian Pop","Silky modern romantic pop | Soft bright air | Smooth hall", 7, 0,  62, 62, 84, 64, 62, 58, 0, 0.00f, 0.12f, 0.22f,  0.00f, 2 },
        { "Karan Aujla",      "Geetan Punch",      "Punjabi",   "Hard-hitting modern Punjabi | Crisp top | Tight bounce",    1, 0,  72, 84, 82, 70, 46, 72, 2, 0.12f, 0.00f, 0.16f,  0.00f, 1 },
        { "Sidhu Moose Wala", "Legend Baritone",   "Punjabi",   "Deep commanding authority | Bold chest | Powerful punch",   2, 0,  62, 86, 74, 84, 42, 48, 0, 0.14f, 0.00f, 0.12f, -0.08f, 1 },
        { "Shubh",            "Still Rollin",      "Punjabi",   "Clean icy modern groove | Tight dark plate | Crisp tune",   6, 0,  70, 78, 80, 66, 52, 78, 1, 0.00f, 0.00f, 0.18f,  0.00f, 1 },
        { "Badshah",          "Club Bass Vox",     "Desi Pop",  "Big party rap clarity | Punchy limiter | Slapback width",   0, 0,  64, 86, 78, 74, 34, 44, 0, 0.16f, 0.00f, 0.12f,  0.00f, 4 },
        { "KR$NA",            "Surgical Bars",     "Desi Rap",  "Hyper-clear fast-flow rap | Zero mud | Razor 3kHz cut",     9, 0,  48, 88, 78, 66, 16,  0, 0, 0.00f, 0.00f, 0.04f,  0.00f, 4 },

        // ---- LATIN / AFROBEATS / K-POP (10 ICONS) ----
        { "Bad Bunny",        "Solar Fuego",       "Latin",     "Thick baritone presence | Tight modern tune | 1/8 delay",   4, 0,  74, 80, 76, 76, 52, 84, 0, 0.12f, 0.00f, 0.16f, -0.06f, 1 },
        { "Karol G",          "Bichota Shine",     "Latin Pop", "Glossy bright Latin pop | Punchy rhythm throw | Airy",      7, 0,  70, 76, 88, 60, 52, 74, 2, 0.16f, 0.00f, 0.22f,  0.04f, 1 },
        { "Peso Pluma",       "Corrido Gold",      "Regional",  "Raw forward presence | Crisp acoustic cut | Subtle room",   2, 0,  60, 76, 80, 62, 40, 56, 0, 0.00f, 0.00f, 0.10f,  0.00f, 4 },
        { "Feid",             "Ferxxo Neon",       "Reggaeton", "Crisp melodic reggaeton tune | Wide chorus | Bright top",   6, 0,  78, 76, 84, 60, 60, 88, 2, 0.14f, 0.16f, 0.24f,  0.00f, 1 },
        { "Rosalia",          "Motomami Glass",    "Avant Pop", "Ultra-detailed crystalline voice | Dramatic dry-to-hall",   9, 3,  80, 72, 90, 62, 58, 64, 2, 0.00f, 0.00f, 0.30f,  0.04f, 2 },
        { "Burna Boy",        "Afro Giant",        "Afrobeats", "Rich rhythmic baritone | Warm analog punch | Groove echo",  5, 0,  66, 78, 76, 78, 52, 62, 0, 0.14f, 0.00f, 0.16f, -0.05f, 1 },
        { "Wizkid",           "Essence Breeze",    "Afrobeats", "Silky laid-back glide | Warm mellow air | Lush tropical",   3, 0,  64, 62, 78, 68, 62, 74, 1, 0.00f, 0.14f, 0.22f,  0.00f, 2 },
        { "Rema",             "Rave Shimmer",      "Afrobeats", "Bright melodic afro-rave | Crisp tune | Wide bounce delay", 1, 0,  78, 76, 86, 58, 62, 86, 2, 0.14f, 0.00f, 0.26f,  0.06f, 1 },
        { "BTS Jungkook",     "Golden K-Pop",      "K-Pop",     "Ultra-polished glossy K-Pop | Razor air | Silky double",    7, 1,  70, 72, 92, 58, 54, 70, 2, 0.18f, 0.00f, 0.26f,  0.04f, 2 },
        { "NewJeans",         "Velvet Y2K",        "K-Pop",     "Breezy Y2K R&B pop | Featherlight air | Soft micro-chorus", 5, 1,  68, 58, 90, 56, 56, 62, 1, 0.18f, 0.22f, 0.24f,  0.05f, 2 },

        // ---- INDIE / ROCK / ELECTRONIC (10 ICONS) ----
        { "Lana Del Rey",     "Cinematic Veil",    "Indie",     "Vintage cathedral plate | Dreamy golden ribbon warmth",     8, 1,  68, 50, 72, 74, 88, 30, 1, 0.00f, 0.00f, 0.28f,  0.00f, 0 },
        { "Tame Impala",      "Astral Phaser",     "Psych",     "Dreamy psychedelic tape | Lush chorus swirl | Echo halo",   2, 2,  90, 64, 74, 56, 90, 42, 1, 0.00f, 0.42f, 0.34f,  0.00f, 2 },
        { "Coldplay",         "Skyline Shimmer",   "Alt Rock",  "Anthemic stadium reverb | Silky shimmer halo | Warm chest", 5, 1,  66, 64, 80, 68, 82, 36, 0, 0.00f, 0.00f, 0.42f,  0.00f, 0 },
        { "Arctic Monkeys",   "AM Velvet",         "Indie Rock","Dark moody tape drive | Vintage slapback | Cool midrange",  7, 0,  64, 74, 62, 74, 48, 16, 1, 0.00f, 0.00f, 0.10f, -0.06f, 4 },
        { "Radiohead",        "Ghost Chamber",     "Alt Rock",  "Haunting ethereal hall | Delicate falsetto air | Tape",     4, 0,  76, 56, 76, 62, 84, 24, 1, 0.00f, 0.16f, 0.38f,  0.00f, 0 },
        { "Linkin Park",      "Hybrid Drive",      "Rock",      "Aggressive screaming rock tube | Tight wall | Punchy cut",  1, 0,  78, 92, 82, 68, 46, 26, 0, 0.22f, 0.00f, 0.14f,  0.00f, 1 },
        { "Freddie Mercury",  "Bohemian Crown",    "Rock",      "Majestic operatic projection | Golden console | Wide",     10, 1,  68, 78, 82, 72, 62, 10, 0, 0.18f, 0.00f, 0.20f,  0.00f, 0 },
        { "Fred Again",       "Delilah Mist",      "Electronic","Intimate chopped-vocal shimmer | Warm tape | Club space",   6, 0,  80, 66, 84, 62, 74, 68, 1, 0.16f, 0.20f, 0.38f,  0.04f, 2 },
        { "Daft Punk",        "Prism Droid",       "Electronic","Hyper-locked crisp synth voice | Dimension chorus | Clean", 9, 0,  94, 76, 86, 54, 58, 99, 2, 0.24f, 0.36f, 0.28f,  0.10f, 1 },
        { "Clairo",           "Lo-Fi Blossom",     "Indie",     "Psych Grain bedroom tape | Warm rounded lows | Cozy",     0, 1,  54, 44, 70, 70, 50, 34, 5, 0.12f, 0.16f, 0.14f,  0.00f, 2 },

        // ---- EXPANDED MODERN TRAP / MELODIC / DRILL / UNDERGROUND (22 ICONS) ----
        { "Lil Durk",         "Voice Of Streets",  "Trap",      "Emotional raspy autotune | Crisp cut | Dark pain hall",   6, 0,  78, 84, 80, 62, 58, 94, 4, 0.00f, 0.00f, 0.20f,  0.00f, 2 },
        { "Rod Wave",         "Soul Pain Ballad",  "Melodic",   "Warm soulful tube chest | Lush emotional hall | Glide",   4, 0,  66, 70, 74, 78, 68, 76, 0, 0.00f, 0.00f, 0.24f, -0.04f, 0 },
        { "NBA YoungBoy",     "Baton Rouge Raw",   "Trap",      "Raw forward melodic grit | Fast tune | Punchy presence",  1, 0,  80, 88, 78, 64, 48, 92, 4, 0.00f, 0.00f, 0.14f,  0.00f, 1 },
        { "Kodak Black",      "Sniper Raspy",      "Trap",      "Gritty analog tube edge | Distinctive mid cut | Slap",    9, 0,  70, 84, 72, 68, 44, 78, 0, 0.00f, 0.00f, 0.10f, -0.04f, 4 },
        { "Lil Tecca",        "Ransom Gloss",      "Melodic",   "Velvet Silk bright pop-trap | Clean tune | Bouncy echo",  7, 0,  78, 74, 88, 54, 56, 92, 3, 0.14f, 0.00f, 0.22f,  0.04f, 1 },
        { "NLE Choppa",       "Shotta Punch",      "Hip-Hop",   "Hard-hitting dry front punch | Razor 3kHz bite | Tight",  2, 0,  58, 90, 78, 68, 22, 24, 4, 0.00f, 0.00f, 0.06f,  0.00f, 4 },
        { "Pooh Shiesty",     "Memphis Ice",       "Trap",      "Cold crisp Memphis vocal | Tight 1176 slam | Dark room",  10, 0, 56, 86, 74, 72, 26, 20, 0, 0.00f, 0.00f, 0.06f, -0.06f, 4 },
        { "Key Glock",        "Glizock Crisp",     "Trap",      "Confident bold mid-chest | Clean console glue | Dry",     4, 0,  52, 86, 76, 74, 20, 12, 1, 0.00f, 0.00f, 0.04f, -0.05f, 4 },
        { "BigXthaPlug",      "Texas Baritone",    "Hip-Hop",   "Massive booming baritone | Heavy punch | Tight slap",     2, 0,  54, 90, 70, 86, 24, 10, 0, 0.12f, 0.00f, 0.06f, -0.10f, 4 },
        { "BossMan Dlow",     "Pot Scraper",       "Trap",      "Raw street authority | Chrome Fuzz edge | Forward cut",   7, 0,  62, 90, 76, 72, 24, 18, 4, 0.00f, 0.00f, 0.06f, -0.04f, 4 },
        { "Baby Keem",        "Hillbillies Edge",  "Hip-Hop",   "Playful sharp presence | Dynamic punch | Creative echo",  9, 0,  74, 84, 82, 60, 46, 62, 2, 0.12f, 0.00f, 0.14f,  0.06f, 1 },
        { "JID",              "DiCaprio Razor",    "Hip-Hop",   "Hyper-articulate lyrical speed | Zero mud | Tight air",   1, 0,  54, 88, 82, 62, 22, 16, 0, 0.00f, 0.00f, 0.06f,  0.02f, 4 },
        { "Denzel Curry",     "Meltdown Drive",    "Hip-Hop",   "Aggressive Chrome Fuzz energy | Hard FET bite | Raw",     4, 0,  72, 94, 80, 68, 30, 14, 4, 0.14f, 0.00f, 0.08f,  0.00f, 4 },
        { "Ski Mask",         "Fast Flow Bite",    "Trap",      "Punchy cartoon-sharp articulation | Bright cut | Slap",   6, 0,  66, 90, 84, 58, 28, 26, 2, 0.12f, 0.00f, 0.08f,  0.06f, 4 },
        { "Rich Amiri",       "One Call Cloud",    "Pluggnb",   "Deep melodic pluggnb tune | Velvet Silk air | Wide halo", 3, 0,  82, 74, 84, 64, 68, 94, 3, 0.14f, 0.14f, 0.28f, -0.04f, 2 },
        { "OsamaSon",         "Flexx Rage",        "Rage",      "High-energy Chrome Fuzz distortion | 0ms snap | Bright",  0, 3,  94, 94, 88, 48, 50, 98, 4, 0.18f, 0.00f, 0.16f,  0.14f, 1 },
        { "Ian",              "Valedictorian",     "Trap",      "Modern crisp ATL-inspired tune | Clean air | Bounce",     2, 0,  78, 80, 84, 58, 52, 92, 2, 0.12f, 0.00f, 0.18f,  0.00f, 1 },
        { "Tory Lanez",       "Chixtape Velvet",   "R&B/Trap",  "Velvet Silk 80s gloss | Smooth pitch lock | Lush plate",  8, 0,  74, 70, 86, 62, 66, 86, 3, 0.14f, 0.18f, 0.26f,  0.00f, 2 },
        { "A Boogie",         "Hoodie Melodic",    "Melodic",   "NYC emotional auto-croon | Crisp air | Warm hall tail",   5, 0,  76, 74, 84, 58, 62, 93, 3, 0.10f, 0.00f, 0.22f,  0.04f, 2 },
        { "Lil Tjay",         "Bronx Cry",         "Melodic",   "High melodic trap sheen | Tight lock | Wide reverb",      11, 0, 78, 76, 86, 54, 66, 94, 3, 0.12f, 0.00f, 0.26f,  0.06f, 2 },
        { "Pop Smoke",        "Woo Baritone",      "Drill",     "Thunderous gravelly baritone | Heavy FET | Dark plate",   1, 0,  64, 92, 72, 90, 36, 18, 4, 0.14f, 0.00f, 0.10f, -0.14f, 4 },
        { "Fivio Foreign",    "Brooklyn Drill",    "Drill",     "Gritty energetic drill cut | Aggressive punch | Tight",   6, 0,  60, 90, 78, 74, 28, 22, 4, 0.12f, 0.00f, 0.08f, -0.06f, 4 },

        // ---- EXPANDED R&B / ALT / UK / AFRO / LATIN / DESI (16 ICONS) ----
        { "Steve Lacy",       "Gemini Psych",      "Alt R&B",   "Psych Grain warm tape flutter | Indie chorus | Intimate", 9, 0,  74, 58, 72, 68, 56, 42, 5, 0.10f, 0.26f, 0.18f,  0.00f, 2 },
        { "Omar Apollo",      "Ivory Silk",        "R&B/Pop",   "Velvet Silk falsetto polish | Warm analog lows | Hall",   2, 0,  68, 60, 82, 68, 64, 54, 3, 0.10f, 0.14f, 0.24f,  0.00f, 2 },
        { "Victoria Monet",   "Jaguar Velvet",     "R&B",       "Lush golden R&B groove | Velvet Silk air | Warm stack",   5, 0,  66, 66, 84, 70, 56, 48, 3, 0.16f, 0.12f, 0.22f,  0.00f, 2 },
        { "Coco Jones",       "ICU Gold",          "R&B/Soul",  "Commanding soulful clarity | Warm tube glow | Grand",     10, 0, 62, 70, 82, 72, 64, 36, 0, 0.10f, 0.00f, 0.22f,  0.00f, 0 },
        { "Cleo Sol",         "Mother Tape",       "Soul",      "Psych Grain warm vintage tape | Intimate breath | Cozy",  7, 1,  56, 48, 70, 76, 58, 22, 5, 0.00f, 0.00f, 0.16f,  0.00f, 2 },
        { "Dave",             "Psychodrama Clean", "UK Rap",    "Ultra-intimate storytelling clarity | Dry warm chest",    4, 0,  46, 80, 74, 74, 20, 10, 1, 0.00f, 0.00f, 0.04f,  0.00f, 4 },
        { "Skepta",           "Shutdown Grime",    "UK Grime",  "Punchy London console bite | Chrome Fuzz edge | Dry",     9, 0,  58, 90, 78, 74, 22, 12, 4, 0.00f, 0.00f, 0.06f, -0.06f, 4 },
        { "RAYE",             "Escapism Brass",    "Pop/Soul",  "Dramatic soulful projection | Velvet Silk sheen | Hall",  0, 0,  68, 74, 86, 68, 62, 44, 3, 0.12f, 0.00f, 0.24f,  0.00f, 2 },
        { "Ayra Starr",       "Rush Sparkle",      "Afrobeats", "Glossy bright Afro-pop sheen | Crisp tune | Airy bounce", 6, 0,  72, 68, 90, 56, 56, 76, 3, 0.14f, 0.00f, 0.24f,  0.04f, 1 },
        { "Asake",            "Amapiano Choir",    "Afrobeats", "Bold rhythmic street-afro | Wide double | Groove echo",   2, 0,  74, 80, 78, 72, 56, 72, 0, 0.22f, 0.00f, 0.18f, -0.04f, 1 },
        { "Rauw Alejandro",   "Saturno Neon",      "Latin",     "Futuristic synth-reggaeton | Velvet Silk | Chorus glow",  1, 0,  80, 74, 86, 60, 64, 86, 3, 0.14f, 0.20f, 0.26f,  0.02f, 1 },
        { "Myke Towers",      "Lala Smooth",       "Reggaeton", "Confident smooth baritone flow | Tight bounce | Crisp",   7, 0,  66, 80, 78, 74, 46, 70, 1, 0.10f, 0.00f, 0.14f, -0.04f, 1 },
        { "Yo Yo Honey Singh","Desi Kalakaar",     "Desi Pop",  "Big punchy party vocal | Bright cut | Club slapback",     4, 0,  70, 86, 82, 70, 42, 68, 4, 0.16f, 0.00f, 0.14f,  0.00f, 4 },
        { "Hanumankind",      "Big Dawgs Grit",    "Desi Rap",  "Chrome Fuzz aggressive bite | Hard FET punch | Dry",      2, 0,  66, 92, 78, 74, 22, 10, 4, 0.10f, 0.00f, 0.06f, -0.04f, 4 },
        { "Talwiinder",       "Undercover Mist",   "Punjabi",   "Moody dark Psych Grain vibe | Lush reverb | Smooth tune", 6, 0,  78, 68, 78, 64, 72, 82, 5, 0.10f, 0.18f, 0.28f, -0.04f, 2 },
        { "Anuv Jain",        "Husn Whisper",      "Indie",     "Intimate warm acoustic vocal | Soft tape | Delicate hall",0, 1,  48, 46, 76, 68, 52, 26, 1, 0.00f, 0.00f, 0.16f,  0.00f, 2 },

        // ---- 8 UNIQUE VOCAL TEXTURE SIGNATURE PRESETS ----
        { "Velvet Silk Texture","Glossy Sheen",    "Texture",   "Velvet Silk harmonic air | Expensive Pop/R&B vocal coat", 6, 0,  76, 64, 90, 64, 54, 60, 3, 0.10f, 0.12f, 0.24f,  0.00f, 2 },
        { "Chrome Rage Texture","Metal Grit",      "Texture",   "Chrome Fuzz mid-transistor crunch | Yeat/Future bite",    0, 0,  90, 92, 82, 62, 52, 92, 4, 0.18f, 0.00f, 0.18f, -0.08f, 1 },
        { "Psych Analog Warble","Tape Flutter",    "Texture",   "Psych Grain stereo tape drift | Yaddi/Tame Impala bloom", 7, 0,  88, 62, 70, 68, 74, 68, 5, 0.12f, 0.30f, 0.28f,  0.00f, 2 },
        { "Crystal Glass Vox",  "Prism Air",       "Texture",   "Hyper-clean Velvet Silk sparkle | Shimmering diamond top",4, 1,  80, 60, 96, 48, 68, 72, 3, 0.16f, 0.14f, 0.38f,  0.08f, 2 },
        { "Midnight Vinyl Tape","Lo-Fi Nostalgia", "Texture",   "Psych Grain warm cassette rolloff | Intimate dusty mids", 5, 0,  76, 56, 52, 76, 58, 48, 5, 0.08f, 0.18f, 0.14f, -0.06f, 2 },
        { "Molten Tube Drive",  "12AX7 Warmth",    "Texture",   "Rich asymmetric Tube triode harmonics | Bold chest glow", 9, 0,  74, 84, 74, 76, 44, 46, 0, 0.00f, 0.00f, 0.14f,  0.00f, 4 },
        { "Cyberpunk 2093 Vox", "Chrome Dystopia", "Texture",   "Chrome Fuzz + deep formant shift | Sci-fi vocal armor",   1, 0,  94, 88, 76, 64, 72, 96, 4, 0.24f, 0.22f, 0.30f, -0.22f, 2 },
        { "Ethereal Ghost Silk","Floating Halo",   "Texture",   "Velvet Silk + airy shimmer cloud | Dreamy ethereal mist", 9, 2,  86, 54, 92, 52, 86, 66, 3, 0.16f, 0.22f, 0.44f,  0.06f, 0 }
    };

    for (const auto& r : kArtistRecipes)
        addPreset(r.artist, r.scroll, r.genre, r.tagline, VocalCategory::Main, r.keyRoot, r.scale, recipeToParams(r));

    // Apply authentic Grammy/studio-researched micro-calibration to flagship artist presets
    auto refinePreset = [&](const juce::String& exactArtist, std::map<juce::String, float> tweaks)
    {
        for (auto& p : presets)
        {
            if (p.artist.equalsIgnoreCase(exactArtist))
            {
                for (const auto& kv : tweaks)
                    p.params[kv.first] = kv.second;
                break;
            }
        }
    };

    // Future (Seth Firkins 'Draco' inspired: rich 88Hz HPF, crisp presence, bright 10.5k shine, 5.5k de-ess, 18ms tight room, subtle Dimension-D width)
    refinePreset("FUTURE", {
        { "found_hpf", 88.0f }, { "eq_body", 0.6f }, { "eq_mud", -1.8f }, { "eq_presence", 0.8f }, { "eq_air", 3.2f },
        { "deess_freq", 5550.0f }, { "deess_amount", 0.44f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.14f }, { "chorus_depth", 0.32f },
        { "rev_predelay", 18.0f }, { "rev_decay", 0.38f }, { "rev_mix", 0.16f },
        { "delay_div", 1.0f }, { "delay_mix", 0.12f }
    });

    // The Weeknd (Illangelo 'After Hours': smooth natural-polished tune, 44ms lush Lexicon plate, Velvet Silk air)
    refinePreset("THE WEEKND", {
        { "found_hpf", 80.0f }, { "tune_speed", 0.62f }, { "tune_humanize", 0.36f },
        { "eq_body", 0.9f }, { "eq_mud", -1.8f }, { "eq_presence", 1.8f }, { "eq_air", 3.2f },
        { "sat_mode", 3.0f }, { "sat_drive", 0.24f },
        { "rev_predelay", 44.0f }, { "rev_decay", 0.60f }, { "rev_mix", 0.22f }
    });

    // Yeat (Melodic Rage: fast expressive tune, ADAA Chrome Fuzz + heavy punch, thick chest low-mids, subtle harmony wall, dark Lexicon hall)
    refinePreset("YEAT", {
        { "found_hpf", 84.0f }, { "tune_speed", 0.88f }, { "tune_humanize", 0.18f },
        { "comp_ratio", 7.2f }, { "comp_amount", 0.68f },
        { "eq_body", 2.0f }, { "eq_mud", -1.2f }, { "eq_presence", 0.6f }, { "eq_air", 1.8f },
        { "sat_mode", 4.0f }, { "sat_drive", 0.46f },
        { "harm_on", 1.0f }, { "harm_mix", 0.15f }, { "harm_mode", 3.0f },
        { "rev_predelay", 20.0f }, { "rev_decay", 0.66f }, { "rev_mix", 0.24f }
    });

    // Yaddi / Lil Yachty (Concrete Psych: phase-coherent Psych Grain vintage tape + Roland Dimension-D chorus + 36ms hall)
    refinePreset("YADDI (LIL YACHTY)", {
        { "found_hpf", 78.0f }, { "tune_speed", 0.86f }, { "tune_humanize", 0.20f },
        { "eq_body", 1.2f }, { "eq_mud", -1.4f }, { "eq_presence", 1.2f }, { "eq_air", 2.2f },
        { "sat_mode", 5.0f }, { "sat_drive", 0.36f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.26f }, { "chorus_depth", 0.48f },
        { "rev_predelay", 36.0f }, { "rev_decay", 0.62f }, { "rev_mix", 0.24f },
        { "delay_div", 2.0f }, { "delay_mix", 0.16f }
    });

    // =========================================================================
    // B. 25 DEDICATED AD-LIB PRESETS (Radio, Throw, Auto-Pan, Shimmer, Hype)
    // =========================================================================
    addPreset("Travis Ad-Lib", "Astral Throw", "Ad-Lib", "Wide ping-pong 1/8D throw | Hard autotune | Shimmer orbit", VocalCategory::Adlib, 1, 0, {
        { "macro_style", 90 }, { "macro_intensity", 82 }, { "macro_air", 76 }, { "macro_body", 34 }, { "macro_space", 88 }, { "macro_tune", 98 },
        { "found_hpf", 180.0f }, { "tune_speed", 0.99f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.42f }, { "adlib_pan_depth", 0.55f }, { "adlib_pan_rate", 0.65f },
        { "delay_mix", 0.54f }, { "delay_fb", 0.62f }, { "delay_div", 2.0f }, { "rev_mix", 0.56f }, { "rev_decay", 0.82f }, { "rev_shimmer", 0.48f }, { "stereo_width", 1.45f }
    });

    addPreset("Radio Megaphone", "Vintage Vox", "Ad-Lib", "Classic telephone bandpass | Tube megaphone crunch | Slap echo", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 88 }, { "macro_intensity", 84 }, { "macro_air", 32 }, { "macro_body", 20 }, { "macro_space", 54 }, { "macro_tune", 70 },
        { "found_hpf", 240.0f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.92f }, { "adlib_pan_depth", 0.25f },
        { "sat_drive", 0.74f }, { "sat_mode", 0.0f }, { "delay_mix", 0.36f }, { "delay_div", 1.0f }, { "rev_mix", 0.30f }
    });

    addPreset("Telephone Throw", "Hotline Echo", "Ad-Lib", "Crisp lo-fi phone filter | Long quarter-note ping-pong tails", VocalCategory::Adlib, 6, 0, {
        { "macro_style", 84 }, { "macro_intensity", 74 }, { "macro_air", 28 }, { "macro_body", 18 }, { "macro_space", 76 }, { "macro_tune", 80 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.88f }, { "delay_mix", 0.52f }, { "delay_fb", 0.58f }, { "delay_div", 0.0f }, { "rev_mix", 0.40f }
    });

    addPreset("Carti Vamp Ad-Lib", "Crimson Echo", "Ad-Lib", "Hyper-driven screech presence | Fast pan | Huge dark cave", VocalCategory::Adlib, 4, 3, {
        { "macro_style", 95 }, { "macro_intensity", 96 }, { "macro_air", 84 }, { "macro_body", 28 }, { "macro_space", 82 }, { "macro_tune", 98 },
        { "found_hpf", 210.0f }, { "tune_speed", 0.99f }, { "tune_formant", 0.30f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.35f }, { "adlib_pan_depth", 0.75f }, { "adlib_pan_rate", 1.2f },
        { "sat_drive", 0.86f }, { "sat_mode", 2.0f }, { "delay_mix", 0.48f }, { "delay_fb", 0.55f }, { "rev_mix", 0.48f }, { "rev_decay", 0.78f }
    });

    addPreset("Lunar Orbit", "Swirling Halo", "Ad-Lib", "Hypnotic stereo auto-pan | Ethereal octave shimmer | Mist", VocalCategory::Adlib, 9, 0, {
        { "macro_style", 92 }, { "macro_intensity", 64 }, { "macro_air", 88 }, { "macro_body", 32 }, { "macro_space", 92 }, { "macro_tune", 78 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.25f }, { "adlib_pan_depth", 0.88f }, { "adlib_pan_rate", 0.45f },
        { "harm_on", 1.0f }, { "harm_mix", 0.32f }, { "harm_mode", 1.0f }, { "rev_mix", 0.62f }, { "rev_decay", 0.88f }, { "rev_shimmer", 0.65f }, { "stereo_width", 1.6f }
    });

    addPreset("Whisper Ghost", "Shadow Breath", "Ad-Lib", "Ultra-airy whispered ad-lib | Wide chorus | Soft cathedral", VocalCategory::Adlib, 7, 0, {
        { "macro_style", 76 }, { "macro_intensity", 52 }, { "macro_air", 96 }, { "macro_body", 24 }, { "macro_space", 84 }, { "macro_tune", 48 },
        { "found_hpf", 220.0f }, { "eq_air", 8.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.48f }, { "rev_mix", 0.58f }, { "rev_decay", 0.84f }, { "rev_shimmer", 0.52f }
    });

    addPreset("Hype Wide Shout", "Arena Callout", "Ad-Lib", "Big stereo hype double | Punchy limiter | Stadium slapback", VocalCategory::Adlib, 2, 0, {
        { "macro_style", 78 }, { "macro_intensity", 90 }, { "macro_air", 78 }, { "macro_body", 52 }, { "macro_space", 68 }, { "macro_tune", 40 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.68f }, { "dbl_width", 1.0f }, { "comp_amount", 0.85f }, { "delay_mix", 0.34f }, { "delay_div", 4.0f }, { "rev_mix", 0.42f }
    });

    addPreset("Submerged Cave", "Abyssal Ad-Lib", "Ad-Lib", "Dark underwater tone | Deep sub octave | Massive cavern tail", VocalCategory::Adlib, 3, 0, {
        { "macro_style", 88 }, { "macro_intensity", 66 }, { "macro_air", 18 }, { "macro_body", 82 }, { "macro_space", 92 }, { "macro_tune", 84 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.58f }, { "harm_on", 1.0f }, { "harm_mix", 0.44f }, { "harm_mode", 0.0f },
        { "eq_air", -4.5f }, { "rev_mix", 0.66f }, { "rev_decay", 0.90f }, { "rev_shimmer", 0.12f }
    });

    addPreset("Ping-Pong Spark", "1/8 Bounce", "Ad-Lib", "Tight stereo L-R bounce | Clean tucked lead-safe EQ", VocalCategory::Adlib, 5, 0, {
        { "macro_style", 74 }, { "macro_intensity", 72 }, { "macro_air", 82 }, { "macro_body", 36 }, { "macro_space", 78 }, { "macro_tune", 76 },
        { "found_hpf", 170.0f }, { "delay_mix", 0.56f }, { "delay_fb", 0.54f }, { "delay_div", 1.0f }, { "delay_pingpong", 1.0f }, { "rev_mix", 0.34f }
    });

    addPreset("Neon Dimension", "80s Chorus Ad-Lib", "Ad-Lib", "Lush 4-voice Dimension chorus | Bright pop echo", VocalCategory::Adlib, 10, 1, {
        { "macro_style", 82 }, { "macro_intensity", 66 }, { "macro_air", 86 }, { "macro_body", 44 }, { "macro_space", 74 }, { "macro_tune", 72 },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.65f }, { "chorus_depth", 0.78f }, { "delay_mix", 0.36f }, { "rev_mix", 0.42f }, { "rev_shimmer", 0.30f }
    });

    addPreset("Siren Backing", "Celestial Choir", "Ad-Lib", "High-octave + fifth angelic shimmer | Dreamy floating mist", VocalCategory::Adlib, 9, 2, {
        { "macro_style", 94 }, { "macro_intensity", 60 }, { "macro_air", 92 }, { "macro_body", 38 }, { "macro_space", 94 }, { "macro_tune", 82 },
        { "harm_on", 1.0f }, { "harm_mix", 0.55f }, { "harm_mode", 2.0f }, { "rev_mix", 0.68f }, { "rev_decay", 0.90f }, { "rev_shimmer", 0.72f }
    });

    addPreset("Street Slapback", "Raw Corner", "Ad-Lib", "Gritty hip-hop slapback ad-lib | Fast punch | Wide edges", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 68 }, { "macro_intensity", 86 }, { "macro_air", 66 }, { "macro_body", 58 }, { "macro_space", 44 }, { "macro_tune", 20 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.38f }, { "sat_drive", 0.62f }, { "delay_mix", 0.40f }, { "delay_div", 4.0f }, { "rev_mix", 0.22f }
    });

    addPreset("Bollywood Ethereal", "Aalap Mist", "Ad-Lib", "Floating classical backing | Velvet shimmer | Wide panning", VocalCategory::Adlib, 9, 0, {
        { "macro_style", 82 }, { "macro_intensity", 54 }, { "macro_air", 86 }, { "macro_body", 52 }, { "macro_space", 90 }, { "macro_tune", 50 },
        { "adlib_on", 1.0f }, { "adlib_pan_depth", 0.48f }, { "adlib_pan_rate", 0.30f },
        { "delay_mix", 0.40f }, { "delay_fb", 0.52f }, { "rev_mix", 0.64f }, { "rev_decay", 0.88f }, { "rev_shimmer", 0.56f }
    });

    addPreset("Midnight Radio", "Lo-Fi Static", "Ad-Lib", "Warm tape filtered ad-lib | Subtle swirl | Nostalgic bloom", VocalCategory::Adlib, 8, 0, {
        { "macro_style", 80 }, { "macro_intensity", 64 }, { "macro_air", 34 }, { "macro_body", 48 }, { "macro_space", 68 }, { "macro_tune", 68 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.74f }, { "sat_drive", 0.58f }, { "sat_mode", 1.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.32f }, { "rev_mix", 0.44f }
    });

    addPreset("1/16 Stutter Throw", "Kinetic Echo", "Ad-Lib", "Fast 1/16 rhythmic trap bounce | Crisp filtered presence", VocalCategory::Adlib, 1, 0, {
        { "macro_style", 86 }, { "macro_intensity", 80 }, { "macro_air", 80 }, { "macro_body", 38 }, { "macro_space", 72 }, { "macro_tune", 92 },
        { "delay_mix", 0.52f }, { "delay_fb", 0.60f }, { "delay_div", 3.0f }, { "delay_pingpong", 1.0f }, { "rev_mix", 0.34f }
    });

    addPreset("Future Ad-Lib", "Pluto Bounce", "Ad-Lib", "Dark tuned trap ad-lib | Dotted-eighth ping-pong | Grit", VocalCategory::Adlib, 2, 0, {
        { "macro_style", 84 }, { "macro_intensity", 84 }, { "macro_air", 66 }, { "macro_body", 52 }, { "macro_space", 78 }, { "macro_tune", 96 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.46f }, { "delay_mix", 0.50f }, { "delay_fb", 0.56f }, { "delay_div", 2.0f }, { "rev_mix", 0.46f }
    });

    addPreset("Yeat Bell Ad-Lib", "Alien Orbit", "Ad-Lib", "Sweeping stereo pan | Hard formant lock | Arcane bite", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 94 }, { "macro_intensity", 92 }, { "macro_air", 80 }, { "macro_body", 38 }, { "macro_space", 80 }, { "macro_tune", 98 },
        { "tune_formant", -0.22f }, { "adlib_on", 1.0f }, { "adlib_pan_depth", 0.80f }, { "adlib_pan_rate", 0.95f }, { "delay_mix", 0.48f }, { "rev_mix", 0.44f }
    });

    addPreset("Weeknd Falsetto Echo", "Afterhours Mist", "Ad-Lib", "Silky cathedral falsetto throw | Lush chorus | Shimmer", VocalCategory::Adlib, 6, 0, {
        { "macro_style", 86 }, { "macro_intensity", 60 }, { "macro_air", 90 }, { "macro_body", 38 }, { "macro_space", 92 }, { "macro_tune", 72 },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.40f }, { "delay_mix", 0.44f }, { "rev_mix", 0.66f }, { "rev_decay", 0.88f }, { "rev_shimmer", 0.58f }
    });

    addPreset("SZA Backing Whisper", "Velvet Side", "Ad-Lib", "Warm neo-soul backing pocket | Soft tape | Intimate hall", VocalCategory::Adlib, 3, 0, {
        { "macro_style", 72 }, { "macro_intensity", 52 }, { "macro_air", 74 }, { "macro_body", 64 }, { "macro_space", 78 }, { "macro_tune", 56 },
        { "adlib_on", 1.0f }, { "adlib_pan_depth", 0.42f }, { "sat_mode", 1.0f }, { "rev_mix", 0.54f }, { "rev_decay", 0.76f }
    });

    addPreset("Drill Hype Ad-Lib", "UK Shadow", "Ad-Lib", "Telephone-filtered UK drill shout | Tight 1/8 bounce", VocalCategory::Adlib, 1, 0, {
        { "macro_style", 80 }, { "macro_intensity", 90 }, { "macro_air", 48 }, { "macro_body", 34 }, { "macro_space", 56 }, { "macro_tune", 24 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.72f }, { "comp_amount", 0.86f }, { "delay_mix", 0.42f }, { "delay_div", 1.0f }, { "rev_mix", 0.28f }
    });

    addPreset("Afro Bounce Ad-Lib", "Tropical Ping", "Ad-Lib", "Bouncy rhythmic stereo ping-pong | Clean breezy top", VocalCategory::Adlib, 5, 0, {
        { "macro_style", 76 }, { "macro_intensity", 68 }, { "macro_air", 84 }, { "macro_body", 44 }, { "macro_space", 74 }, { "macro_tune", 76 },
        { "delay_mix", 0.52f }, { "delay_fb", 0.48f }, { "delay_div", 2.0f }, { "delay_pingpong", 1.0f }, { "rev_mix", 0.36f }
    });

    addPreset("Pop Angel Throw", "Crystal Tail", "Ad-Lib", "Bright Ari/Sabrina style airy throw | Shimmering decay", VocalCategory::Adlib, 4, 1, {
        { "macro_style", 84 }, { "macro_intensity", 62 }, { "macro_air", 94 }, { "macro_body", 34 }, { "macro_space", 88 }, { "macro_tune", 68 },
        { "found_hpf", 190.0f }, { "eq_air", 7.2f }, { "delay_mix", 0.46f }, { "rev_mix", 0.58f }, { "rev_shimmer", 0.60f }
    });

    addPreset("Punjabi Hype Shout", "Bhangra Arena", "Ad-Lib", "Wide crowd-ready shout | Punchy slapback | Golden grit", VocalCategory::Adlib, 7, 1, {
        { "macro_style", 76 }, { "macro_intensity", 90 }, { "macro_air", 78 }, { "macro_body", 58 }, { "macro_space", 66 }, { "macro_tune", 50 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.58f }, { "delay_mix", 0.38f }, { "delay_div", 4.0f }, { "rev_mix", 0.40f }
    });

    addPreset("Hyperpop Glitch Echo", "Laser Pan", "Ad-Lib", "Fast sweeping stereo pan | Bright formant | 1/16 throw", VocalCategory::Adlib, 11, 0, {
        { "macro_style", 96 }, { "macro_intensity", 88 }, { "macro_air", 92 }, { "macro_body", 26 }, { "macro_space", 82 }, { "macro_tune", 98 },
        { "tune_formant", 0.35f }, { "adlib_on", 1.0f }, { "adlib_pan_depth", 0.90f }, { "adlib_pan_rate", 1.8f }, { "delay_mix", 0.54f }, { "delay_div", 3.0f }
    });

    addPreset("Walkie Talkie Vox", "Static Command", "Ad-Lib", "Tight band-limited intercom FX | Heavy saturation | Dry", VocalCategory::Adlib, 0, 0, {
        { "macro_style", 90 }, { "macro_intensity", 88 }, { "macro_air", 15 }, { "macro_body", 15 }, { "macro_space", 26 }, { "macro_tune", 30 },
        { "adlib_on", 1.0f }, { "adlib_radio", 0.98f }, { "sat_drive", 0.84f }, { "delay_mix", 0.16f }, { "rev_mix", 0.14f }
    });

    // =========================================================================
    // C. 20 DEDICATED VOCAL DOUBLE & HARMONY STACK PRESETS
    // =========================================================================
    addPreset("Pop Wide Double", "Stereo Silk", "Double", "Ultra-wide L/R chorus stack | Clean center pocket for lead", VocalCategory::Double, 2, 1, {
        { "macro_style", 72 }, { "macro_intensity", 68 }, { "macro_air", 86 }, { "macro_body", 48 }, { "macro_space", 54 }, { "macro_tune", 76 },
        { "found_hpf", 130.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.88f }, { "dbl_detune", 0.42f }, { "dbl_width", 1.0f },
        { "comp_amount", 0.74f }, { "rev_mix", 0.32f }, { "stereo_width", 1.55f }
    });

    addPreset("Tight Studio Stack", "Micro Unison", "Double", "Precision subtle detune | Zero phase wash | Thick hook glue", VocalCategory::Double, 6, 0, {
        { "macro_style", 58 }, { "macro_intensity", 72 }, { "macro_air", 78 }, { "macro_body", 60 }, { "macro_space", 34 }, { "macro_tune", 72 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.72f }, { "dbl_detune", 0.24f }, { "dbl_width", 0.85f }, { "comp_amount", 0.72f }, { "rev_mix", 0.20f }
    });

    addPreset("R&B Velvet Double", "Warm Satin Stack", "Double", "Lush warm R&B backing layers | Tube sheen | Soft chorus", VocalCategory::Double, 3, 0, {
        { "macro_style", 68 }, { "macro_intensity", 58 }, { "macro_air", 70 }, { "macro_body", 72 }, { "macro_space", 62 }, { "macro_tune", 62 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.84f }, { "dbl_detune", 0.38f }, { "dbl_width", 0.95f },
        { "sat_drive", 0.44f }, { "sat_mode", 0.0f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.24f }, { "rev_mix", 0.38f }
    });

    addPreset("Sub-Octave Double", "Obsidian Chest", "Double", "Deep -12st sub octave + wide stereo double | Hook weight", VocalCategory::Double, 1, 0, {
        { "macro_style", 84 }, { "macro_intensity", 78 }, { "macro_air", 62 }, { "macro_body", 84 }, { "macro_space", 50 }, { "macro_tune", 86 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.76f }, { "dbl_width", 0.92f },
        { "harm_on", 1.0f }, { "harm_mix", 0.56f }, { "harm_mode", 0.0f }, { "rev_mix", 0.30f }
    });

    addPreset("Angelic High Octave", "Celestial Layer", "Double", "+12st silky upper octave shimmer | Wide dreamy halo", VocalCategory::Double, 4, 1, {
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

    addPreset("Trap Hook Double", "Wide Auto-Stack", "Double", "Hard-tuned wide stereo hook layer | Crispy top | Bounce", VocalCategory::Double, 10, 0, {
        { "macro_style", 84 }, { "macro_intensity", 84 }, { "macro_air", 84 }, { "macro_body", 50 }, { "macro_space", 66 }, { "macro_tune", 96 },
        { "tune_speed", 0.97f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.88f }, { "dbl_detune", 0.46f }, { "dbl_width", 1.0f },
        { "delay_mix", 0.30f }, { "rev_mix", 0.36f }
    });

    addPreset("Indie Tape Double", "Analog Chorus Bed", "Double", "Lo-fi warm tape unison | Organic pitch drift | Cozy width", VocalCategory::Double, 0, 1, {
        { "macro_style", 70 }, { "macro_intensity", 58 }, { "macro_air", 64 }, { "macro_body", 68 }, { "macro_space", 56 }, { "macro_tune", 34 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.80f }, { "dbl_detune", 0.52f }, { "sat_drive", 0.54f }, { "sat_mode", 1.0f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.32f }, { "rev_mix", 0.34f }
    });

    addPreset("Astral Fifth Stack", "Anthem Harmony", "Double", "Epic +7 semitone fifth harmony + wide stereo double", VocalCategory::Double, 9, 0, {
        { "macro_style", 88 }, { "macro_intensity", 74 }, { "macro_air", 82 }, { "macro_body", 58 }, { "macro_space", 72 }, { "macro_tune", 80 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.74f }, { "harm_on", 1.0f }, { "harm_mix", 0.54f }, { "harm_mode", 2.0f },
        { "rev_mix", 0.44f }, { "rev_decay", 0.72f }, { "rev_shimmer", 0.34f }
    });

    addPreset("Whisper L/R Backing", "Airy Side Pocket", "Double", "High-passed silky whisper sides | Zero clash with center", VocalCategory::Double, 7, 0, {
        { "macro_style", 74 }, { "macro_intensity", 54 }, { "macro_air", 96 }, { "macro_body", 20 }, { "macro_space", 60 }, { "macro_tune", 58 },
        { "found_hpf", 220.0f }, { "eq_air", 7.6f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.94f }, { "dbl_detune", 0.44f }, { "dbl_width", 1.0f },
        { "deess_amount", 0.78f }, { "rev_mix", 0.36f }, { "stereo_width", 1.6f }
    });

    addPreset("Octave Anthem Wall", "Full Dual-Octave", "Double", "Huge chorus wall combining sub + high octave + wide double", VocalCategory::Double, 7, 1, {
        { "macro_style", 90 }, { "macro_intensity", 84 }, { "macro_air", 86 }, { "macro_body", 74 }, { "macro_space", 70 }, { "macro_tune", 82 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.86f }, { "harm_on", 1.0f }, { "harm_mix", 0.62f }, { "harm_mode", 3.0f },
        { "sat_drive", 0.50f }, { "sat_mode", 2.0f }, { "rev_mix", 0.42f }, { "rev_shimmer", 0.32f }
    });

    addPreset("Dreamy Chorus Double", "Nebula Unison", "Double", "Silky BBD Dimension chorus + wide micro-detune + delay", VocalCategory::Double, 6, 0, {
        { "macro_style", 82 }, { "macro_intensity", 62 }, { "macro_air", 84 }, { "macro_body", 56 }, { "macro_space", 76 }, { "macro_tune", 68 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.78f }, { "dbl_detune", 0.48f },
        { "chorus_on", 1.0f }, { "chorus_mix", 0.52f }, { "chorus_depth", 0.68f }, { "delay_mix", 0.28f }, { "rev_mix", 0.46f }
    });

    addPreset("K-Pop Crisp Stack", "Diamond Unison", "Double", "Ultra-tight high-sheen K-Pop chorus double | Bright air", VocalCategory::Double, 7, 1, {
        { "macro_style", 76 }, { "macro_intensity", 72 }, { "macro_air", 92 }, { "macro_body", 46 }, { "macro_space", 50 }, { "macro_tune", 80 },
        { "found_hpf", 145.0f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.86f }, { "dbl_detune", 0.32f }, { "dbl_width", 1.0f }, { "rev_mix", 0.28f }
    });

    addPreset("Punjabi Chorus Wall", "Arena Dhol Stack", "Double", "Massive wide Punjabi hook double | Golden tube punch", VocalCategory::Double, 7, 1, {
        { "macro_style", 78 }, { "macro_intensity", 84 }, { "macro_air", 80 }, { "macro_body", 70 }, { "macro_space", 56 }, { "macro_tune", 68 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.84f }, { "dbl_detune", 0.44f }, { "sat_drive", 0.52f }, { "rev_mix", 0.36f }, { "stereo_width", 1.55f }
    });

    addPreset("Rock Gang Vocal", "Stadium Crowd", "Double", "Gritty wide rock gang chorus | Heavy detune | Tube crunch", VocalCategory::Double, 4, 0, {
        { "macro_style", 82 }, { "macro_intensity", 90 }, { "macro_air", 74 }, { "macro_body", 68 }, { "macro_space", 54 }, { "macro_tune", 20 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.92f }, { "dbl_detune", 0.72f }, { "dbl_width", 1.0f }, { "sat_drive", 0.72f }, { "rev_mix", 0.34f }
    });

    addPreset("Dark Baritone Stack", "Midnight Sub", "Double", "Warm low-formant stereo double + subtle sub octave", VocalCategory::Double, 10, 0, {
        { "macro_style", 76 }, { "macro_intensity", 70 }, { "macro_air", 54 }, { "macro_body", 84 }, { "macro_space", 56 }, { "macro_tune", 72 },
        { "tune_formant", -0.24f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.82f }, { "harm_on", 1.0f }, { "harm_mix", 0.38f }, { "harm_mode", 0.0f }
    });

    addPreset("Hyperpop Formant Dbl", "Glass Twin", "Double", "Bright shifted formant stereo double | Hard tune | Gloss", VocalCategory::Double, 6, 0, {
        { "macro_style", 92 }, { "macro_intensity", 84 }, { "macro_air", 94 }, { "macro_body", 38 }, { "macro_space", 60 }, { "macro_tune", 97 },
        { "tune_formant", 0.28f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.90f }, { "dbl_detune", 0.54f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.30f }
    });

    addPreset("Lo-Fi Vinyl Double", "Dusty Unison", "Double", "Warm filtered tape double | Soft stereo flutter | Cozy", VocalCategory::Double, 5, 1, {
        { "macro_style", 74 }, { "macro_intensity", 56 }, { "macro_air", 42 }, { "macro_body", 68 }, { "macro_space", 54 }, { "macro_tune", 44 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.82f }, { "dbl_detune", 0.56f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.42f }, { "sat_mode", 1.0f }
    });

    addPreset("Bollywood Choir Bed", "Harmonic Silk", "Double", "Wide orchestral backing vocal stack | Silky shimmer hall", VocalCategory::Double, 9, 0, {
        { "macro_style", 84 }, { "macro_intensity", 58 }, { "macro_air", 86 }, { "macro_body", 62 }, { "macro_space", 82 }, { "macro_tune", 50 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.84f }, { "harm_on", 1.0f }, { "harm_mix", 0.36f }, { "harm_mode", 1.0f }, { "rev_mix", 0.54f }, { "rev_shimmer", 0.44f }
    });

    addPreset("Rap Hook Thickener", "Punchy Double", "Double", "Clean tight rap hook reinforcement | Zero wash | Big width", VocalCategory::Double, 1, 0, {
        { "macro_style", 64 }, { "macro_intensity", 86 }, { "macro_air", 76 }, { "macro_body", 64 }, { "macro_space", 26 }, { "macro_tune", 42 },
        { "dbl_on", 1.0f }, { "dbl_mix", 0.74f }, { "dbl_detune", 0.28f }, { "comp_amount", 0.65f }, { "rev_mix", 0.14f }
    });

    addPreset("Yaddi Boat Ad-Lib", "Concrete Throw", "Ad-Lib", "Psych Grain tape flutter | Sweeping stereo pan | 1/8D echo", VocalCategory::Adlib, 7, 0, {
        { "macro_style", 88 }, { "macro_intensity", 74 }, { "macro_air", 78 }, { "macro_body", 44 }, { "macro_space", 82 }, { "macro_tune", 92 },
        { "sat_mode", 5.0f }, { "sat_drive", 0.44f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.34f }, { "adlib_pan_depth", 0.70f }, { "adlib_pan_rate", 0.75f },
        { "delay_mix", 0.44f }, { "delay_fb", 0.54f }, { "delay_div", 2.0f }, { "rev_mix", 0.44f }, { "rev_decay", 0.78f }
    });

    addPreset("Future Monster Ad-Lib", "Sensational Echo", "Ad-Lib", "Chrome Fuzz dark grit | Hard tune | Dotted-eighth ping-pong", VocalCategory::Adlib, 2, 0, {
        { "macro_style", 86 }, { "macro_intensity", 86 }, { "macro_air", 66 }, { "macro_body", 54 }, { "macro_space", 76 }, { "macro_tune", 97 },
        { "sat_mode", 4.0f }, { "sat_drive", 0.52f }, { "adlib_on", 1.0f }, { "adlib_radio", 0.48f }, { "delay_mix", 0.46f }, { "delay_div", 2.0f }, { "rev_mix", 0.42f }
    });

    addPreset("Yeat Twizzy Double", "Rage Layer Wall", "Double", "Chrome Fuzz wide rage stack | Hard 0ms tune | Huge width", VocalCategory::Double, 0, 0, {
        { "macro_style", 92 }, { "macro_intensity", 88 }, { "macro_air", 80 }, { "macro_body", 58 }, { "macro_space", 54 }, { "macro_tune", 97 },
        { "sat_mode", 4.0f }, { "sat_drive", 0.48f }, { "tune_formant", -0.10f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.84f }, { "dbl_detune", 0.42f }, { "stereo_width", 1.55f }
    });

    addPreset("Future Pluto Double", "Trap Chorus Stack", "Double", "Thick low-mid Future hook layer | Chrome Fuzz | Wide stereo", VocalCategory::Double, 2, 0, {
        { "macro_style", 80 }, { "macro_intensity", 82 }, { "macro_air", 70 }, { "macro_body", 72 }, { "macro_space", 52 }, { "macro_tune", 95 },
        { "sat_mode", 4.0f }, { "sat_drive", 0.42f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.80f }, { "dbl_detune", 0.36f }, { "rev_mix", 0.30f }
    });

    addPreset("Yaddi Psych Double", "Analog Mist Stack", "Double", "Psych Grain tape warble stereo double | Dreamy chorus width", VocalCategory::Double, 7, 0, {
        { "macro_style", 86 }, { "macro_intensity", 64 }, { "macro_air", 78 }, { "macro_body", 60 }, { "macro_space", 72 }, { "macro_tune", 86 },
        { "sat_mode", 5.0f }, { "sat_drive", 0.42f }, { "dbl_on", 1.0f }, { "dbl_mix", 0.82f }, { "chorus_on", 1.0f }, { "chorus_mix", 0.34f }, { "rev_mix", 0.38f }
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
    juce::String q = query.trim().toLowerCase();
    if (q.isEmpty()) return -1;

    // Smart artist nickname / alias mapping
    if (q == "yaddi" || q == "yachty" || q == "lil boat") q = "yaddi";
    else if (q == "pluto")  q = "future";
    else if (q == "twizzy") q = "yeat";

    const bool wantsAdlib  = q.contains("ad-lib") || q.contains("adlib");
    const bool wantsDouble = q.contains("double") || q.contains("stack") || q.contains("choir");

    auto stripThe = [](const juce::String& s) -> juce::String
    {
        return s.startsWith("the ") ? s.substring(4) : s;
    };

    // 1. Exact match (with or without leading "The ")
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        {
            const auto& p = presets[static_cast<size_t>(i)];
            if (pass == 0 && !wantsAdlib && !wantsDouble && p.category != VocalCategory::Main)
                continue;
            const auto a = p.artist.toLowerCase();
            if (a == q || stripThe(a) == q)
                return i;
        }
    }

    // 2. Prefix match (prefer Main Vocal unless query asks for Ad-Lib/Double)
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        {
            const auto& p = presets[static_cast<size_t>(i)];
            if (pass == 0 && !wantsAdlib && !wantsDouble && p.category != VocalCategory::Main)
                continue;
            const auto a = p.artist.toLowerCase();
            if (a.startsWith(q) || stripThe(a).startsWith(q))
                return i;
        }
    }

    // 3. Substring match on artist or scroll name
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        {
            const auto& p = presets[static_cast<size_t>(i)];
            if (pass == 0 && !wantsAdlib && !wantsDouble && p.category != VocalCategory::Main)
                continue;
            if (p.artist.toLowerCase().contains(q) || p.scrollName.toLowerCase().contains(q))
                return i;
        }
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

    const bool hintTrap   = lower.contains("lil ") || lower.contains("young ") || lower.contains("trap") || lower.contains("migos");
    const bool hintRock   = lower.contains("rock") || lower.contains("metal") || lower.contains("punk") || lower.contains("kurt");
    const bool hintBallad = lower.contains("soul") || lower.contains("celine") || lower.contains("whitney") || lower.contains("singh");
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
                   .getChildFile("Prateek oneclick VOCALDNA")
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
