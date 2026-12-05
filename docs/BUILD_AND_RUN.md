# Building and running the combined app

## What is in the repo now
| Part | Folder | Built by |
|------|--------|----------|
| **Mixer** (the one app: strips, slots, engine) | `Mixer/`, `Engine/` | `build.yml` (qmake, same step as the Editor) |
| Filter engine, filters, VST3 host (standalone mode for per-device configs) | repo root, `filters/`, `helpers/` | `build.yml` (`Common.lib`) |
| **Virtual audio driver** `EapoVad` (8 virtual outputs) | `Driver/EapoVad/` | `driver.yml` (manual start, unsigned) |
| Installer | `Setup/` | `build.yml` (`create-installer` job) |
| Editor (VST3 panels, analysis) | `Editor/` | `build.yml` (still built and installed) |

The installer no longer installs the APO to the real devices (`DeviceSelector /i` and the
`DisableProtectedAudioDG` registry value are commented out in `Setup/Setup.nsi`). The original devices stay untouched.

## 1. Build
Push the repo to GitHub. `build.yml` builds `EqualizerAPO.dll`, `Mixer.exe`, the Editor and the installer
(artifacts `EqualizerAPO-<platform>-<simd>` and `EqualizerAPO_Setup-*`).
Run the **Build driver (experimental)** workflow by hand to get `eapovad.sys` + `eapovad.inf` (unsigned).

Local Mixer-only build (Windows, Qt 6, MSVC): build `Common.lib` first (the solution), then
`qmake Mixer\Mixer.pro && nmake` with the same environment variables as for the Editor
(`LIBSNDFILE_*`, `FFTW_*`, `MUPARSERX_*`, `VST3_SDK`). On other platforms `Mixer.pro` builds with the
demo backend (fake devices), which is how the UI was developed.

## 2. Install the driver (test machine)
1. `bcdedit /set testsigning on`, reboot.
2. `pnputil /add-driver eapovad.inf /install`
3. Create the device: `devcon install eapovad.inf Root\EapoVad`
4. "Equalizer APO Output 1..8" must appear under Sound > Playback.

## 3. Use the app
1. Start `Mixer.exe`, click **+**.
2. Pick a real **output** on the right: a virtual device is assigned from the driver pool and the strip starts
   processing (`Mixer` status bar shows the result).
3. In Windows, choose the virtual device as the output of an app (or as default device). Its sound goes through
   the 10 slots of that strip and out of the real device.
4. Strips store their settings in `%APPDATA%\EqualizerAPO-Mixer\` (`mixer.json`, `presets\`,
   `devices\<id>\config.txt`).

## Known gaps (honest list)
* **Nothing here has been compiled with MSVC / run on Windows yet.** The UI was built and rendered with Qt on Linux;
  `Engine/` and `WinBackend` were syntax-checked against the Windows headers with mingw only.
* **Virtual inputs (microphones)** are not available: they need cable pairs in the driver (see `docs/NEW_ARCHITECTURE.md`).
  Choosing an input shows a message.
* **Renaming** the driver endpoint to `<device> (Changed)` is best-effort (needs administrator rights); otherwise the
  endpoint keeps the name "Equalizer APO Output n". The mixer shows its own name in any case.
* The driver is unsigned (test-signing only) and has never been loaded.
* Per-slot editors are plain text fields; the VST3 plugin panels of the Editor are not embedded in the mixer yet.
