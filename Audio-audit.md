# Audio audit and bench checks

The comparison baseline was 14fc45b, the newest Git commit before the uncommitted cue work. Its hardware performance was not independently measured. Existing local work was retained. No installed library, display, FM control or hardware pin was changed.

## Confirmed findings

- Both revisions round the 0?15 setting to 0?127 for Bluetooth and 0?21 for Internet Radio. ESP32-A2DP 1.8.7 applies one default exponential volume stage after the raw EQ callback. At 127 the library limits its factor to 4095/4096 (0.99976). The radio library uses the square of volume divided by 21, giving 1.0 at 21. The installed Audio.cpp identifies itself as 3.0.12e even though PlatformIO lists 2.0.0. The generated RadioAudio.cpp retains its gain code.
- The Bluetooth EQ matches 14fc45b. Its preamp reduction in dB equals the sum of the positive band gains. Internet Radio uses the largest positive band gain. Flat has zero preamp reduction on both paths. For example, Bass Boost applies 7 dB and 6 dB of preamp reduction respectively before the frequency-dependent boosts. There is no permanent cue mixing attenuation or additional shared PCM multiplier. Both digital outputs use 16-bit stereo I2S. Visualizer compensation only affects displayed levels.
- The phone can set exact AVRCP volume. Its value is rounded to the nearest UI step, so 123 through 127 can all display as 15. Local VOL 15 requests 127. The main loop now ignores an obsolete queued remote value after a newer local change. This race was possible in code, but its occurrence on the device is unconfirmed.
- The supplied and embedded headers match. Each array is 12,800 signed 16-bit mono samples at 16,000 Hz, lasting 800 ms. Each reference WAV payload occurs exactly once in the final firmware binary. Only the header is used for playback.
- The previous cue stage divided samples by three and capped both peaks at 3,000. At VOL 15 and 100% trim the new stage preserves the supplied peaks, with short ramps and interpolation. Only the cue contribution is reduced near full-scale music. This accounts for a low cue level. It does not establish why a particular device was completely silent.
- The default legacy write wrapper replaces the returned byte count with the requested size even on failure. The sole Bluetooth output worker now uses the installed legacy driver directly for checked writes and rate changes. The library still installs the driver. The worker stays available through idle and disconnect. Manual tests have an independent cue token, so testing a disconnect leaves queued music and the actual link intact. Callbacks never wait for audio or print diagnostics.

## Verification

PlatformIO radio build passed with 75,832 bytes static RAM and 2,187,201 bytes flash. The library emitted the existing optional AudioTools warning. Host checks passed in tools/radio_checks.cpp and tools/bt_output_checks.cpp. The latter runs the production worker with simulated queues and driver calls. It exercised idle playback, suppression, music passthrough and an injected write failure.

| Output Hz | Samples per channel | Connect peak | Disconnect peak |
| ---: | ---: | ---: | ---: |
| 16,000 | 12,800 | 10,500 | 9,000 |
| 32,000 | 25,600 | 10,500 | 9,000 |
| 44,100 | 35,280 | 10,500 | 8,979 |
| 48,000 | 38,400 | 10,500 | 9,000 |

These measurements use isolated simulated output at VOL 15, 100% trim. The slight 44.1 kHz difference comes from interpolation. The reported hardware peak during overlapping music includes the music. Driver acceptance alone cannot verify speaker output.

## Serial checks at 115200 baud

1. Select Bluetooth and start at a comfortable volume. With no phone streaming, run `audioinfo`, then `test connect` and `test disconnect` individually. Allow each cue to complete. Both use the production output worker. Check requested, queued, started and completed messages, samples per channel, peak and error code. Zero volume, mute, sounds Off, zero trim or unavailable output suppress playback. The saved btSounds preference defaults to On.
2. Use `cuegain 50` to halve cue amplitude or `cuegain 100` to restore it. This affects only cues and resets to 100% on reboot. Verify real link events before and after starting music, including a disconnect while idle. Confirm no queue overruns or lost diagnostic messages.
3. For a controlled music comparison, note the current EQ first. Use the same source and Flat EQ, then compare `audioinfo` before and during playback. Each read clears the peak meters. Bluetooth input is before EQ and volume. Bluetooth music is after both and before cue mixing. Radio music is after the decoder's filters and gain. Music gain reports the volume factor times preamp, excluding frequency-dependent filtering. Internet Radio values reflect the latest worker snapshot. Compare actual to target at VOL 15 only when comfortable. Restore the previous EQ after testing.
4. If Bluetooth input is low, check source normalization and phone volume. If both digital paths have strong peaks and expected gains but remain quiet, check the common amplifier and supply on the bench. These are possibilities. The running device's saved preferences, measured clocks, analog loudness and complete silence remain unverified. No firmware was uploaded.
