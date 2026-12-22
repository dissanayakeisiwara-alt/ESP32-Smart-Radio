# ESP32 Smart Radio v1.0

The previous v9.3 firmware is now v1.0. Pins, boot source, presets, audio routing and Wi-Fi behavior are unchanged. The newer animated HTML mockup is a separate design.

## First build

1. Extract this folder. In VS Code install PlatformIO IDE, then open the folder containing platformio.ini. Wait for the first dependency download.
2. Copy include/secrets.example.h to include/secrets.h and edit only the copy. Set WIFI_SSID and WIFI_PASS there. Leave both blank to use saved network settings or phone setup. A configured SSID overrides the phone settings. Never publish a firmware binary containing your credentials.
3. Use PlatformIO Build. This should work without a board. The target is the classic ESP32 Dev Module with 4 MB flash and Huge APP partitions.
4. Open preview/LCD_v1.0.html locally to inspect the included player snapshots. See below to regenerate after edits.
5. Close any other serial monitor, connect the ESP32 with a USB data cable and use PlatformIO Upload. Open Monitor at 115200 and press EN to see Radio v1.0. Select Internet Radio to test Wi-Fi. Check FM, Bluetooth, buttons and volume before marking the release tested.

## Understand the code

- src/main.cpp contains setup(), loop(), inputs, radio sources, clock and station list. Find RADIO_VERSION for future releases.
- src/PlayerUI.h contains the same player drawing functions used by the firmware and the desktop preview. It is included after the global state it uses. Edit drawFM(), drawStatusBar() or drawPlayer() here.
- preview/desktop.cpp supplies sample values in place of a physical radio. It uses the U8g2 ST7920 framebuffer. Only the three player screens are included. Timing, buttons and playback require board tests.
- preview/template.html controls the browser frame and colors. Changing this template does not change the hardware.

## Regenerate after a UI edit

Install Python 3.9+ and desktop GCC with g++ (MinGW-w64 on Windows). Make sure python, gcc and g++ are on PATH, then restart VS Code. PlatformIO's ESP32 cross-compiler is separate. Run PlatformIO Build once to install U8g2.

In VS Code choose Terminal > Run Task > Radio: Preview LCD, or run:

    python preview/render.py

The first run compiles U8g2, later runs reuse cached objects. The script rebuilds the sample frames and opens preview/LCD_v1.0.html in your browser. Reload if already open. If you add new hardware inputs to PlayerUI.h, add their sample values to desktop.cpp too.

Try moving the FM station name baseline from 46 to 45 in drawFM(). Regenerate and compare the screen before uploading. Restore 46 if preferred.

## GitHub Desktop

Create an empty repository named ESP32-Smart-Radio. Copy the contents of this folder into it, including .gitignore. Check that include/secrets.h and .pio do not appear in Changes. Commit with the summary Radio v1.0 baseline. Tag that commit v1.0 in History. Publish privately if desired. Use a separate branch for UI experiments.

The firmware was cross-compiled and linked against Arduino-ESP32 2.0.17 with the library versions in platformio.ini. The PlatformIO download/build workflow and Windows host have not been tested. Preview generation was checked with Linux GCC. Hardware validation is pending.
