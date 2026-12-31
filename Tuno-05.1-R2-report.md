# Tuno 05.1 revision 2 implementation and verification

The matching task was at the workspace root. The requested nested folder was absent. Measurements use the existing local project with its uncommitted edits. No upload, commit, push, pin change or dependency modification was performed.

## Builds

| PlatformIO radio build | Static RAM bytes | Flash bytes |
| --- | ---: | ---: |
| Local baseline | 74,616 | 2,120,445 |
| Phase A before Bluetooth work | 74,656 | 2,121,977 |
| Final | 75,120 | 2,181,457 |
| Final increase | 504 | 61,012 |

All three builds passed. The final image is in `.pio/build/radio/firmware.bin`. ESP32-A2DP 1.8.7 issued its AudioTools include warning. This project uses the supported legacy I2S path. Both the phase A and final WebAssembly builds passed. Open `preview/LCD_v1.0.html` and use Dialog preview or the Bluetooth controls. The browser simulates events, preferences and bars without producing audio.

The supplied header was copied byte for byte. Its signed 16 kHz mono arrays occupy 51,200 bytes of flash. The Bluetooth worker uses a 3,072-byte task stack and 16 queue entries of 520 bytes each, totaling 11,392 dynamic bytes before RTOS overhead. Each PCM block holds 128 stereo frames. Static RAM above excludes heap, task stacks and DMA.

## Settings and behavior

- Settings covers Backlight 1 through 10 (default 8), Dim level 0 through 10 (default 1), Standby Off, 30 seconds, 1, 2 or 5 minutes (default 1 minute), Clock 12 or 24 hours (default 12), Set date / time and Bluetooth sounds (default On). The sound switch is accessible from every mode.
- Sound Presets remains under the Bluetooth and Internet Radio menus. All 11 choices preview through the existing EQ paths. Custom three-band gains remain serial-only. Existing FM station actions, WiFi help, setup and QR navigation remain in place. Reset WiFi uses a No-first confirmation and reopens setup on success.
- Menu cancels the draft. Encoder hold cancels to the player or clock. Lighting rollback restores the actual prior level. Saves skip unchanged values. EQ keeps the existing three keys with best-effort rollback on partial storage failure. WiFi reset can be retried after a partial erase.
- Date and time keep the year-month-day order, 2024 through 2099 editor range, Sri Lanka time zone, RTC retention and network sync policy. Hour rotation covers all 24 hours including both AM and PM. Only the final Save sets time. Dates outside the runtime clock range report failure. Verify the upper range on this ESP32 core.

## Bluetooth integration and limitations

The installed sink exposes A2DP connection and audio states, sample rate, raw and volume-adjusted PCM, volume changes, AVRCP metadata, track change, playback status and position notifications. Playing time was added to the requested metadata mask. Position notifications use a one-second subscription when supported. The display marks elapsed estimates with EST. Phone support determines synchronization. Live or unknown duration hides the bar. Title changes provide a fallback when track events are missing. Identically named consecutive tracks need a track event to distinguish them.

The installed library lacks set_peer_name_callback. Its existing GAP handler receives a remote-name result with the peer address. The sink subclass observes this result, forwards the event to the library and checks the active address in RAM. The library request remains asynchronous. Missing names give generic status. The GAP event provides no request ID to distinguish delayed responses across rapid reconnections of the same address. The application adds no identifier logging or persistence.

One worker writes to the existing MAX98357A driver. It keeps TX available during idle and mixes cues after music EQ and volume processing. The newest link transition replaces pending sound. Intentional exits stop the worker before the existing source reboot. The Internet Radio worker retains its separate mode lifecycle. If the audio queue or worker cannot be allocated, the original sink handles music without cues. A full queue can drop PCM under overload. Check the serial heap command for BT queue overruns. Actual heap margin, driver timing, acoustic levels and call behavior require hardware.

## Reproducible local checks

Run from the project root in PowerShell.

```powershell
& ~/.platformio/penv/Scripts/pio.exe run
.venv/Scripts/python preview/render.py --no-open
.venv/Scripts/python -m ziglang cc -std=c++17 -fno-exceptions -fno-rtti tools/radio_checks.cpp -o preview/build/checks.exe
& preview/build/checks.exe
node tools/preview_checks.cjs
```

Both test programs passed. The C++ host checks use mocked peripherals, clock writes and storage. They cover slider bounds, rollback, hold and release, queued event suppression, unchanged saves, failure, reopen, EQ, clock formats, leap day, final Save and default No. Session checks cover cold start, duplicate connection and disconnect, streaming, suspension, pause and resume, reconnect, a delayed name from phone A after phone B connects, notification timeout and conflicts, seek, rollover, metadata refresh, track change and unknown duration. The audible sequence produced one rising and one falling event. Off, mute and zero volume suppressed events. The mixer completed both cues without PCM input, superseded an old cue, stopped on exit and passed stereo, frame count, peak and full-scale mixing checks at 16, 44.1 and 48 kHz.

Node ran the generated script and actual WebAssembly with a mock DOM. Checks covered dialog bounds, save, cancel, delayed names, modal conflicts, long titles, a two-hour track, marker and spectrum separation, paused estimates and zero duration. These checks do not exercise physical buttons, Bluetooth transport, NVS, LCD contrast or the amplifier.

## Real-phone checklist

1. Boot in Bluetooth mode. Verify silent waiting and failed pairing. Connect at an audible level and check one rising cue and a two-second popup. Test short, long and unavailable phone names. Disconnect while idle before starting media and listen for one falling cue.
2. Reconnect and play YouTube Music immediately. Check music startup, EQ, pot, metadata, progress, a phone seek, long tracks, live streams, Next, Previous and encoder track changes. Watch heap and queue overruns.
3. Receive a call while playing. Reject it, then repeat and answer through completion. Repeat while already paused. Expect no link alerts while connected. Confirm paused or suspended playback freezes elapsed time and vinyl, decays bars and preserves metadata. For silence alone follow available playback status. Leave resumption to the phone.
4. Disconnect genuinely and reconnect, then switch phones. Check the old name disappears. Repeat with an edit open, sounds Off, mute and volume zero. Verify sound preference survives restart and popups respect the modal.
5. Switch deliberately to FM. Check for no falling cue, verify seek, scan and saved presets, then test Internet Radio startup and asynchronous switching. Check live brightness and EQ rollback, clock Save, network sync and physical LCD clipping.

## Files touched in this session

- Firmware entry and adapter files include `src/main.cpp`, `src/Config.h` and `src/PlayerUI.h`.
- Under `src/core` the files are Clock.h, Controls.h, Dialogs.h, HomeHelpers.h, Menus.h, Playback.h, SerialCommands.h, Settings.h and State.h.
- Under `src/apps` the files are Bluetooth.h, BtCuePlayer.h, BtCues.h, BtEvents.h, BtOutput.h, BtSession.h and InternetRadio.h.
- Shared UI files are `src/ui/BluetoothPlayer.h`, `src/ui/Canvas.h` and `src/ui/Dialog.h`.
- Preview files are `preview/desktop.cpp`, `preview/template.html` and regenerated `preview/LCD_v1.0.html`. Tests are `tools/radio_checks.cpp` and `tools/preview_checks.cjs`. This report is `Tuno-05.1-R2-report.md`.
