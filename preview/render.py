"""Build the browser LCD from C++ and optionally watch it on localhost."""
import base64, json, re, subprocess, sys, threading, time, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / 'build'
PAGE = HERE / 'LCD_v1.0.html'
STATIONS = ROOT / 'src/apps/Stations.h'
STATUS = dict(version=0, error='')

def build():
    OUT.mkdir(exist_ok=True)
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
    temp = OUT / 'page.tmp'
    temp.write_text(html, encoding='utf8')
    temp.replace(PAGE)
    STATUS.update(version=time.time_ns()//1000000, error='')
    print('Built',PAGE,flush=True)

def changed():
    files = [HERE/'template.html', HERE/'desktop.cpp', STATIONS, *sorted((ROOT/'src/ui').glob('*.h'))]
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
