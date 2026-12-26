# MONOLITH ANALYZER — Architecture & Maintenance Guide

Compact technical map for **InSound audio — MONOLITH ANALYZER v1.0.0** (`JUCE 8.0.18-security`, C++20).

---

## 1. Folder Responsibilities ("Gavetas")

| Path | Responsibility | Constraints |
| --- | --- | --- |
| `src/dsp/` | Pure C++ DSP engine (`AnalyzerEngine`, `LoudnessMeter`, `LevelDynamicsMeter`, `BandAuditionFilter`, `SpectrumAnalyzer`, `InterInstanceBus`, `MeteringMath`) | Headless (zero `juce_gui_basics`), zero locks/allocs/I/O in `processBlock()` |
| `src/state/` | APVTS parameters (`ParameterIds.h`, `PluginState`), `PresetManager` (7 factory presets + unlimited XML user presets), 5-language `Localization` (`InSoundAudio/MonolithSettings.settings`) | Message/state layer only |
| `src/ui/` | `AnalyzerLookAndFeel`, `SpectrumView`, `StereoView`, `PeakLufsDock`, `LoudnessView`, `HelpDialogOverlay`, `SettingsOverlay`, `PluginEditorFactory` | Uses `#include "obelisk_ui/..."` |
| `libs/obelisk_ui/` | Shared InSound audio design system (`ObeliskTheme`, `ObeliskLookAndFeel`, `AnalogVuMeter`, `ConsoleFader`, embedded SIL OFL 1.1 fonts & `insound_logo.svg`) | Pure 2D vector, `1040×585` virtual scale |
| `src/` | `PluginProcessor.*` (lock-free audio + FIFO + state + IPC hooks) & `PluginEditor.*` (`ContentCanvas` + `AffineTransform`) | Fixed 16:9 proportional vector UI |
| `tests/` | `MonolithAnalyzerTests.cpp` (20 E2E DSP/state/concurrency/IPC tests) & `MonolithAnalyzerEditorSmokeTest.cpp` (UI + logo + scaling + i18n + multi-instance) | Never skip or weaken failing tests |

---

## 2. Key DSP & UX Contracts

- **Bit-Transparent Fast Path:** When all 7 region `bandSolo0..6` and `bandMute0..6` buttons (and Ctrl+Drag sweep audition) are OFF, `BandAuditionFilter` is bypassed and audio exits bit-for-bit identical to input.
- **7-Band Audition Crossover:** Phase-aligned 4th-order Linkwitz-Riley (`60, 250, 500, 2000, 6000, 12000 Hz`) with matching 2nd-order allpasses and smooth gain transitions.
- **Spectrum Focus & Accuracy:** Default `20 Hz – 20 kHz` audible focus with optional `10 Hz – 40 kHz` extended view, strict Nyquist (`fs/2`) cutoff, Multi-Rate FFT with log-frequency Voronoi interval peak pooling, and a zero-allocation circular spectrogram buffer.
- **Multi-Track IPC (`InterInstanceBus`):** Overlay up to 6 simultaneous instances with a 6-color picker (`ColorSwatchButton` + `CheckToggleButton` + color menu) and a lightweight background worker thread that drains watched closed-editor subgroups safely without blocking audio.
- **3 Color-Matched Independent Curves:**
  - `LIVE` (`#F5B400` Âmbar Solar)
  - `REF` (`#162B40` Azul Petróleo — loaded from audio file or drag-and-drop Ghost Curve, optional `MATCH`)
  - `AVG MAX` (`#D96B43` Terracota — running average-max or locked snapshot via `CAPTURE`, independent of `REF`)
- **OVER Detection:** Latches red `OVER L` / `OVER R` strictly when `> 3` consecutive samples hit `>= 0 dBFS` (`4+` samples).
- **External Validation:** Validated with `pluginval` (strictness level >= 5).

---

## 3. Build & Test (Windows MSVC)

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target MonolithAnalyzerTests MonolithAnalyzerUiSmokeTest MonolithAnalyzer_VST3 --parallel
.\build\MonolithAnalyzerTests_artefacts\Release\MonolithAnalyzerTests.exe
.\build\MonolithAnalyzerUiSmokeTest_artefacts\Release\MonolithAnalyzerUiSmokeTest.exe
ctest --test-dir build -C Release --output-on-failure
```
