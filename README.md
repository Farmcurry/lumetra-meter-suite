# Lumetra Meter Suite

A broadcast / mastering metering suite built with **JUCE 8** and **CMake**.
Formats: **VST3**, **AU** (macOS), **AAX** (Pro Tools, Windows/macOS), and a **Standalone** app with a fullscreen-on-TV mode.

![1080p layout](docs/screenshot-1080p.png)

*(Screenshots were rendered by the real editor under a software OpenGL driver, fed with a synthetic test signal.)*

---

## Features

| Area | What you get |
|---|---|
| **Loudness** (ITU-R BS.1770-4 / EBU R128) | K-weighting, Momentary (400 ms), M Max, Short-Term (3 s), S Max, Integrated (abs. −70 LUFS + rel. −10 LU gating), LRA (EBU Tech 3342), PLR, PSR, True Peak Max (4× oversampled, dBTP). Targets −23 / −24 / −14 / −16 / custom; Program / Dialogue gating; tiles turn red over target + tolerance. |
| **Loudness history** | Short-term filled area + momentary line, target line and tolerance band, spans 10 s / 30 s / 1 / 5 / 10 min, Relative (−18…+9 LU) or Absolute scale, DAW Sync, Auto Scroll, drag / wheel to scroll back, 60-minute overview strip. |
| **Peak / RMS** | Per-channel bars (mono … 7.1.4), Linear / Non-Linear (IEC-style) scale, TP mode, adjustable peak hold and RMS window, numeric current + max for peak and RMS. |
| **Goniometer** | 45°-rotated Lissajous with persistence, auto gain, L/R balance meter, −1…+1 correlation meter. |
| **Stereo history** | Scrolling power-balance history (a bar every 50 ms: up = left louder, down = right louder, ±3/6/12 dB) above a correlation history (−1…+1, red below 0), 10 s–10 min, hover read-out. Gaps mark silence. |
| **VU** | Two analog needles, 2nd-order ballistics (≈300 ms to 99 %, ≈1.3 % overshoot), Line-Up (dBu), Reference (dBFS, default −18), clip LED, current + max. |
| **RTA** | 31 × 1/3-octave IIR bands 20 Hz–20 kHz, min/max range, peak hold, Real Time / Fast / Slow / Infinite averaging, click a band for *now* / *max*. |
| **FFT spectrum** | Smooth filled curve over the RTA, FFT 2048–32768, Hann / Blackman-Harris, log axis, 0 / 3 / 4.5 dB/oct slope, peak-hold trace, L / R / Mid / Side / Stereo, hover read-out (frequency, dB, note + cents). |
| **Spectrogram** | OpenGL texture ring buffer (1024 × 512), horizontal / vertical scroll, 2–60 s history, dB range, Magma / Inferno / Viridis / Grayscale, hover read-out. |
| **UI** | 16:9 three-row grid, every panel collapsible, every divider draggable, 1920×1080 default, resizable to 3840×2160, optional 16:9 lock (letterboxed), vector-only drawing (HiDPI/Retina sharp), OpenGL at 30/60 fps, **TV mode** for big read-outs. |
| **State** | Every setting is an APVTS parameter; layout lives in a ValueTree inside the same state → saved with the session and in presets. Undo/redo (`juce::UndoManager`), A/B compare, factory + user presets. |
| **Monitor section** | Top-bar buttons **STEREO / MONO / L / R** for mono-compatibility checks: Mono = (L+R)/2 on both speakers, L or R = that channel on both speakers. Listening only: the meters always measure the original signal, it is bypassed during offline renders, it is not saved (sessions open in Stereo), and switching crossfades over 20 ms. |
| **Audio** | Zero latency. In STEREO the audio passes through bit-exact. The audio thread only pushes into a lock-free FIFO (plus the monitor matrix above). |

---

## Building

Requirements: **CMake ≥ 3.22**, **git**, and a C++17 compiler. JUCE 8.0.4 is downloaded automatically
by CMake (`FetchContent`). To use a local JUCE checkout instead, add `-DLUMETRA_JUCE_DIR=/path/to/JUCE`.

### Windows (Visual Studio 2022 or 2026)

Run this in a *Developer Command Prompt* or *Developer PowerShell* for Visual Studio. Leaving out `-G`
makes CMake use the newest Visual Studio you have installed:

