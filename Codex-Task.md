# Tuno ESP32 Smart Radio • Issue 05.1 revision 2

Use English for all progress updates, UI text, comments and reports.

Implement the following in my current VS Code workspace. Treat the current local code as authoritative. Inspect git status, dialog code, settings, NVS, preview, and installed Bluetooth/I2S dependencies before editing. Preserve uncommitted edits. Do not commit, push, upload firmware, print secrets, edit installed libraries, or change hardware pins. Implement all phases A through E in this session. Complete and build A before B. Build the final result too. Keep the changes independently testable.

## A. Reuse dialogs for settings

Inventory all settings, including mode-specific ones. Keep the settings list as the entry point. Reuse or extend the FM dialog system for every editable setting. Keep navigation-only pages, station browsers and QR displays intact. Reuse existing 128x64 graphics, ProFont, black fill, white 1px outline, black clearance and inverted focus. No background pattern or dimming. Share renderers between device and simulator. Preserve current ranges, units, defaults and stored settings.

- Backlight and dim level use sliders with numeric values and live preview. Restore actual previous lighting on cancel, including when previewing dim level.
- Standby timeout, 12/24 h, existing toggles and presets use a choice dialog. Existing EQ controls preview edits with rollback. Do not introduce unrelated new settings.
- Date/time uses a compact field editor. Split date and time into consecutive pages if needed, one draft and one final Save. Respect current date format, leap years, 12 AM/PM, 24-hour mode, time zone, manual clock and existing network sync policy. Rotate to edit, press to advance, explicit Save commits. Never change system time during preview or restore a frozen old timestamp on cancel. Keep time running.
- Confirm existing destructive actions with No selected. Use existing notifications for results. On save failure report the problem and keep a consistent recoverable state.
- Menu cancels one level, returning to the same highlighted item. Encoder hold cancels the edit and returns to the player. Restore temporary effects on every cancel/abandon path. Keep previous save values until explicit acceptance. Avoid redundant NVS writes. Consume the triggering event and suppress release after a hold. No blocking delays. Keep pot and audio responsive.

## B. Bluetooth link sounds

Use the supplied BtCues.h in this folder. Copy it into the firmware source tree as appropriate and include it in only one translation unit. The WAVs are auditions only. Use flash-backed signed mono PCM and a small bounded working buffer. Preserve the MAX98357A output and existing pin assignments. No new buzzer, SD card, filesystem or network dependency.

- Add a persisted Bluetooth sounds On/Off choice using phase A. Default On. Play one rising cue after an actual A2DP connection and one falling cue after a genuine disconnect. Deduplicate repeated events. Suppress boot/waiting, failed pairing, track changes, pause/resume, deliberate mode exit and shutdown. Cancel stale queued events after reconnect or mode change.
- Honor current 0–15 volume and mute, including while disconnected. VOL 0 is silent. Keep cues quiet, ramp transitions, cap peaks, avoid double attenuation, and never modify phone volume or music EQ. Do not delay or truncate music to finish a cue.
- Inspect actual I2S ownership and lifecycle. A disconnected or idle phone may send zero PCM callbacks. Ensure cues can play during silence. Queue events from callbacks, never block there. Use one serialized audio output owner. No simultaneous driver installs or competing writes. Resample to the active rate and duplicate to stereo as required. When music starts, mix with headroom or fade the cue out promptly. Stop cleanly on source changes. If the installed driver cannot safely play a disconnected cue, report that limitation rather than forcing an unsafe driver reset.
- Preserve Internet Radio async playback, FM scanning, presets, controls, Bluetooth metadata, visualizers and other modes.

## C. Device name, notifications and phone interruptions

