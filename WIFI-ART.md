# Radio v1.0 • Player screens

Bluetooth වල vinyl record එක සහ Wi-Fi වල radio එක ස්ථිරයි. Animation settings සහ preview GIF importer ඉවත් කරලා තියෙනවා. කලින් තිබුණු src/ui/Animations.h සහ src/ui/CustomGif.h files මේ build එක භාවිත කරන්නේ නැහැ. පරණ custom GIF එකක් තියෙනවා නම් backup කරගන්න.

## Phone setup

Menu → WiFi settings → Connect new WiFi. Camera එකෙන් QR එක scan කරලා Join ඔබන්න. Encoder එක කරකවලා QR size වෙනස් කරන්න. Manual SSID එක Audio-Setup (LCD font එක uppercase). Key එක <setup password from the device QR code>. Phone එකේ internet නැහැ කියලා ආවත් hotspot එකේම ඉන්න. Page එක ඇරුණේ නැත්නම් http://192.168.4.1 විවෘත කරන්න. Home Wi-Fi details ඇතුළු කරලා Save and connect දෙන්න. සාර්ථකව save කළාම phone එකෙන් දුන්න network එකට මුල් තැන ලැබෙනවා. Reset WiFi කළොත් ඒක මැකෙනවා. එවිට include/secrets.h වල network එක තිබුණොත් ඒක භාවිත වෙනවා.

Setup key එක code එකෙත් HTML එකෙත් තියෙන නිසා setup එක විශ්වාසදායක තැනක කරන්න. ගෙදර Wi-Fi password එක setup key එකට දාන්න එපා. Key එක වෙනස් කරන්න අවශ්‍ය නම් පමණක් python -m pip install qrcode සහ python preview/setup_qr.py MYCODE826 දෙන්න. MYCODE826 වෙනුවට uppercase English letters සහ digits 8–12ක් යොදන්න. Preview එක rebuild කරලා firmware එකත් නැවත upload කරන්න.

The setup QR code contains the shared access point password. Anyone with the preview or source can read it. Regenerating the QR header requires the Python package `qrcode`.
