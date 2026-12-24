# Radio v1.0 • VS Code එකෙන් පටන් ගමු

## 1. දැනටමත් තියෙන GitHub project එක update කරන විදිහ

1. VS Code එකේ ESP32-Smart-Radio folder එක open කරලා Terminal → New Terminal යන්න.
2. `git status --short` ගහන්න. ඔයා කරපු වෙනස්කම් තියෙනවා නම් ඒවා වෙනම backup කරගන්න හෝ review කරලා commit කරන්න. `secrets.h` හෝ Wi-Fi password එක commit කරන්න එපා.
3. `git switch -c feature/live-lcd` ගහන්න. පරණ main branch එක තියාගෙන අලුත් වැඩේ වෙනම කරන්න පුළුවන්.
4. ZIP එක Downloads වගේ වෙන තැනකට extract කරන්න. ඇතුළේ ESP32-Smart-Radio folder එක open කරන්න.
5. ඒකේ **src**, **preview**, **.vscode** folders තුන සහ **README.md**, **START-HERE.md** files දෙක copy කරලා ඔයාගේ project එකේ platformio.ini තියෙන තැනට paste කරන්න. Windows අහනකොට folders merge කරලා මේ update එකට අදාළ files replace කරන්න. ඔයා කලින් වෙනස් කරපු files තියෙනවා නම් VS Code එකේ Compare Selected වලින් වෙනස බලලා ඒ edits තියාගන්න.
6. දැනට තියෙන .git, .gitattributes, include/secrets.h, platformio.ini සහ .gitignore එහෙමම තියාගන්න. ZIP එකේ අමතර outer folder එක project එක ඇතුළට copy කරන්න එපා. අලුතින් පටන් ගන්නවා නම් ZIP එකේ සම්පූර්ණ folder එක VS Code එකෙන් open කරන්න.
7. Ctrl+Shift+P → Developer: Reload Window. තමන්ගේ project එක review කරලා ඒ folder එකට විතරක් Trust දෙන්න.

## 2. දැන්ම screen එක බලමු

Explorer එකෙන් preview/LCD_v1.0.html file එක double-click කරලා Chrome හෝ Edge එකෙන් open කරන්න. Windows වලින් HTML file එකටම යන්න VS Code එකේ right-click → Reveal in File Explorer භාවිත කරන්න. මේ standalone එකට Python, internet හෝ ESP32 ඕනෙ නැහැ. FM, Wi-Fi, Bluetooth මාරු කරලා බලන්න. Compare player layouts යටතේ screens හයක් තියෙනවා.

## 3. Save කළාම browser එක refresh වෙන්න

Windows x64 එකේ Python 3.11 හෝ 3.12 සහ pip තියෙනවා නම් VS Code → Terminal → Run Task යටතේ පහත tasks දෙක තෝරන්න.

1. **Radio: Install preview compiler** එක වරක් run කරන්න. Internet අවශ්‍යයි. මේක Zig 0.13.0 compiler එක Python package එකකින් install කරනවා.
2. **Radio: Live LCD** run කරන්න. මේක localhost address එකක් browser එකෙන් open කරනවා. Terminal එක විවෘතව තියාගන්න. Browser එක open වුණේ නැත්නම් terminal එකේ http://127.0.0.1 සහිත link එක click කරන්න.
3. Browser එකේ උඩ Live preview තියෙන්න ඕනේ. Standalone පෙන්වන tab එක auto-refresh වෙන්නේ නැහැ. අවසන් කරන්න terminal එකේ Ctrl+C ගහන්න.

PowerShell එකෙන් කරනවා නම් project root එකේ මේ commands දෙක පිළිවෙළට දෙන්න.

```powershell
python -m pip install ziglang==0.13.0
python preview/render.py --watch
```

python හඳුනාගන්නේ නැති නම් py -3 භාවිත කරන්න. ඒකත් නැත්නම් Python install කරලා VS Code restart කරන්න. කලින් preview එකට කියපු MinGW/GCC මේ update එකේ preview එකට අවශ්‍ය නැහැ.

## 4. පළමු edit එක

Browser එකෙන් Wi-Fi තෝරන්න. VS Code එකේ src/ui/WiFiPlayer.h open කරලා Ctrl+F වලින් මේ line එක හොයන්න.

```cpp
playerLine(c,s.name,14,s.ms,true);
```

14 කියන්නේ y position එක. true කියන්නේ bold heading එක. 14 වෙනුවට 15 දාලා Ctrl+S ගහන්න. නම pixel එකක් පහළට යනවා. Ctrl+Z සහ Ctrl+S දී මුල් තැනට ගන්න. BT සහ Wi-Fi screens දෙකේම font code එක src/ui/PlayerText.h එකේ තියෙනවා.

src/ui/ ඇතුළේ .h files, src/apps/Stations.h, preview/desktop.cpp සහ preview/template.html වෙනස් කළාම rebuild වෙනවා. Compile error එකක් ආවොත් terminal එකේ පළමු error එක බලන්න. වැරැද්ද හදලා save කළාම ආපහු build වෙනවා. LCD_v1.0.html හදන්නේ script එකෙන් නිසා ඒක අතින් edit කරන්න එපා. src/main.cpp හා hardware files වෙනස් කළාම board එකට Build / Upload කරන්න ඕනේ.

## 5. ESP32 එකට දාමු

1. include/secrets.h නැත්නම් විතරක් include/secrets.example.h එක copy කරලා copy එක secrets.h ලෙස නම් කරන්න. ඒකේ WIFI_SSID සහ WIFI_PASS දාන්න. SSID හිස් නම් කලින් save කළ network එක හෝ phone setup එක භාවිත වෙනවා.
2. `git check-ignore include/secrets.h` ගහලා file path එක ආපහු පෙන්වනවාද බලන්න. `git ls-files include/secrets.h` එකෙන් output එකක් එන්න හොඳ නැහැ.
3. PlatformIO → Project Tasks → radio → General → Build. මේකට board එක අවශ්‍ය නැහැ. SUCCESS ආවට පස්සේ USB data cable එකෙන් ESP32 එක connect කරලා Upload තෝරන්න. Monitor එක 115200.
4. GitHub Desktop → Changes බලලා වෙනස්කම් review කරන්න. Summary එකට `Split radio features and add shared live LCD preview` දාලා branch එකට commit කරන්න. පරණ tag එක වෙනස් කරන්න අවශ්‍ය නැහැ.

මොන file එකේ මොනවාද තියෙන්නේ කියලා බලන්න README.md එකේ table එක බලන්න.