```bash
cmake -S . -B build -A x64
```
```bash
cmake --build build --config Release --parallel
```
```bash
ctest --test-dir build -C Release --output-on-failure
```

Outputs (in `build\LumetraMeterSuite_artefacts\Release\`):
- `VST3\Lumetra Meter Suite.vst3` → copy to `C:\Program Files\Common Files\VST3\`
- `AAX\Lumetra Meter Suite.aaxplugin` → copy to `C:\Program Files\Common Files\Avid\Audio\Plug-Ins\` (see [Pro Tools](#pro-tools-aax))
- `Standalone\Lumetra Meter Suite.exe`

Add `-DLUMETRA_COPY_AFTER_BUILD=ON` to the configure step to have CMake install the VST3 automatically
(that needs a terminal with administrator rights).

### macOS (Xcode 14 or newer)

```bash
cmake -S . -B build -G Xcode
```
```bash
cmake --build build --config Release --parallel
```
```bash
ctest --test-dir build -C Release --output-on-failure
```

Builds a universal binary (arm64 + x86_64; override with `-DCMAKE_OSX_ARCHITECTURES=arm64`).
Outputs (in `build/LumetraMeterSuite_artefacts/Release/`):
- `AU/Lumetra Meter Suite.component` → `~/Library/Audio/Plug-Ins/Components/`
- `VST3/Lumetra Meter Suite.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
- `AAX/Lumetra Meter Suite.aaxplugin` → `/Library/Application Support/Avid/Audio/Plug-Ins/` (see [Pro Tools](#pro-tools-aax))
- `Standalone/Lumetra Meter Suite.app`

Validate the AU after copying it:
```bash
auval -v aufx Lms1 Lmta
```
For distribution, sign and notarise the bundles with your own Developer ID (not covered here).

The Ninja generator works too (`-G Ninja -DCMAKE_BUILD_TYPE=Release`). Linux builds VST3 + Standalone
and needs the usual JUCE dev packages (ALSA, X11, Xinerama, Xrandr, Xcursor, freetype, OpenGL/Mesa).

---

## Building in the cloud (Mac and Windows packages without a Mac)

`.github/workflows/build.yml` builds the finished packages on GitHub's own machines:
`Lumetra-Meter-Suite-Mac` (universal VST3 + AU + app, ad-hoc signed, with an install script)
and `Lumetra-Meter-Suite-Windows` (VST3 + app + installer). Put the project in a GitHub
repository, open **Actions › Build plug-ins › Run workflow**, and download the packages from
the run's **Artifacts** section. The Mac package's install guide is `Distribution/macOS/READ ME FIRST.txt`.
Mac builds aren't notarised (that needs a paid Apple Developer account), so the installer
removes the download quarantine flag.

---

## Studio installation (several Windows machines)

After building, run **`make-studio-package.bat`** in the project folder. It creates one folder,
`dist\Lumetra Meter Suite <version>\`, plus a zip of it, containing the VST3 plug-in, the
standalone app, `Install Lumetra Meter Suite.bat`, `Uninstall Lumetra Meter Suite.bat`,
`READ ME FIRST.txt` (from `Distribution/Windows/`), a screenshot and a zip of the source code. On each studio computer: unzip, double-click
the installer and approve the administrator prompt.

Windows builds link the Microsoft C++ runtime statically (`CMAKE_MSVC_RUNTIME_LIBRARY`), so the
studio machines don't need a matching Visual C++ Redistributable installed.

---

## Pro Tools (AAX)

The AAX plug-in is built automatically on Windows and macOS, because JUCE 8 bundles the AAX SDK.
Add `-DLUMETRA_BUILD_AAX=OFF` to the configure step to skip it.

**What the AAX build is configured for:**

- **No multi-mono.** On a stereo or surround track Pro Tools creates one instance that sees every
  channel. A multi-mono version would split stereo into independent mono meters and break
  correlation, the goniometer and stereo loudness.
- **Always processes.** The plug-in opts out of Pro Tools' *dynamic plug-in processing*, so the meters
  keep running (and fall to silence) instead of freezing when a track goes quiet.
- **No AudioSuite version.** Offline rendering makes no sense for a pass-through meter.
- **Channel formats:** every Pro Tools format with matching input and output, from mono to 7.1.4
  (Dolby Atmos bed). Loudness weighting follows the channel types, so Pro Tools' channel order
  (L C R Ls Rs LFE) is handled correctly.
- **Category:** "Other". Insert it on a track, an aux or the master fader. It has zero latency and
  does not change the audio.
- On first open the editor shrinks to fit the screen (16:9), leaving room for Pro Tools' window
  header. It is resizable, and the last size is saved with the session.

**Signing is required.** Retail Pro Tools only loads AAX plug-ins that are **digitally signed with
PACE's tools** (Eden / `wraptool`). Unsigned builds load only in the free **Pro Tools Developer**
build, which you get through Avid's developer programme. The steps are:

1. Join the Avid developer programme (https://developer.avid.com/aax). Download Pro Tools Developer
   there to test unsigned builds.
2. Get a PACE account and signing tools: Avid puts AAX developers in touch with PACE. You also need a
   code-signing identity: an Apple *Developer ID Application* certificate on macOS, or a
   code-signing certificate (`.p12`/`.pfx`) on Windows.
3. Sign the built bundle in place. The command looks like this; check PACE's documentation for your
   tool version.

   macOS:
   ```bash
   wraptool sign --verbose --account YOUR_PACE_ACCOUNT --wcguid YOUR_WRAP_CONFIG_GUID --signid "Developer ID Application: Your Name (TEAMID)" --in "build/LumetraMeterSuite_artefacts/Release/AAX/Lumetra Meter Suite.aaxplugin" --out "build/LumetraMeterSuite_artefacts/Release/AAX/Lumetra Meter Suite.aaxplugin"
   ```
   Windows:
   ```bash
   wraptool sign --verbose --account YOUR_PACE_ACCOUNT --wcguid YOUR_WRAP_CONFIG_GUID --keyfile C:\path\to\cert.p12 --keypassword YOUR_PASSWORD --in "build\LumetraMeterSuite_artefacts\Release\AAX\Lumetra Meter Suite.aaxplugin" --out "build\LumetraMeterSuite_artefacts\Release\AAX\Lumetra Meter Suite.aaxplugin"
   ```
4. Copy the signed `.aaxplugin` to the Avid plug-ins folder listed above, then restart Pro Tools.

**Licensing.** The bundled AAX SDK is offered under Avid's AAX SDK licence or GPLv3, and JUCE 8
under AGPLv3 or a commercial licence. If you distribute the plug-in as closed source you need both
commercial licences (JUCE, and Avid's AAX agreement).

---

## Using the Standalone app on a TV

1. **File › Audio Settings…**: choose the input that carries the programme, e.g. a virtual loopback
   audio driver or your interface's monitor bus.
2. **View › Fullscreen on Display ›** pick the TV. The window goes borderless and fullscreen on that
   screen. **Esc** leaves fullscreen and **F11** toggles it.
3. The chosen display (and whether you were fullscreen) is remembered and restored at the next launch.
   Displays are matched by their desktop position and size, falling back to their index.
4. Switch on **TV** (top bar) for extra-large numbers readable from 2–3 m.
5. The output is **muted by default** to avoid feedback. Use **File › Monitor Input** to pass audio through.

---

## Architecture

```
 audio thread            analysis thread (juce::Thread)                 message / GL thread
 ────────────            ─────────────────────────────                 ───────────────────
 processBlock()  ──►  MultiChannelFifo (AbstractFifo)  ──►  K-weighting, gating, LRA
   push only           lock-free, pre-allocated             true peak (4×), peak/RMS, VU
   no alloc/locks                                           correlation, goniometer points
                                                            FFT (juce::dsp::FFT), 1/3-oct IIR bank
                                                            spectrogram columns
                                                     ──►  TripleBuffer<MeterSnapshot>     ──► views (60/30 fps)
                                                     ──►  TripleBuffer<SpectrumSnapshot>  ──► RTA / FFT view
                                                     ──►  ItemFifo (gonio points)         ──► goniometer
                                                     ──►  ItemFifo (spectrogram columns)  ──► GL texture ring buffer
                                                     ──►  LoudnessHistory (atomics)       ──► history graph
```

- **Audio thread**: `LumetraProcessor::processBlock()` reads the host transport and copies samples into
  the FIFO. It does no DSP, no allocation and takes no locks, and audio passes through untouched.
- **Analysis thread**: `dsp::AnalysisEngine` does all measurement. Everything it publishes is
  pre-allocated once.
- **Rendering**: the editor attaches a `juce::OpenGLContext`, paces frames from the display's vblank
  (limited to 30/60 fps), and draws the spectrogram texture in `renderOpenGL()` underneath the
  component layer. The panels leave a "hole" over it.

### Source map

| Folder / file | Contents |
|---|---|
| `Source/DSP/KWeighting.*` | BS.1770 pre-filter. Coefficients derived for any sample rate; they match the 48 kHz table. |
| `Source/DSP/LoudnessMeter.*` | M / S / I / LRA, histogram-based gating (bounded memory, exact energy sums), dialogue heuristic |
| `Source/DSP/TruePeak.*` | BS.1770 Annex 2 polyphase 4× interpolator |
| `Source/DSP/ChannelWeights.*` | **Surround extension point**: maps a channel layout to BS.1770 weights |
| `Source/DSP/ThirdOctaveBank.*`, `SpectrumAnalyzer.*`, `VuBallistics.h` | RTA, FFT, VU ballistics |
| `Source/DSP/LockFree.h`, `MeterResults.h`, `AnalysisEngine.*` | FIFOs, triple buffer, snapshots, the analysis thread |
| `Source/Plugin/` | Processor, editor, parameters, state (undo, A/B, layout), presets |
| `Source/UI/` | Theme/LookAndFeel, panels, splitters, every meter view, settings overlay, main layout |
| `Source/Standalone/StandaloneApp.cpp` | Custom standalone app (display picker, kiosk fullscreen, remembered display) |
| `Tests/` | Unit tests (JUCE `UnitTest`, run by CTest) |

### Build order (how the code is layered)

1. **Skeleton**: `CMakeLists.txt`, processor pass-through, parameters.
2. **DSP**: K-weighting → loudness/gating → true peak, verified by the tests before anything else.
3. **Engine**: FIFOs, analysis thread, snapshots.
4. **UI components**: theme → panel/splitter → each view (history, tiles, bars, goniometer, VU, RTA/FFT, spectrogram).
5. **Layout & TV mode**: `MainLayout`, editor scaling and letterboxing, settings overlay, standalone fullscreen.

---

## Tests

`ctest --output-on-failure` runs `LumetraTests`:

- **K-weighting**: the 48 kHz coefficients match BS.1770-4 Tables 1–2 (±1e-8); response shape; 0 dBFS
  997 Hz sine in one channel reads −3.01 LUFS at 44.1 / 48 / 96 kHz.
- **Gating**: EBU Tech 3341 cases 1–6 (incl. absolute/relative gate and 5.0 weighting) at 48 and
  44.1 kHz, ±0.1 LU; EBU Tech 3342 LRA cases 1–4, ±1 LU; silence, pause/resume, maxima.
- **True peak**: Tech 3341-style inter-sample cases (0.5 FS sines at fs/4 and fs/6 with phase
  offsets), a full-scale sine, true peak ≥ sample peak, and a filter sanity check.

The test signals are synthesised in code (sines at the documented levels and durations). The EBU
programme-material files (e.g. case 7/8) are not bundled.

---

## Notes and limitations

- **Dialogue gating** uses a simple, documented speech-band heuristic (energy share of 300 Hz–3.4 kHz
  per gating block). It is **not** a certified dialogue-intelligence detector. Program gating is the
  standards-compliant mode.
- **True-peak filter**: the 48 coefficients are transcribed from BS.1770-4 Annex 2. Its response
  (±0.1 dB passband, −40 dB stopband) is the reference design's. Please compare the table in
  `TruePeak.cpp` against your copy of the recommendation once. The fs/6 tests allow ±0.3 dB because
  this reference filter reads about +0.2 dB high at 8 kHz.
- **7.1 / 7.1.4 weights**: BS.1770-4 only defines up to 5.1. Side/rear surrounds use 1.41 and heights
  1.0 (see `ChannelWeights.cpp`).
- **OpenGL** is required for the spectrogram. Everything else also draws through the same context.
- The editor opens at **1920×1080** as specified. On a small laptop screen, resize it or use a
  smaller saved size (the last size is remembered per session).
- The **AAX** target cannot be built on Linux, so it has not been compiled or loaded in Pro Tools
  here. Its settings use JUCE's documented AAX options.
- Development and automated testing were done on Linux (VST3 + Standalone build, unit tests, and
  rendering under a software GL driver). The Windows/macOS steps above follow the standard JUCE/CMake
  workflow but were not run on those platforms here.
