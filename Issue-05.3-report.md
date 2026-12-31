# TUNO Issue 05.3

## EQ finding and change

The confirmed defect was the confirmation flow. Turning selected a row. The first short press opened a separate preview editor and only a second confirmation saved the bands. Leaving that editor restored the old EQ. The active marker represented the committed value. That explains a selection disappearing on exit. It does not establish why any particular hardware listening test sounded unchanged. Both original digital paths already consumed EQ gains. No broken coefficient calculation or failed physical NVS write was established.

Sound Presets now opens on the committed row. Turning previews a curve. One short press commits it, leaves the highlight in place and updates the star. Leaving without confirmation restores the committed curve. Serial and menu changes share the same save path. All eleven names, gain triples, master volume mappings and existing EQ headroom are retained.

A changed triple is saved in one checked Preferences write to player/eqBands. Unchanged choices skip the write. Failure restores the previous curve and reports an error. Boot reads the packed value and falls back to legacy eq0, eq1 and eq2 keys. Older firmware will only see the legacy keys if downgraded.

Bluetooth reads an atomic snapshot at the decoded stereo PCM boundary. Filter history belongs to the callback. It crossfades curves over 5 ms at the current sample rate. Flat bypasses filtering after the fade. Internet Radio copies the gains and request ID through the existing worker queue without changing the stream generation. The worker calls setTone directly at startup and moves each band by at most 1 dB per 8 ms during playback. The installed Audio.cpp recalculates IIR coefficients and processes samples before audio_process_i2s. The SI470X path uses tuner controls and analog audio. Software EQ does not process FM.

Serial lines beginning with [EQ] show the name, bass, mid, treble in dB, mode, DSP state and NVS status. A saved choice can remain pending until audio resumes. Applied means the Bluetooth callback processed the curve or the Internet worker reached the target and observed outgoing PCM. It cannot confirm amplifier output. Saved, unchanged and failed describe writes. Active and preview identify a later audio acknowledgement.

## Typography

Settings and both browsers already used u8g2_font_profont10_mf. The old player used a separate uppercase bitmap renderer. Shared roles now live in src/ui/Font.h. The ESP32 draws native glyphs. preview/render.py extracts the same installed U8g2 glyph rows, verifies bearings and advances and generates a local build header for WebAssembly and host checks. No bitmap stretching or overprinting is used.

| Screen or element | Native U8g2 ProFont |
|---|---|
| Main list, Settings, Presets, browsers, Info, WiFi setup, QR labels, dialogs and notices | 10_mf |
| Player and main menu status time and volume, home volume | 12_mr |
| AM/PM, list header clocks and channel indicators | 10_mf |
| Bluetooth title and waiting heading, Internet station | 15_mr |
| Artist, secondary title, device name, playback times, waiting instructions, status labels and LIVE | 10_mf |
| FM frequency, unit, ST, RDS name, RadioText | 22_mn, 10_mf, 10_mf, 10_mf, 12_mr |
| Home clock, seconds, date and scrolling line | 22_mn, 10_mf, 10_mf, 10_mf |
| Standby and clock mode | 29_mn with 10_mf AM/PM |

src/ui/UiConfig.h sets title, artist and station to 70 ms/pixel, RadioText to 60 ms/pixel, hold to 1500 ms and gap to 18 pixels. Each row uses its own text age and native advance. Short rows stay fixed. Printable ASCII case is preserved. Existing metadata sanitization still limits non-ASCII text. Station browser rows retain their fixed space for the playing icon.

## Software verification

PlatformIO radio release builds passed against local baseline d04884c. Figures are static bytes reported by PlatformIO, not run-time heap measurements.

| Build | RAM | Flash |
|---|---:|---:|
| Baseline | 76,040 | 2,190,257 |
| Typography checkpoint before EQ changes | 76,040 | 2,186,153 |
| Final | 76,192 (23.3%) | 2,189,633 (69.6%) |

The typography checkpoint saved 4,104 flash bytes including renderer changes. The final build adds 152 RAM bytes and saves 624 flash bytes overall. The existing optional AudioTools warning remains.

The WebAssembly build passed. Open preview/LCD_v1.0.html and expand Compare LCD screens for 14 examples. Use the Clock editor for 12/24 hour format. The watch path remains available through preview/render.py --watch. Build firmware before generating the preview so the local U8g2 source is present. Generate the preview before compiling host checks.

Reviewed the 14 simulated frames. No unintended overlap or clipping was visible in those examples. Long scrolling text intentionally enters and leaves the viewport. Node checks exercised real WASM with a mock DOM, including case, stationary and moving titles, hold timing, VOL 0/15, clock formats, EQ selection and dialogs. Native radio checks passed for all presets with synthetic stereo PCM, a mock tone receiver and mock storage including cancellation, failed writes and reload. Existing Bluetooth transition, cue and output worker checks passed. The simulator does not emulate physical audio, NVS, ESP32 scheduling or LCD contrast.

## Hardware checklist

1. Start Bluetooth music at a comfortable volume. Open Sound Presets. Compare Flat, Bass Boost, Vocal and Night. Confirm one press moves the star and Serial shows saved or unchanged and then applied when PCM is available.
2. Preview another preset and exit without saving. Verify the sound reverts and reopening highlights the saved row. Repeat while paused, then resume and check the pending acknowledgement.
3. Switch to Internet Radio. Verify the same preset after startup, change it during a stream and listen for interruption, clipping or clicks. Reboot and return to Bluetooth to check the new global selection.
4. Verify analog FM playback, tuning, RDS, RadioText and station browsing. Check the absence of a digital EQ menu in FM.
5. Check all screens on the 128x64 LCD with VOL 0, 5 and 15, both clock formats, mixed-case text, long metadata, standby and dialogs. Check vinyl, spectrum, progress, rapid skips and repeated link chimes.

No device was flashed or tested. Physical loudness, transient behavior and persistence across real power cycles remain unverified.

## Modified and added files

- Issue-05.3-report.md
- preview/LCD_v1.0.html
- preview/desktop.cpp
- preview/render.py
- preview/template.html
- src/PlayerUI.h
- src/apps/Bluetooth.h
- src/apps/BluetoothEQ.h
- src/apps/InternetRadio.h
- src/core/Dialogs.h
- src/core/Equalizer.h
- src/core/HomeHelpers.h
- src/core/Menus.h
- src/core/Portal.h
- src/core/SerialCommands.h
- src/core/Settings.h
- src/core/State.h
- src/main.cpp
- src/ui/BluetoothPlayer.h
- src/ui/Canvas.h
- src/ui/Dialog.h
- src/ui/FMPlayer.h
- src/ui/Font.h
- src/ui/Header.h
- src/ui/Player.h
- src/ui/PlayerText.h
- src/ui/SetupScreen.h
- src/ui/UiConfig.h
- src/ui/WiFiPlayer.h
- tools/preview_checks.cjs
- tools/radio_checks.cpp
