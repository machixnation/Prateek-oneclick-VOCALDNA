# Prateek VOCAL ALCHEMY

**All-in-One 12-Stage Pro Vocal Suite (Main Vocal · Ad-Libs · Doubles)** — VST3, Audio Unit (macOS), and Standalone built in C++17 / JUCE 8.

## Highlights
- **Ultra-Clean MUZE-Inspired Obsidian Glass Interface:** Floating frosted top pill bar, massive breathing-room centerpiece with a whisper-thin animated glowing Astral Sigil, hairline drag-to-scrub 6-macro strip, instant `DRY VOCAL | WITH VOCAL ALCHEMY` A/B bar, and seamless in-place `SIMPLE | ADVANCED` switching.
- **Type ANY Artist Name (`CONJURE`):** Fuzzy search across **67 hand-crafted studio presets** (40 iconic artists across Pop, R&B, Trap, Rage, Hip-Hop, Indie, Bollywood & Punjabi + 15 dedicated Ad-Lib chains + 12 vocal Double/Harmony stacks) — or type **any artist name in the world** and press Enter to conjure a custom tailored vocal chain.
- **12 Real-Time Vocal DSP Chambers:**
  1. **Foundation:** 24 dB/oct rumble HPF, soft-knee vocal noise gate, proximity mud cleaner
  2. **Astral Auto-Tune:** YIN pitch tracking, 12 keys × 5 scales, retune speed, Humanize vibrato retention, formant tilt
  3. **5-Band Musical Vocal EQ:** Body, Mud Notch, Presence, and 11.5 kHz Celestial Air shelf with live response curve
  4. **Dual-Stage Compressor:** 1176 FET peak catcher cascaded into LA-2A optical smooth leveler
  5. **Split-Band De-Esser:** Dynamic 4.5–9.5 kHz sibilance tamer
  6. **Alchemical Saturation:** Tube, Tape, and dual-band Arcane exciter voicings
  7. **Studio Vocal Doubler:** Independent L/R micro-pitch + asymmetric Haas delay with quadrature organic drift
  8. **Astral Harmony:** Sub-Octave (`-12st`), High Octave (`+12st`), Anthem Fifth (`+7st`), and Full Octave Stack
  9. **Ad-Lib Sculptor:** Morphable Radio/Telephone/Megaphone bandpass + grit + stereo Auto-Pan orbit
  10. **Dimension Chorus:** 4-voice stereo vocal thickener
  11. **Throw Delay:** Tempo-synced ping-pong delay (1/4, 1/8, 1/8D, 1/16, Slapback) with built-in vocal ducking
  12. **Astral Shimmer Reverb + Brickwall Limiter:** Modulated stereo reverb with +12st Celestial Shimmer halo, ducking, Mid/Side stereo width, and `-0.3 dBFS` mastering limiter
- **Real-Time `+ ANALYZE`:** Listens to incoming vocal audio, estimates Key/Scale, measures mud/sibilance/air balance, and dials optimal studio settings automatically.

## Build From Source
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
xvfb-run -a ./build/PrateekVocalAlchemyTests
```
