# Uncle Pecos

![Uncle Pecos](screenshot.png)

An **electric-to-acoustic guitar simulator** VST3 with zero latency, set in an old western saloon.

## How it sounds acoustic
1. **Pickup correction:** pick the pickup you play through (Single Coil, Humbucker, P-90 or Active). Uncle Pecos removes that pickup's resonant peak, treble roll-off and electric mid-hump.
2. **Real body resonance:** each body is a modal model of the air resonance, the top and back plate modes, and a woody diffuse tail. It's applied by zero-latency convolution with two virtual mics for real stereo.
   - **Dreadnought:** Martin D-style; deep bass with scooped mids.
   - **Grand Auditorium:** Taylor GA-style; tight, bright and articulate.
   - **Jumbo**, **Orchestra Model** and **Parlor**.
3. **Strings:** bronze-string shimmer.
4. **Piezo:** an under-saddle piezo voicing that you blend with the mic sound.

There's no pitch tracking at all, so every note, chord, bend and pick dynamic comes through exactly as you play it. Latency is **0 samples**.

## Controls
- **Wanted posters:** choose the guitar body.
- **Bottles on the shelf:** choose your pickup.
- **The Guitar:** Body (amount of body resonance), Mic Position (soundhole to 12th fret), Strings, Piezo Blend.
- **Tone:** Bass, Mid, Treble.
- **The Saloon:** Comp, Room, Width.
- **Output:** Mix, Output.
- **OPEN / CLOSED:** power on/off.
- **Today's Special:** 16 presets with Save, Save As and Delete. User presets are stored in `Documents/Uncle Pecos/Presets`.

## Building
Push to GitHub (the workflow builds Windows and macOS), or build locally:
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Copy `build/UnclePecos_artefacts/Release/VST3/Uncle Pecos.vst3` to `C:\Program Files\Common Files\VST3\`.