- Use separate states for the A2DP link, streaming, AVRCP playback and UI. A connection starts only on a real disconnected-to-connected transition. A disconnect ends a previously connected session. A duplicate callback, idle stream, loss of metadata, suspended audio or silence is never sufficient.
- Look up the remote phone's advertised Bluetooth name asynchronously. Check the installed ESP32-A2DP headers for set_peer_name_callback or a supported equivalent. Preserve all existing callbacks. Do not replace the library GAP handler, scan for devices, add HFP/BLE, upgrade dependencies blindly, or require an Android app. If the name cannot be retrieved, fall back to generic status. Never substitute the radio's advertised name, a MAC address or a hardcoded phone model.
- Copy callback strings into bounded owned storage before returning, sanitize unsupported glyphs and truncate by measured width. Match results to the active peer/session. Forget stale data when phones change. Do not log or persist personal identifiers.
- In BT mode show a nonblocking two-second popup with "Connected" and the phone name. If the name arrives late, update the current popup without extending its deadline or replaying the sound. Show the phone name on the connected idle screen when no track is loaded. Retain existing track details while paused. On genuine disconnect show "Disconnected" with the last known name for that event, then show the existing waiting screen. Keep radio pairing name on that waiting screen.
- Never interrupt an edit, confirmation or other modal with a stale notification. Suppress or defer transient notices if necessary. Sounds Off only disables sound. Keep status information visible.
- During a call the phone may pause, suspend or silently mute media. Keep Bluetooth connected when the link remains up. No chimes, disconnect popup, invented call detection, caller ID, forced pause/play, forced reconnect or track reset on a stream interruption. Let the phone decide whether playback resumes. On confirmed pause or suspension, freeze elapsed time and vinyl and decay the spectrum. If audio is only muted, follow available playback state. A real link loss follows normal disconnect handling. No hands-free audio or call controls.

## D. Bluetooth song progress bar, display only

- Keep existing header, volume, vinyl, title, artist and live spectrum. Fit elapsed time, a thin progress line with marker, and total time in the 128×64 player. Use the current font metrics. Try 2 px line and 3×3 marker, reducing spectrum height only when necessary. Check long titles and hour-long tracks.
- Verify installed AVRCP duration and playback position support. Use valid position events as authoritative, including seeks made on the phone. Between samples, advance from a monotonic time reference only during confirmed playback. Rebase on updates and resume, handle millis rollover, reject unknown sentinels and invalid values, and clamp to duration. Avoid a blocking or high-rate poll.
- If duration is unknown or the source is live, show elapsed only and hide proportional progress. If position is unavailable, use a clearly identified elapsed estimate from observed playback. Do not claim exact phone synchronization. Reset on genuine new track or new peer, never on a pause or a metadata refresh. Clear stale position and duration when the track changes.
- Preserve BT Next/Previous short presses and existing encoder track changes. Keep Play/Pause, Menu and encoder hold behavior unchanged. No Bluetooth FF/REW commands, seek gestures, simulated winding sounds or new hold bindings. Preserve FM seek and Internet Radio controls.

## E. Additional acceptance checks

Use the same rendering code in the simulator when practical. Test short and long peer names, missing and delayed names, phone A changing to phone B, a delayed callback from A, and notification conflicts with settings. Test zero, unknown and long durations, pause/resume, track change, remote seek and a live stream. Check for clipping. Verify that connect → play → suspend → resume → disconnect produces exactly one rising and one falling cue with sound enabled at audible volume. Also exercise an idle disconnect without subsequent PCM callbacks.

Include in the English report a real-phone test plan using YouTube Music, an incoming call while playing, an incoming call while already paused, call rejection and completion, genuine disconnect, reconnect, and switching back to FM. State which event types the installed library actually exposes and which behaviors still require the phone and ESP32.

## Verify and report


Build PlatformIO firmware and regenerate the WebAssembly preview. Check dialogs at minimum and maximum values. Test cancel, hold, save/reopen, unchanged settings, date edge cases and no input leakage. Exercise a mocked event sequence for cold start, connect twice, pause, resume, disconnect twice, reconnect, intentional mode exit, sounds off, mute and VOL 0. Check cue rate/channel conversion and memory cost. Report build results, RAM/flash delta, actual settings covered, changed files, limitations and a short hardware checklist in English. Distinguish simulated checks from hardware results.
