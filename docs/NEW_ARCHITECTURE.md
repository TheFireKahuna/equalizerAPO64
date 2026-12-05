# Equalizer APO (modern fork): virtual-device architecture

Goal: one application, no Device Selector, no changes to the original audio devices.
For every physical output device the app provides a virtual device named
`<original name> (Changed)`. All filters apply only to that virtual device, and each
virtual device has its own settings.

## Data flow

    apps  ->  "<Device> (Changed)"  (virtual endpoint, our driver, just a sink)
          ->  WASAPI loopback capture          [Engine/VirtualDeviceStream]
          ->  FilterEngine + config of THAT virtual device
          ->  WASAPI render on the original physical device

* The driver never has to move audio to user mode: WASAPI loopback on a render
  endpoint already returns everything apps play to it. So the driver only needs
  *render* endpoints that accept and discard audio (SysVAD's speaker endpoint
  does this already). No capture pins, no custom IOCTL data path.
* The existing filter code (`FilterEngine`, `filters/`, VST host, Editor) is reused unchanged.
  There is no APO, no `audiodg.exe` registry install and no Device Selector any more.
* The original device is only opened as a normal shared-mode render client.

## Per-device settings

    %ProgramData%\EqualizerAPO\devices\<physical device id hash>\config.txt

One directory per virtual device (the FilterEngine watches the directory of its config
file, so keep one config per directory). The Editor opens the config of the selected
virtual device instead of the global `config\config.txt`.

## Components and status

| # | Component | Status |
|---|-----------|--------|
| 1 | `FilterEngine` standalone mode (no registry ConfigPath, live reload of a custom file) | done (`setStandalone`) |
| 2 | `Engine/VirtualDeviceStream` (loopback -> filters -> render, drift compensation) | written, **not compiled or run yet** |
| 3 | `Engine/EngineCli` smoke test | written, not compiled |
| 4 | Driver `EapoVad` (fork of SysVAD) | not started |
| 5 | Device manager: creates/maps virtual devices to physical ones, names them, starts one stream each | not started |
| 6 | Editor integration: device list, per-device config, remove Device Selector / APO install checks | not started |
| 7 | Installer: driver install, auto start of the engine | not started |

Step 2 can be tested without the driver: any second render endpoint (for example a
VB-Cable input) can play the role of the virtual device.

## Driver plan (fork of microsoft/Windows-driver-samples `audio/sysvad`)

SysVAD registers a fixed list of endpoints in `TabletAudioSample/minipairs.h`
(`g_RenderEndpoints`, `g_CaptureEndpoints`) which `adapter.cpp` installs through
`InstallAllRenderFilters` / `InstallAllCaptureFilters`. Plan:

1. Keep only the speaker miniport (`speakertopo.cpp`, `minwavert*.cpp`); drop capture,
   HDMI, SPDIF, Bluetooth, USB, keyword detector, APO sample and the save-to-file feature.
2. Register a **pool of N speaker endpoints** (for example 8, each with its own
   `ENDPOINT_MINIPAIR`, topology and wave filter names) instead of one. Endpoints cannot
   be created on demand in SysVAD, which is why a pool is used.
3. Make the stream a pure sink: consume data at the device clock and discard it
   (`minwavertstream.cpp`).
4. Names: the app assigns a pool endpoint to a physical device and sets its friendly name
   to `<original> (Changed)`. How to set the name reliably (endpoint property store under
   `MMDevices`, or `DEVPKEY_DeviceInterface_FriendlyName` from the driver) is the first
   thing to prototype, because it decides whether the pool can be hidden/renamed cleanly.
5. Disable unused pool endpoints so only used virtual devices are visible.
6. Offload/format: expose one float32 stereo-or-more format and let the Windows audio engine convert.

### Signing (unavoidable)
* Development: test-signing mode (`bcdedit /set testsigning on`).
* Distribution: an EV code-signing certificate and Microsoft attestation signing
  through the Partner Center hardware dashboard. Without that, Windows 10/11 will not
  load the driver on normal machines.
* SysVAD is under the MS-PL license; keep the license text and copyright notices.

## Risks
* Clock drift between the virtual device and the physical device is handled by a small
  adaptive resampler. It needs long-run testing (hours) for glitches.
* Added latency about 40 ms (adjustable). Fine for music/video, not for live monitoring.
* Apps that use exclusive mode on the original device bypass the whole chain.
* The default device must be set to the virtual device (or apps chosen per app in Windows
  sound settings). The app can set this through the (undocumented) policy config interface.

## Virtual inputs (microphones)

The mixer lets you pick an *input* device too; that must create a virtual **input** device
(`<mic> (Changed)`). Loopback only works for outputs, so inputs need a different path:

    real microphone -> WASAPI capture -> FilterEngine (config of that strip)
                    -> render into a hidden "cable" output of the driver
                    -> the matching virtual capture endpoint (what apps record from)

This means the driver needs **cable pairs**: a render endpoint and a capture endpoint that
share a kernel ring buffer (what a render stream writes is what the capture stream reads, as in
VB-Cable). The current `EapoVad` only has render sinks, so the next driver step is:
* add M capture endpoints (`TopologyEapoIn<i>` / `WaveEapoIn<i>`, based on SysVAD's mic-in
  miniport) and M hidden render endpoints, paired 1:1;
* connect the paired streams with a shared ring buffer inside the driver (`minwavertstream.cpp`
  render side writes, capture side reads; silence on underrun);
* extend `tools/gen_inx.py` and `minipairs.h` with the input pool.

## Mixer UI (`Mixer/`)

Qt Widgets front end, FL-Studio-style: one strip per virtual device on the left (number, IN/OUT
badge, editable name, preset selector, enable LED, fader, mute), the selected strip on the right
(device selector on top, 10 effect slots, config preview). Each strip writes its own
`devices/<id>/config.txt` (Preamp from the fader + one line per slot), which is exactly what
`FilterEngine` in standalone mode loads and watches. The audio side is behind the
`DeviceBackend` interface; `StubBackend` is used until the real backend (driver pool +
`VirtualDeviceStream`) exists.
