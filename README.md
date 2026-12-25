# EqualizerAPO64

#### System-wide 64-bit Equalizer APO for Windows — double-precision engine, AVX2/AVX-512, native ARM64 builds, extended LoudnessCorrection with subsonic filter, higher-order IIR filters, Liveprog (EEL scripting) and LinkwitzTransform — with automated build pipeline and NSIS installers for x64 and ARM64

[![GitHub release](https://img.shields.io/github/v/release/evoeram/equalizerAPO64?include_prereleases&label=latest%20release)](https://github.com/evoeram/equalizerAPO64/releases) [![Downloads](https://img.shields.io/github/downloads/evoeram/equalizerAPO64/latest/total?label=downloads%20(latest))](https://github.com/evoeram/equalizerAPO64/releases) [![License](https://img.shields.io/github/license/evoeram/equalizerAPO64)](https://github.com/evoeram/equalizerAPO64/blob/master/License.txt) [![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20ARM64-blue)](https://github.com/evoeram/equalizerAPO64/releases)

[What is Equalizer APO](#what-is-equalizer-apo) • [Overview](#overview) • [Key Features](#key-features) • [LoudnessCorrection](#-loudness-correction-with-subsonic-filter) • [Liveprog](#-liveprog-eel-scripting) • [Components](#components) • [Installation](#installation) • [Configuration Reference](#configuration-reference) • [Editor](#configuration-editor) • [vs Upstream](#differences-from-upstream) • [Building](#building-from-source) • [Credits](#credits)

---

## What is Equalizer APO

Equalizer APO is an APO (Audio Processing Object) implemented as an LFX/GFX for Windows' audio engine (and as a Voicemeeter plugin). It sits in the audio pipeline of any playback device and applies a filter chain defined in a plain-text configuration file. Because it works at the system level, it affects **every** application that plays sound through the configured device — games, browsers, music players — without any per-application setup.

Typical use cases:

- Parametric / graphic equalization to correct headphone and speaker frequency response
- Room correction based on measurements from tools like [Room EQ Wizard](https://www.roomeqwizard.com/)
- Bass management, subsonic protection, channel mixing, time alignment (delays), loudness compensation
- Convolution with impulse responses (e.g., AutoEQ profiles, Dolby-like virtualization, room IRs)

## Overview

**EqualizerAPO64** is an enhanced fork of [Equalizer APO](https://sourceforge.net/p/equalizerapo/) **1.4.2** by Jonas Thedering, rebuilt on top of the double-precision port by [chebum/equalizer-apo-64](https://github.com/chebum/equalizer-apo-64) and the AVX/ARM64 work by [TheFireKahuna](https://github.com/TheFireKahuna/equalizerAPO64). It adds multiple major subsystems on top of upstream:

1. **Double-precision (64-bit) processing engine** — the entire filter chain runs on doubles instead of 32-bit floats, for improved fidelity with demanding setups (long convolution chains, complex parametric EQ, overlapping filters)
2. **AVX2 & AVX-512** support in Equalizer APO itself and in all dependencies, including FFTW's AVX2/AVX-512 kernels (AOCL-FFTW, optimized for AMD and modern CPUs)
3. **Native ARM64 build** — fully native start-to-end (including Qt GUIs and all dependencies), plus automated GitHub Actions CI and NSIS installers for x64 and ARM64
4. **Extended LoudnessCorrection** — every parameter of the compensation curve is configurable, with a tunable subsonic filter
5. **Higher-order IIR filters** — every filter type accepts `Order 1–16` with Butterworth-cascaded sections and dB/oct slope syntax
6. **Liveprog (EEL scripting)** — JamesDSP / RootlessJamesDSP `Liveprog` effect scripts run directly inside the APO processing chain
7. **LinkwitzTransform** — bass extension for closed speakers, as known from miniDSP / SigmaStudio setups

## Key Features

### 🎛️ Double-precision engine

- **64-bit internal processing pipeline** (32-bit floats → 64-bit doubles)
- **AVX2 & AVX-512** in the engine and all dependencies (AOCL-FFTW kernels)
- Expanded AVX usage to reduce processing latency; `fp:precise` floating-point math instead of `fp:fast`
- Compiled end-to-end with **Visual Studio 2022**, latest Windows SDK, shared VC++ runtime DLLs
- Fully native, **start-to-end ARM64 build** (including Qt GUIs and all dependencies)

### 🔊 LoudnessCorrection with subsonic filter

The `LoudnessCorrection` filter (contributed by Alexander Walch) applies equal-loudness-style compensation: it boosts bass and treble as the master volume drops below a reference level, with a matching preamp to protect against clipping. In this fork every parameter of the compensation curve is configurable, and a subsonic filter can be enabled:

| Parameter | Default | Description |
|---|---|---|
| `LowShelfFreq` | 75 | Low-shelf corner frequency in Hz (was hardcoded 75) |
| `LowShelfSlope` | 0.52 | Low-shelf slope *S* of the RBJ shelf formula (0.1–5); higher = sharper corner/resonance |
| `LowShelfGainRatio` | 0.55 | Fraction of the volume deviation (dB) converted to low-shelf gain above the reference level; below it the gain is scaled by `ratio / (1 - ratio)` with a matching negative preamp |
| `HighShelfFreq` | 10000 | High-shelf corner frequency in Hz (was hardcoded 10000) |
| `HighShelfSlope` | 0.9 | High-shelf slope *S* |
| `HighShelfGainRatio` | 0.225 | Fraction of the volume deviation converted to high-shelf gain (gain below the reference level keeps the original 0.175/0.225 relative factor, so the default reproduces the original behavior exactly) |
| `SubsonicState` | 0 | Enables (1) or disables (0) the subsonic filter |
| `SubsonicCutoff` | 25 | High-pass cutoff frequency in Hz; 0 also disables the filter |
| `SubsonicOrder` | 2 | Cascade order — each step adds one 12 dB/oct 2nd-order section (1–8, so up to 48 dB/oct) |
| `SubsonicQ` | 0.7071 | Q factor of each section (0.7071 = Butterworth) |

All new parameters are **optional**. A configuration line written for the original filter behaves exactly as before.

The subsonic filter is intentionally processed even when the shelves are in their "neutral" (bypassed for quality) state — an inaudible-correction bypass never bypasses the subsonic filter.

### 🧮 Higher-order IIR filters

Every filter type accepts an `Order <n>` parameter (1–16, default 2), and `LP`/`HP`/`BP`/`NO`/`AP` additionally accept a slope in dB/oct as part of the type (`LP 24dB` = order 4):

```
Filter: ON LP Order 4 Fc 100 Hz      # 4th order (24 dB/oct) low-pass
Filter: ON HP 24dB Fc 30 Hz          # same syntax via slope
Filter: ON NO Order 8 Fc 60 Hz       # 8th order notch (48 dB/oct)
Filter: ON LS Order 4 Fc 200 Hz Gain 6 dB   # higher-order shelf
```

- Orders above 2 are implemented as a cascade of 2nd-order sections (plus a first-order section for odd `LP`/`HP`/`AP` orders)
- Without an explicit `Q`/`BW`, the sections get **Butterworth Q factors**, keeping `Fc` at the −3 dB point with a maximally flat passband
- With an explicit `Q`, every section uses that Q (steeper, but with ripple)
- Gain-type filters (`PK`/`LS`/`HS`) split their gain evenly between the sections, so a 4th-order shelf with `Gain 6 dB` still has a 6 dB shelf

### 📜 Liveprog (EEL scripting)

A new Liveprog filter runs [EEL2](https://www.codeproject.com/Articles/1073818/EEL2-Nullsoft-Expression-Evaluator-v3) scripts (the Liveprog effect format of JamesDSP / [RootlessJamesDSP](https://github.com/thepbone/RootlessJamesDSP)) directly inside the APO processing chain — on x64 and ARM64:

- Scripts declare their own parameters (`key:<default><min,max,step>description`), which can be overridden from `config.txt` and edited in a dialog in the Configuration Editor
- `@init` / `@sample` sections process audio through the `spl0`, `spl1`, ... variables (one per channel); `srate` contains the sample rate
- The EEL2 virtual machine is vendored into `filters/liveprog/eel2/` (from the [JamesDSPManager](https://github.com/evoeram/JamesDSPManager) `extensions` branch) — a portable bytecode VM, no external dependency
- Broken scripts (NaN/inf output) fall back to passing the input through per sample

### 🔗 LinkwitzTransform

A second-order [Linkwitz transform](https://www.linkwitzlab.com/models.htm) (as known from miniDSP / SigmaStudio setups): it equalizes the response of a source system (a driver in its enclosure, characterized by the resonance frequency `f0` and `Q0`) to that of a target system (`fp`, `Qp`), typically to extend the bass response of a closed speaker down to a lower frequency.

```
# extend a closed box from 53.6 Hz (Qtc 0.754) down to 30 Hz (Qp 0.8), max. boost ~10.1 dB
LinkwitzTransform: f0 53.6 Q0 0.754 fp 30 Qp 0.8
```

The coefficients are recomputed for the actual sample rate (bilinear transform with pre-warping at f0), so the response is exact at any rate. The asymptotic boost is 40·log10(f0/fp) dB — watch gain/headroom and driver excursion (combine with a low-cut filter if necessary).

---

## Components

| Component | Description |
|---|---|
| **EqualizerAPO.dll** | The APO itself — the filter engine installed into the Windows audio pipeline (LFX/GFX) |
| **Editor** | The Configuration Editor: visual filter-chain editor, channel graph, frequency-response analysis panel, parameter GUIs for every filter type |
| **DeviceSelector** | Device configuration tool: installs/uninstalls the APO on playback/capture devices, switches between LFX/GFX, "Troubleshoot" and "install as SFX/EFX" options |
| **Benchmark** | Command-line tool that runs the filter engine on a synthetic signal and reports initialization time and CPU load — useful for testing configurations without touching the system |
| **VoicemeeterClient** | Plugin bridge that hosts the Equalizer APO engine inside [Voicemeeter](https://vb-audio.com/Voicemeeter/) |
| **UpdateChecker** | Checks for new releases from the Editor |
| **Setup** | NSIS installer sources (x64 and ARM64) |

## Installation

1. Download `EqualizerAPO-x64-1.4.2.exe` (or `EqualizerAPO-ARM64-1.4.2.exe`) from the [Releases page](https://github.com/evoeram/equalizerAPO64/releases).
2. Run the installer and select the playback devices you want to process. The DeviceSelector opens automatically at the end of the installation.
3. In the DeviceSelector, make sure the devices are checked; use *Troubleshoot options* (install as LFX/GFX/SFX/EFX) if an application does not pick up the APO.
4. Reboot or restart the audio service when prompted.
5. Edit `C:\Program Files\EqualizerAPO\config\config.txt` with the Configuration Editor.

> **Warning:** the installer modifies system audio device configuration. Run it only on a machine you are prepared to troubleshoot (the DeviceSelector can always uninstall the APO from a device again).

## Configuration reference

### Configuration file format

Configuration files are plain text, one command per line:

```
Command: Parameters
```

Lines that do not match any known command — including comments starting with `#` — are silently ignored, which makes the format robust and allows commented-out sections.

```
Device: High Definition Audio Device Speakers; Benchmark
# All lines below apply only to the specified device and the "Benchmark" application
Preamp: -6 dB
Include: example.txt
Filter  1: ON  PK       Fc     50 Hz   Gain  -3.0 dB  Q 10.00

Channel: L
# Additional preamp for the left channel only
Preamp: -5 dB
Filter  1: ON  LS       Fc     300 Hz  Gain   5.0 dB

Device: Microphone
# From here on, lines apply to microphone devices
Filter: ON  NO       Fc     50 Hz
```

`Channel:` and `Device:` start a new section; all following lines apply only to the selected channels/devices. `Channel` accepts names (`L`, `R`, `C`, `LFE`, `SL`, `SR`, ...), 1-based indices, and comma-separated lists.

### Filtering commands

#### Preamp

```
Preamp: -6.5 dB
```

Sets a (usually negative) gain in dB to prevent clipping when boosting filters. Multiple preamps on the same channel are summed.

#### Filter (parametric EQ)

```
Filter <n>: ON <Type> Fc <Frequency> Hz Gain <Gain> dB Q <Q>
Filter <n>: ON <Type> Fc <Frequency> Hz Gain <Gain> dB BW Oct <Bandwidth>
Filter <n>: ON <Type> Order <n> Fc <Frequency> Hz ...
Filter <n>: ON <Type> <slope> dB Fc <Frequency> Hz ...      (e.g. "LP 24dB")
```

The filter number is optional. Supported types cover the Room EQ Wizard "Generic" and "FBQ2496" text formats:

| Type | Description | Fc | Gain | Q/BW |
|---|---|:-:|:-:|:-:|
| `PK` / `PEQ` / `Modal` | Peaking (parametric EQ) | X | X | X |
| `LP` / `LPQ` | Low-pass | X | | O |
| `HP` / `HPQ` | High-pass | X | | O |
| `BP` | Band-pass | X | | O |
| `LS` / `LSC x dB` | Low shelf | X | X | O |
| `HS` / `HSC x dB` | High shelf | X | X | O |
| `LS 6dB` / `LS 12dB` | Low shelf with corner frequency | X | X | |
| `HS 6dB` / `HS 12dB` | High shelf with corner frequency | X | X | |
| `NO` | Notch | X | | O |
| `AP` | All-pass | X | | X |

#### Filter with custom coefficients (IIR)

```
Filter: ON IIR Order <m> Coefficients <b0> <b1> ... <bm> <a0> <a1> ... <am>
```

Generic IIR filter of order *m* with 2*(m+1) coefficients (transfer function `b0 + b1·z⁻¹ + ... / a0 + a1·z⁻¹ + ...`). Since coefficients are sample-rate dependent, combine with `If` / inline expressions when needed:

```
Filter: ON IIR Order 2 Coefficients 0.0380602 0.0761205 0.0380602 1.2706 -1.84776 0.729402
```

#### Delay

```
Delay: 50.5 ms
Delay: 480 samples
```

Time-aligns channels. Prefer milliseconds — the delay stays identical across sample rates.

#### Copy (channel routing/mixing)

```
Copy: LFE=L+R
Copy: C=0.5*L+0.5*R SL=0.5*L+0.5*R
```

Copies/mixes channels with optional coefficients. The reverse syntax `Copy: L=R+LFE` moves instead of duplicating.

#### Convolution (impulse responses)

```
Convolution: File_IR.wav
Convolution: File1.wav File2.wav
```

Convolutes the signal with impulse responses (WAV files). One file per channel; a single file applies to all channels. Used for room correction IRs, headphone cross-feed/virtualization profiles etc. Files are loaded asynchronously and hot-reloaded on change.

#### GraphicEQ

```
GraphicEQ: 0 -6; 100 3.5; 500 -2; 1000 -4; 5000 -5; 10000 -6; 20000 -6
```

Finite impulse response equalizer specified as a frequency/gain node list (auto-interpolated log-spaced nodes). Accepts Room EQ Wizard "GraphicEQ" text export directly.

#### VSTPlugin

```
VSTPlugin: Library <path to .dll> <edit?/gui params...>
```

Loads a VST 2.x plugin into the processing chain.

#### Eval (inline expressions)

```
Eval: myGain = -3.5
Preamp: myGain dB
```

#### Liveprog (EEL scripts)

```
Liveprog: <path to .eel> [param=value ...]
```

Runs an EEL2 (Liveprog) script inside the processing chain. Scripts are compatible with the [RootlessJamesDSP](https://github.com/thepbone/RootlessJamesDSP) / JamesDSP `Liveprog` effect format.

```ini
# run a script with default parameters
Liveprog: effects/drx10k.eel

# override parameters from the config line
Liveprog: effects/drx10k.eel LP_freq=80 all_gaindB=1.5
```

- Paths are resolved relative to the configuration file (absolute paths also work; quote paths containing spaces)
- Parameter overrides must use the numeric keys declared by the script; values are clamped to the declared ranges by the script editor
- The Configuration Editor shows the script name, description, a parameter dialog (numeric sliders/combos for list parameters) and a Browse button to pick a script from the config directory

#### LinkwitzTransform

```ini
LinkwitzTransform: f0 <F0> Q0 <Q0> fp <Fp> Qp <Qp>
```

See [Key Features](#-linkwitztransform) for a description. Source system = the driver in its enclosure (`f0`/`Q0`, e.g. the closed-box values of Fb/Qtc from VituixCAD or the [ESP Linkwitz transform calculator](https://sound-au.com/linkxfrm.zip)); target system = `fp`/`Qp`.

### Control commands

#### Device / Channel

```
Device: <description fragment>;<connection name>;<GUID>   (any part optional, ; separates)
Channel: <channel spec>
```

Switch the current selection scope. `Device` matches against device description, connection name and GUID; special values `All`, `Microphone`, `Disabled`.

#### Include

```
Include: other-config.txt
Include: path/to/config.txt
```

Includes another configuration file inline (relative to the current file). Included files are watched for changes as well.

#### If / ElseIf / Else / EndIf

```
If: deviceName Contains "Speakers"
...commands...
ElseIf: $sampleRate = 48000
...commands...
Else
...commands...
EndIf:
```

Conditional processing. Conditions support string/numeric comparison operators (`Contains`, `StartsWith`, `EndsWith`, `Matches` (regex), `=`, `<>`, `<`, `>`, `<=`, `>=`, boolean `AND`/`OR`/`NOT`) and built-in variables:

- `deviceName`, `connectionName`, `deviceGuid`
- `devicename`, `connectionname`, `deviceguid` (lowercase legacy)
- `sampleRate`, `channels`, `channelMask`

#### Stage

```
Stage: pre-mix   /   post-mix   /   pre-device   /   default
```

Advanced: selects the processing stage for the following filters (used with Voicemeeter/insertion points).

### LoudnessCorrection

```
LoudnessCorrection: State 1 ReferenceLevel 75 ReferenceOffset 0 Attenuation 1.0 \
  LowShelfFreq 150 LowShelfSlope 0.7 LowShelfGainRatio 0.6 \
  HighShelfFreq 8000 HighShelfSlope 1.2 HighShelfGainRatio 0.3 \
  SubsonicState 1 SubsonicCutoff 30 SubsonicOrder 3 SubsonicQ 0.8
```

- `State` — master on/off (the Editor's power toggle)
- `ReferenceLevel` — master volume in dB at which no correction is applied (0 = full volume)
- `ReferenceOffset` — shifts the reference point for targets like -18 dB
- `Attenuation` — scales the correction strength (0–1)

Behavior: when the current volume is *below* the reference level, a low shelf (bass boost) and a high shelf (treble boost) are applied together with a negative preamp (`-gain`); above the reference level, shelves apply negative gain without preamp. Every parameter is documented in the [table above](#-loudnesscorrection-with-subsonic-filter). All parameters except `State`, `ReferenceLevel`, `ReferenceOffset` are optional.

The Editor provides a full GUI for this filter (dials for reference level/offset, attenuation, shelf groups and a checkable **Subsonic filter** group) plus a **Calibrate** button that measures the current master volume and suggests a reference level.

### Expressions and functions

Command parameters support inline expressions evaluated by [muparserx](https://github.com/beltoforion/muparserx) (in this fork built with wide strings). Available helpers:

- String operators: `+` (concatenation), comparison operators
- `regexSearch(string, pattern[, group])`, `regexReplace(string, pattern, replacement)` — PCRE-style regex on strings and registry values
- `readRegistryString(path, key)`, `readRegistryDWORD(path, key)`
- Standard math functions; sample-rate-dependent math e.g. `2*sin(pi*100/$sampleRate)`

---

## Configuration Editor

The Editor (Qt 6) features:

- **Filter chain table** with per-row power toggles, drag & drop reordering, and one row per command line
- **Parameter GUIs** for all filter types (biquad, convolution, GraphicEQ with point editing, VST with plugin UI, loudness correction with calibration, Liveprog with script parameter dialog, etc.)
- **Channel graph** — visual routing view for `Copy` commands with per-channel blocks
- **Analysis panel** — per-channel frequency response plot of the whole chain (incl. convolutions), magnitude/phase, with rulers and export
- **Multiple tabs / configuration files**, `Include`-aware
- **Instant mode** — applies changes to the running audio engine immediately
- Auto-discovery of the installed config path, per-device tabs after DeviceSelector setup

## Differences from upstream

| Feature | Upstream 1.4.2 | This Fork |
|---|---|---|
| Internal precision | 32-bit float | ✅ 64-bit double pipeline |
| AVX2 / AVX-512 | ❌ | ✅ engine + all deps (AOCL-FFTW) |
| ARM64 build | ❌ | ✅ fully native, incl. Qt GUIs |
| CI + NSIS installers (x64 & ARM64) | ❌ | ✅ GitHub Actions |
| LoudnessCorrection shelf params | Hardcoded (75 Hz / 10 kHz, fixed slopes/ratios) | ✅ all parameters configurable |
| Loudness subsonic filter | ❌ | ✅ cutoff / order 1–8 / Q |
| Filter order | Fixed 2nd order | ✅ `Order 1–16` + dB/oct slope syntax, Butterworth cascade |
| Liveprog (EEL2 scripts) | ❌ | ✅ JamesDSP-compatible, x64 & ARM64 |
| LinkwitzTransform | ❌ | ✅ sample-rate-exact, pre-warped |
| Floating-point model | `fp:fast` | ✅ `fp:precise` |
| Build scripts for local builds | ❌ | ✅ `build-platform.cmd`, `build-qtapp*.cmd` |

## Downloads

Pre-built installers are available on GitHub Releases:

👉 **[Latest Release](https://github.com/evoeram/equalizerAPO64/releases)**

- `EqualizerAPO-x64-1.4.2.exe` — 64-bit x86 installer
- `EqualizerAPO-ARM64-1.4.2.exe` — native ARM64 installer

## Building from source

### Prerequisites

- Visual Studio 2022 (Build Tools sufficient) with MSVC v143, ATL, and — for ARM64 — the ARM64 build tools + ATL for ARM64
- Qt 6.x with `qtsvg` (msvc2022_64 kit; for ARM64 the `msvc2022_arm64` kit)
- NSIS 3.x with the plugins `nsArray`, `NSISpcre`, `AccessControl` (ANSI plugin directory) — only needed for building the installers
- CMake (for the dependencies)

### Dependencies

The projects look up prebuilt dependencies via MSBuild properties / environment variables (defaults point to `F:\Git\...`, override them as shown):

- **muparserx** (build with `USE_WIDE_STRING=ON` and `/MD` — mismatched runtime causes LNK2038)
- **libsndfile** (external codecs optional)
- **FFTW** — this fork uses [AOCL-FFTW](https://github.com/thefirekahuna/amd-fftw) builds (AVX2/AVX-512)
- **tclap** (header-only)

Per-platform dependency layout used by the scripts in this repo:

```
deps\
  libsndfile\   build\       (x64)   build32\       (Win32)   buildARM64\       (ARM64)
  amd-fftw\     build\       (x64)   build32\       (Win32)   buildARM64\       (ARM64)
  muparserx\    build\       (x64)   build32\       (Win32)   buildARM64\       (ARM64)
  tclap\        (headers)
```

### Build scripts

Helper scripts (added in this fork) automate local builds:

| Script | Purpose |
|---|---|
| `build-platform.cmd <Win32\|x64\|ARM64> <suffix32\|ARM64\|""> <x86\|x64\|arm64>` | Builds Common, EqualizerAPO.dll, Benchmark, VoicemeeterClient for one platform against the matching deps |
| `build-qtapp.cmd <Project> <buildDir>` | Builds one of the Qt apps (Editor, DeviceSelector, UpdateChecker) for x64: `lrelease` → `qmake` → `nmake -f Makefile.Release` |
| `build-qtapp-arm64.cmd <Project> <buildDir>` | Cross-compiles a Qt app for ARM64 from the x64 host: `vcvarsall x64_arm64`, `QT_ARCH=arm64`, host tools (uic/moc/rcc) from the x64 Qt kit via `qt.conf` |

Example — full x64 pass:

```
build-platform.cmd x64 "" x64
build-qtapp.cmd Editor build-Editor
build-qtapp.cmd DeviceSelector build-DeviceSelector
build-qtapp.cmd UpdateChecker build-UpdateChecker
```

Notes:

- Output locations follow the upstream convention: `Common` builds to `<platform>\Release`, the other MSBuild projects to `<project>\<platform>\Release`
- ARM64 cross-compilation requires host tools to be reachable at the path baked into the generated Makefiles (`C:\Qt\<ver>\bin`); the ARM64 kit's own binaries cannot run on an x64 host
- A GitHub Actions pipeline (`.github\workflows`) builds everything and the installers automatically

### NSIS installers

`Setup\Setup64.nsi` and `Setup\SetupARM64.nsi` expect all binaries laid out as in CI:

- `<platform>\Release\` — `EqualizerAPO.dll`, `Editor.exe`, `DeviceSelector.exe`, `UpdateChecker.exe`, `Benchmark.exe`, `VoicemeeterClient.exe`
- `lib64\` — `libfftw3.dll`, `sndfile.dll`, `Qt6{Core,Gui,Widgets,Network,Svg}.dll` and the `qt\` plugin tree (`iconengines`, `imageformats`, `platforms`, `styles`, `tls`)

For the x64 installer use the Qt **x64** kit's runtime DLLs and plugins; for the ARM64 installer rebuild `lib64` from the **ARM64** kit (then restore the x64 set afterwards). Build with:

```
makensis Setup\Setup64.nsi
makensis Setup\SetupARM64.nsi
```

## Command-line tools

```
Benchmark.exe [--length <seconds>] [--verbose] [--devicename <name>] ...
```

Runs the configured filter chain on a generated signal and reports load time and real-time CPU cost. Handy for validating `config.txt` changes safely:

```
Benchmark.exe --nopause --length 10
```

## Credits

### Original project

- **Equalizer APO** — [Jonas Thedering](http://sourceforge.net/projects/equalizerapo/) (GPLv2 or later)

### Ports & foundations

- **Double-precision port** — [chebum/equalizer-apo-64](https://github.com/chebum/equalizer-apo-64)
- **AVX, CI, ARM64 work** — [TheFireKahuna/equalizerAPO64](https://github.com/TheFireKahuna/equalizerAPO64)
- **LoudnessCorrection** filter — Alexander Walch
- **EEL2 / Liveprog** — vendored from [JamesDSPManager](https://github.com/evoeram/JamesDSPManager) (`extensions` branch), format of [RootlessJamesDSP](https://github.com/thepbone/RootlessJamesDSP) / JamesDSP by James Fung (@james34602)

### Dependencies

[muparserx](https://github.com/beltoforion/muparserx) • [libsndfile](https://github.com/libsndfile/libsndfile) • [FFTW](https://www.fftw.org/) (AOCL build) • [tclap](https://sourceforge.net/projects/tclap/) • [Qt 6](https://www.qt.io/)

## License

Licensed under the **GNU General Public License v2 or later**, same as upstream — see [License.txt](License.txt).


