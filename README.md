# PraiseTune — glowing auto-tune style pitch correction (VST3)

Real-time pitch correction for vocals. Set the key and scale, and PraiseTune pulls every sung note to the nearest note in that scale. Turn **Retune Speed** to 0 for the hard, robotic "T-Pain" effect, or raise it to 30–80 ms for natural, transparent correction.

## Controls

| Control | What it does |
|---|---|
| **Key / Scale** | The notes the voice is allowed to land on. Chromatic = any semitone. Also includes Major, Minor, Harmonic Minor, Major and Minor Pentatonic, and Blues. |
| **Retune Speed** | How fast the pitch snaps to the target note. 0 ms = instant (robotic). 20 ms = tight pop. 50–150 ms = natural. |
| **Amount** | How much correction is applied. 100% = all the way to the note. |
| **Transpose** | Shifts the output up or down by up to ±12 semitones. |
| **Mix** | Blend of the original (dry) and corrected (wet) signal. |

The display shows the note being targeted, the singer's input pitch (pink dot), and the corrected pitch (teal bar), measured in cents from the target note.

Tips: put it on a **mono, dry vocal** before reverb or delay. It tracks roughly 70 Hz to 1000 Hz, which covers bass to soprano. Latency is about 22 ms and is reported to FL Studio, so plugin delay compensation keeps it in sync.

---

## Getting the .vst3 (one file)

PraiseTune is a single file: **`PraiseTune.vst3`**. You don't need to install anything to get it, because GitHub builds it for you:

1. Make a free GitHub account, create a new repository, and upload everything in this folder (including the hidden `.github` folder).
2. Wait ~10 minutes. Then click **Releases** on the right side of the repo page and download **PraiseTune.vst3** (Windows) or **PraiseTune-macOS.zip** (Mac).
3. Drop the file into your VST3 folder:
   - Windows: `C:\Program Files\Common Files\VST3\`
   - macOS: `~/Library/Audio/Plug-Ins/VST3/`

That's the whole install. (Prefer building locally? `build_windows.bat` / `build_mac.sh` still work.)

## Loading it in FL Studio
1. Go to **Options → Manage plugins → Find plugins** (or Find installed plugins).
2. Find **PraiseTune** in the list and click the ☆ to add it to your favourites.
3. In the Mixer, select your vocal's insert track, click an empty slot, and choose **PraiseTune**.

---

## Project layout
```
Source/PitchCorrector.h   the DSP engine (pitch detection, scale snapping, shifting); no JUCE dependency
Source/PluginProcessor.*  VST3 wrapper and parameters (JUCE)
Source/PluginEditor.*     GUI
tests/test_dsp.cpp        offline accuracy test for the engine
CMakeLists.txt            downloads JUCE 8 automatically; builds VST3 + Standalone
```

How it works:
- **Pitch detection** uses YIN, run every 5 ms.
- **Correction** picks the nearest note in the scale, with a little hysteresis so the target doesn't flicker between two notes. It then moves toward that note at the speed set by Retune.
- **Shifting** uses two overlapping 30 ms grains read from a delay line. Each new grain is aligned to the previous one by whole pitch periods, in the style of PSOLA. This keeps the crossfades in phase, so the sound is free of the warbly "chorus" artifacts of simple pitch shifters.

Run the engine test (no JUCE needed):
```
cd tests && g++ -O2 -std=c++17 -I../Source test_dsp.cpp -o test_dsp && ./test_dsp
```

Not included yet: formant preservation (large Transpose values will sound "chipmunky"), MIDI-controlled target notes, and a graphical pitch editor like Melodyne.
