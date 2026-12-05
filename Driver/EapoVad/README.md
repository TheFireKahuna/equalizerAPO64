# EapoVad: Equalizer APO virtual audio driver

Fork of the Microsoft SysVAD sample (`audio/sysvad`, Microsoft Public License, see
`LICENSE.SysVAD-MS-PL.txt`; the original copyright headers are kept).

## What it does
Registers a **pool of 8 render endpoints** (`Equalizer APO Output 1..8`) that accept audio and
discard it. The Equalizer APO engine records each used endpoint with WASAPI loopback, applies the
filters of that device and plays the result on the real device (see `docs/NEW_ARCHITECTURE.md`).
There are no capture endpoints, no Bluetooth / USB / A2DP / HDMI / SPDIF endpoints and no sample APO.

## Differences from SysVAD
| File | Change |
|------|--------|
| `Driver/minipairs.h` | pool of `EAPO_VAD_POOL_SIZE` speaker endpoints (`WaveEapo<i>`, `TopologyEapo<i>`), no capture endpoints |
| `adapter.cpp` | `InstallAllCaptureFilters` is a no-op (a loop over zero endpoints would fail `/WX` with C4296) |
| `Driver/EapoVad.vcxproj`, `EndpointsCommon/EndpointsCommon.vcxproj` | renamed, `SYSVAD_BTH_BYPASS` / `SYSVAD_USB_SIDEBAND` removed, removed sources dropped |
| `Driver/EapoVad.inx` | **generated** by `tools/gen_inx.py` (hardware id `Root\EapoVad`, service `eapovad`) |
| removed | Bluetooth, USB, A2DP, keyword detector, sample APO, package, HDMI, SPDIF, mic, headphone code |

To change the pool size edit `EAPO_VAD_POOL_SIZE` and the list of `EAPO_SPEAKER_ENDPOINT(...)` /
`&EapoVadPool[..]` lines in `Driver/minipairs.h`, then run `python tools/gen_inx.py <N>`.

## Status
**Never compiled or loaded yet.** First steps:
1. Run the "Build driver (experimental)" workflow and fix compile errors (warnings are errors).
2. On a test machine: `bcdedit /set testsigning on`, reboot, then
   `pnputil /add-driver EapoVad.inf /install` and create the root device
   (`devcon install EapoVad.inf Root\EapoVad`, or `SetupDiCreateDeviceInfo` from the app).
3. Check that "Equalizer APO Output 1..8" appear in the Windows sound settings and that
   `Engine/EngineCli` can capture them with loopback.

## Open questions (prototype next)
* **Names.** Windows composes the endpoint name from the topology filter and the device
  description. Renaming an endpoint to `<original> (Changed)` has to be done by the app at
  runtime (MMDevices property store) or from the driver (`DEVPKEY_DeviceInterface_FriendlyName`).
* **Hiding unused endpoints.** Enable only the pool endpoints that are in use.
* **Signing.** Test-signing for development. For other machines: EV certificate + Microsoft
  attestation signing (Partner Center).
