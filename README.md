# ESP32 Smart Radio v1.0 · Live LCD

The v9.3-derived firmware keeps the existing source switching, pin assignments, station list and controls. Open **START-HERE.md** in VS Code for Sinhala steps. Use Ctrl+Shift+V to view formatted Markdown.

## Find the right file

| If you want to change… | Edit |
|---|---|
| Board boot and loop scheduling | src/main.cpp |
| Pins, device names, audio buffer and press timing | src/Config.h |
| Your own Wi-Fi network | include/secrets.h, copied locally from secrets.example.h |
| Frequency steps, seek, Si4703 and RDS | src/apps/FM.h |
| Stream connection, playback and ICY metadata | src/apps/InternetRadio.h |
| Names and stream URLs | src/apps/Stations.h |
| A2DP, AVRCP metadata, EQ filters and FFT | src/apps/Bluetooth.h |
| Data sent to the LCD, including stream title splitting | src/PlayerUI.h |
| BT and Wi-Fi heading and metadata | src/ui/PlayerText.h |
| Player header and volume | src/ui/Header.h |
| FM layout / fallback labels | src/ui/FMPlayer.h and src/ui/Presets.h |
| Internet radio with and without metadata | src/ui/WiFiPlayer.h |
| Bluetooth track, artist, elapsed time | src/ui/BluetoothPlayer.h |
| Player drawing dispatch and source list | src/ui/Player.h |
| Pixel primitives, scrolling, bars and fonts | src/ui/Canvas.h and src/ui/Font.h |
| Button debounce, encoder and backlight | src/core/Controls.h |
| Menu actions and settings screens | src/core/Menus.h |
| Potentiometer, output levels, source switching | src/core/Playback.h |
| NTP and offline clock | src/core/Clock.h |
| Wi-Fi priority and setup AP | src/core/Network.h and src/core/Portal.h |
| Shared variables and EQ presets | src/core/State.h |
| Serial help and diagnostics | src/core/SerialCommands.h |
| Browser controls, themes and mock inputs | preview/template.html |
| WebAssembly adapter | preview/desktop.cpp |
| Compiler, station name extraction and local watcher | preview/render.py |

The firmware has one Arduino translation unit. The feature headers under apps and core are included once by main.cpp in dependency order. They still share state. Do not compile them again as standalone .cpp files. Source changes still reboot the ESP32 to manage Bluetooth and Wi-Fi memory. No RTOS or separate app installation is required.

## How the two builds meet

On ESP32, PlayerUI.h reads hardware and fills lcd::State. On the computer, desktop.cpp fills that same structure from sample data. Both call lcd::player(), which draws a 1,024-byte monochrome frame using the reference HTML font and icons ported to C++. On hardware that frame is U8g2's ST7920 full buffer in R0 orientation. The browser reads the same bit layout from WebAssembly and paints it with a chosen palette. Header and source-list drawing are shared. The simulator menu intentionally contains only player, source choices, clock and back. Settings, EQ, Wi-Fi setup, hardware input timing, real audio and reception require testing on the board.

**Data differences** • Wi-Fi does no audio FFT. Wi-Fi animations are timer driven. See WIFI-ART.md. With an ICY title of the form Artist - Title, the two fields are shown separately. A missing title uses the station fallback. The Bluetooth renderer draws one solid column per audio band (16 total). FM audio remains analog, so the 16 FM columns show paired signal history samples. The simulator uses sample values. The battery outline is a placeholder. PRESET 04 for 98.5 MHz is an editable example label, not a stored tuner favorite. The pixel font uses uppercase ASCII. The simulated clock and demo station names are illustrative.

## Version and test notes

Keep the original v1.0 tag on its original commit if you already created it. Use a branch such as feature/live-lcd for this update. Before committing run git status --short and git diff --stat. Review changes in GitHub Desktop. Do not include passwords, .pio, preview/build or firmware binaries. The generated HTML is portable and contains station names, sample inputs and the compiled display layout. The setup key is visible in the preview. Keep home credentials in secrets.h.

Tested here with ESP32 Arduino core 2.0.17 and Xtensa GCC 8.4.0 using the core build flags and library versions from platformio.ini. The application compiled and linked. Local Chromium tests covered offline mode, simulated controls, small viewport and live rebuilding on edit. PlatformIO installation on Windows, upload, physical LCD orientation, memory headroom and audio require a bench check.

Bench checklist after PlatformIO Build and Upload, serial monitor 115200

- Check Radio v1.0 at boot and use help, status or heap for diagnostics.
- Check 0, 9, 10 and 15 volume, encoder direction, short select, Menu and long press.
- Try strong and weak FM stations. Check tuning, ST and RDS changes.
- Try a stream without metadata and another with a title. Check reconnect and stable sound.
- Pair Bluetooth, play a song and check pause, skip, track text and bars.
- Check standby, source changes, saved station and clock with Wi-Fi unavailable.
