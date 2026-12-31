"""Build a single-owner variant of the pinned ESP32-audioI2S 3.0.12.

Only the generated translation unit under BUILD_DIR changes. Refuse unknown
upstream layouts rather than silently reintroducing a second decoder task.
"""
from pathlib import Path

Import("env")


def single_owner(build, node):
    source = Path(node.srcnode().get_abspath())
    if source.parent.parent.name != "ESP32-audioI2S":
        return node
    code = source.read_text(encoding="utf-8")

    def replace(old, new, count=1):
        nonlocal code
        if code.count(old) != count:
            raise RuntimeError("Check ESP32-audioI2S 3.0.12 integration: " + old)
        code = code.replace(old, new)

    replace("    startAudioTask();", "    // The radio worker drives decoding.")
    replace("void Audio::loop() {", """void radioSingleOwnerBuild() {}
void Audio::loop() {
    if (radioCancelled()) return;
    performAudioTask();
    if (radioCancelled()) return;""")
    replace('#include "Audio.h"', '''#include "Audio.h"
extern bool radioCancelled();
extern bool radioConnect(WiFiClient&, WiFiClientSecure&, bool,
                         const char*, uint16_t, uint16_t);''')
    # Arduino-ESP32 2.x setTimeout takes seconds. Do not pass milliseconds.
    replace("_client->setTimeout(m_f_ssl ? m_timeout_ms_ssl : m_timeout_ms);", "")
    replace("_client->connect(hostwoext, port)",
            "radioConnect(client, clientsecure, m_f_ssl, hostwoext, port, "
            "m_f_ssl ? m_timeout_ms_ssl : m_timeout_ms)", 2)
    # Preserve playlist/redirect handling. Transport failures use worker backoff.
    replace("if(m_f_timeout) connecttohost(m_lastHost);",
            "if(m_f_timeout) stopSong();", 2)
    replace('AUDIO_INFO("Stream lost -> try new connection");\n                connecttohost(m_lastHost);',
            "stopSong();")
    replace("while(true) { // inner while\n            uint16_t pos = 0;",
            """while(true) { // inner while
            if (radioCancelled()) goto exit;
            if (!_client->available()) vTaskDelay(1);
            uint16_t pos = 0;""")
    replace("while(_client->available()) { // super inner while :-))",
            """while(_client->available()) {
                if (radioCancelled() || millis()-ctime > timeout) goto exit;""")
    replace("while(_client->available()) {\n            uint8_t b = _client->read();",
            """while(_client->available()) {
            if (radioCancelled() || millis()-ctime > timeout) goto exit;
            uint8_t b = _client->read();""")
    replace("if(b < 0) continue; // -1 no data available",
            "if(b < 0) { if(radioCancelled()) return 0; vTaskDelay(1); continue; }")
    replace("while(_client->available()) _client->read();",
            """for (unsigned n=0; !radioCancelled() && _client->available(); ++n) {
                _client->read();
                if ((n & 255) == 255) vTaskDelay(1);
            }""", 3)

    out = Path(build.subst("$BUILD_DIR")) / "RadioAudio.cpp"
    out.parent.mkdir(parents=True, exist_ok=True)
    if not out.exists() or out.read_text(encoding="utf-8") != code:
        out.write_text(code, encoding="utf-8")
    return build.File(str(out))


env.AddBuildMiddleware(single_owner, "*Audio.cpp")
