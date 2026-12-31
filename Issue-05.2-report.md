# ESP32 Smart Radio · Issue 05.2

## Results

PlatformIO radio build passed. Static RAM reached 76,040 bytes of 327,680. Flash reached 2,190,257 bytes of 3,145,728. The existing optional AudioTools warning remains. The build uses the installed legacy Bluetooth I2S output. The LCD WebAssembly preview was regenerated and its Node checks passed. No board was flashed and no Git commit or push was performed.

## Connection chimes

**Confirmed in the previous code and reproduced on the host.** The single-link session rejected DISCONNECTED if the callback address differed from the stored address. An empty disconnect address left the session marked connected. That suppressed the falling cue, and every subsequent connection from that phone was classified as a duplicate. Music packets still passed because the session continued to look connected.

| Five cycles using one worker and one mock driver | Before | After |
| --- | ---: | ---: |
| Matching addresses on both edges | 10 completed | 10 completed |
| Empty disconnect address | 1 completed | 10 completed |

**Hardware cause still to verify.** No trace from the affected ESP32 was available. These results establish a specific software failure with the reported symptoms. They cannot establish the contents of the phone's real callbacks. A new address-absent or address-changed message will identify this case without printing personal identifiers.

The session now honors final disconnects from the single-link sink, including cleared addresses. It filters duplicates and late teardown of a previously replaced phone. Intermediate connection states, AVRCP changes, audio suspension and metadata do not request sounds. The worker retains the last consumed request number and resets PCM position, fractional phase, rendered count, peak and write counters after completion, cancellation or error. A newer link event supersedes stale audio. Intentional exit disables the worker before teardown. Mute, zero volume, sounds Off and zero cue trim still suppress playback.

The installed ESP32-A2DP 1.8.7 base sink has empty connection-specific I2S task startup and shutdown hooks. Its audio state gate controls decoded PCM. The existing single output worker continues to feed idle cues independently, leaving the same I2S driver installed. The tests did not reproduce a driver lifecycle or one-shot initialization failure. No gain, EQ, PCM data or pin changes were made.

## Track changes

The old AVRCP track callback immediately cleared the displayed metadata and progress. The LCD rendered every brief A2DP or AVRCP pause as a user-visible pause. Empty metadata could select the idle layout, and a later title could erase an artist or duration delivered first.

The firmware now separates the last published track from incoming metadata and the actual playback clock from the visible play indicator. Button and encoder skips give the display advance notice. Phone track notifications, a changed title and a known end-of-track gap also participate. The player keeps the last coherent snapshot while the new clock starts at confirmation and accepts phone position updates. The new text and progress publish together. A new generation restarts scrolling even for repeated titles. The vinyl clock and elapsed time stop during suspension, and the spectrum uses the actual audio state. A radio pause bypasses the display grace period. Real link loss immediately clears the transition. Unchanged frames no longer force an LCD transfer.

Timing constants in `src/apps/BtSession.h` use unsigned millisecond differences.

| Constant | Value | Purpose |
| --- | ---: | --- |
| TRACK_TRANSITION_GRACE_MS | 1,000 ms | Hold the player across a track gap and bound the wait for missing fields after confirmation |
| METADATA_SETTLE_MS | 150 ms | Group separately arriving metadata |
| PAUSE_CONFIRM_MS | 400 ms | Confirm an ordinary remote pause or suspension |

## Verification and limits

- `tools/bt_output_checks.cpp` ran the production output worker against mock queue and I2S functions. It passed five cycles for each address pattern with duplicate notifications, idle playback, disconnect with queued music, recovery after a simulated write failure, intentional shutdown and sound suppression.
- `tools/radio_checks.cpp` passed local skips, rapid skips, automatic and phone changes, artist-first and delayed metadata, missing metadata, position updates, real pause, resume, short suspension, a call-like interruption, link loss during a skip and timer rollover.
- `tools/preview_checks.cjs` exercised the regenerated WebAssembly player in a mock DOM. The browser simulates a 150 ms handoff. It checks the visible rows, pause pixels and rapid skips. Firmware event timing is covered in the C++ tests.
- The library does not tag individual metadata fields with a track identity. Very late responses can be ambiguous, especially when a phone omits track notifications or uses identical titles. After the bounded wait the existing generic player text is used until more information arrives. A rapid reconnect can interrupt an unfinished disconnect sound. A driver write count does not prove audible output.

## Hardware checklist

1. Open Serial at 115200 baud. In Bluetooth mode enable sounds, unmute and select a comfortable nonzero volume. Run `audioinfo`. Leave the phone idle. Connect and disconnect five times without rebooting, allowing a second per edge. Expect one rising and one falling sound per cycle.
2. Watch for `link connected`, `link disconnected`, `link disconnected (address absent)` or `link disconnected (address changed)`. Each accepted cue should show `requested`, `accepted, queued`, `playback started` and `playback completed`. At a stable rate the isolated cue writes 35,280 samples per channel at 44.1 kHz or 38,400 at 48 kHz. Check `peak` and `err`. Suppressed or cancelled events identify the reason. Clock and write errors include the error code. If an edge is silent, capture its lines and `audioinfo`, then try `test connect` and `test disconnect` to isolate the output path.
3. Play music, disconnect during playback and reconnect. Repeat with sounds Off and VOL 0. Change to FM deliberately and verify no exit chime.
4. Test Next, Previous, encoder turns, rapid skips, phone skips and automatic advance. Check old rows remain until handoff, scrolling restarts, progress belongs to the new song, and missing metadata falls back cleanly. Pause on the radio and on the phone. Interrupt playback with a call, then repeat while paused. Verify no link chimes unless the connection actually ends, no false elapsed time and no automatic transport commands from the radio.

## Files changed

- Bluetooth state and audio lifecycle — `src/apps/BtSession.h`, `src/apps/BtEvents.h`, `src/apps/BtOutput.h`, `src/apps/BtCuePlayer.h`
- Controls and display integration — `src/core/Playback.h`, `src/core/Menus.h`, `src/PlayerUI.h`
- Preview — `preview/desktop.cpp`, `preview/template.html`, `preview/LCD_v1.0.html`
- Checks — `tools/bt_output_checks.cpp`, `tools/radio_checks.cpp`, `tools/preview_checks.cjs`
- Report — `Issue-05.2-report.md`
