"""Build only the desktop player and render its 128x64 buffers locally."""
from pathlib import Path
import os, subprocess as sp, shutil, webbrowser, json, sys
from concurrent.futures import ThreadPoolExecutor
here=Path(__file__).resolve().parent
root=here.parent
lib=root/'.pio/libdeps/radio/U8g2/src'
out=here/'build'
out.mkdir(exist_ok=True)
if not (lib/'clib/u8g2.h').exists():
    sys.exit('Run PlatformIO Build first to install U8g2.')
if not all(shutil.which(t) for t in ('gcc','g++')):
    sys.exit('Install a desktop GCC toolchain (MinGW-w64 on Windows) and add its bin folder to PATH.')
os.chdir(out)
def compile_file(f):
    obj=Path(f.stem+'.o')
    if not obj.exists() or f.stat().st_mtime>obj.stat().st_mtime:
        sp.run(['gcc','-Os','-ffunction-sections','-fdata-sections','-c',str(f),'-o',str(obj)],check=True)
    return str(obj)
with ThreadPoolExecutor(4) as pool:
    objects=list(pool.map(compile_file,sorted((lib/'clib').glob('*.c'))))
exe=out/'lcd.exe'
sp.run(['g++','-std=c++17','-I',str(lib),str(here/'desktop.cpp'),*objects,'-Wl,--gc-sections','-o',str(exe)],check=True)
frames=sp.check_output([str(exe)],text=True).splitlines()
assert len(frames)==48 and all(len(bytes.fromhex(x))==1024 for x in frames)
page=here/'LCD_v1.0.html'
page.write_text((here/'template.html').read_text(encoding='utf8').replace('FRAME_DATA',json.dumps(frames)),encoding='utf8')
print(page)
if '--no-open' not in sys.argv: webbrowser.open(page.as_uri())
