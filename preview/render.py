"""Build the browser LCD from C++ and optionally watch it on localhost."""
import ast, base64, json, re, subprocess, sys, threading, time, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / 'build'
PAGE = HERE / 'LCD_v1.0.html'
STATIONS = ROOT / 'src/apps/Stations.h'
CONFIG = ROOT / 'src/Config.h'
STATUS = dict(version=0, error='')

def profonts():
    """Export the native U8g2 ASCII rows and verify every cell's bearings."""
    path = ROOT / '.pio/libdeps/radio/U8g2/src/clib/u8g2_fonts.c'
    if not path.exists():
        raise RuntimeError('Build firmware first to install U8g2.')
    source = path.read_text(encoding='latin1')
    tables = []
    for size, variant in [(10,'mf'), (12,'mr'), (15,'mr'), (22,'mn'), (29,'mn')]:
        name = f'u8g2_font_profont{size}_{variant}'
        block = source.split('const uint8_t '+name+'[', 1)[1].split('";', 1)[0]+'"'
        data = b''.join(ast.literal_eval('b'+s) for s in re.findall(r'^\s*(".*")',block,re.M))
        pos, rows = 23, []
        for ch in ([32]+list(range(42,59)) if variant=='mn' else range(32,127)):
            if data[pos]!=ch:
                raise ValueError(name+' unexpected character order')
            bits = int.from_bytes(data[pos+2:pos+data[pos+1]],'little')
            pos += data[pos+1]
            def take(n):
                nonlocal bits
                value = bits & ((1<<n)-1)
                bits >>= n
                return value
            w,h,x,y,advance = [take(n)-(1<<(n-1) if i>=2 else 0)
                               for i,n in enumerate(data[4:9])]
            if (w,h,x,y,advance)!=(data[9],data[10],0,data[12]-256,data[9]):
                raise ValueError(name+' unexpected glyph metrics')
            pixels = []
            while len(pixels)<w*h:
                run = [0]*take(data[2])+[1]*take(data[3])
                if not run:
                    raise ValueError(name+' empty run')
                pixels.extend(run)
                while take(1):
                    pixels.extend(run)
            rows.extend(sum(pixels[i+j]<<j for j in range(w)) for i in range(0,w*h,w))
        dtype = 'unsigned char' if w<=8 else 'unsigned short'
        tables.append(f'static const {dtype} prof{size}[]={{'+','.join(map(str,rows))+'};')
        tables.append(f'constexpr int advance{size}={advance}, rows{size}={h}, ascent{size}={h+y};')
    (OUT/'profont.h').write_text('\n'.join(tables)+'\n')

def build():
    OUT.mkdir(exist_ok=True)
    profonts()
    def zig(*args):
        subprocess.run([sys.executable, '-m', 'ziglang', *args], cwd=HERE, check=True)
    zig('c++', '-target', 'wasm32-freestanding', '-std=c++11', '-Oz', '-fno-exceptions',
        '-fno-rtti', '-fno-builtin', '-nostdlib', '-c', 'desktop.cpp', '-o', 'build/radio.o')
    zig('wasm-ld', '--no-entry', '--export=paint', '--export=dataPtr', '--export=fieldPtr',
        '--export-memory', 'build/radio.o', '-o', 'build/lcd.wasm')
    names = re.findall(r'\{\s*"([^"]+)"\s*,', STATIONS.read_text(encoding='utf8'))
    if not names:
        raise ValueError('No station names in Stations.h')
    wasm = base64.b64encode((OUT / 'lcd.wasm').read_bytes()).decode()
    html = (HERE / 'template.html').read_text(encoding='utf8')
    html = html.replace('@@WASM@@', wasm).replace('@@NAMES@@', json.dumps(names).replace('<',r'\u003c'))
    # Extract only the advertised name. Never embed the rest of Config.h.
    name = re.search(r'^\s*#define\s+BT_NAME\s+("(?:[^"\\]|\\.)*")', CONFIG.read_text(encoding='utf8'), re.M)
    if not name:
        raise ValueError('Missing BT_NAME string in Config.h')
    html = html.replace('@@BT_NAME@@', json.dumps(json.loads(name[1])).replace('<', r'\u003c'))
    temp = OUT / 'page.tmp'
    temp.write_text(html, encoding='utf8')
    temp.replace(PAGE)
    STATUS.update(version=time.time_ns()//1000000, error='')
    print('Built',PAGE,flush=True)

def changed():
    files = [HERE/'template.html', HERE/'desktop.cpp', CONFIG, STATIONS, *sorted((ROOT/'src/ui').glob('*.h'))]
    return [(str(p),p.stat().st_mtime_ns if p.exists() else 0) for p in files]

def watch():
    last=changed()
    while True:
        time.sleep(.45)
        snap=changed()
        if last==snap: continue
        last=snap
        time.sleep(.15)
        try: build()
        except Exception as exc:
            STATUS['error']='Build failed. See VS Code Terminal. Save again after fixing.'
            print(exc,flush=True)

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path=='/':
            body,kind=PAGE.read_bytes(),'text/html; charset=utf-8'
        elif self.path=='/status':
            body,kind=json.dumps(STATUS).encode(),'application/json'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type',kind)
        self.send_header('Cache-Control','no-store')
        self.send_header('Content-Length',str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    def log_message(self,*args): pass

if __name__=='__main__':
    build()
    if '--watch' in sys.argv:
        with ThreadingHTTPServer(('127.0.0.1',0),Handler) as server:
            url='http://127.0.0.1:%s/'%server.server_port
            print('Live preview',url,'  Ctrl+C to stop',flush=True)
            threading.Thread(target=watch,daemon=True).start()
            if '--no-open' not in sys.argv: webbrowser.open(url)
            try: server.serve_forever()
            except KeyboardInterrupt: pass
    elif '--no-open' not in sys.argv: webbrowser.open(PAGE.as_uri())
