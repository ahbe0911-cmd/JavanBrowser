"""Exercise a throttled loopback attachment in a throwaway copy of the Windows app."""
import ctypes as ct
from ctypes import wintypes as win
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import pathlib
import shutil
import subprocess
import tempfile
import threading
import time
import uuid

name = "javan-test-" + uuid.uuid4().hex + ".txt"
class Stream(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != "/" + name:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Content-Disposition", f'attachment; filename="{name}"')
        self.send_header("Content-Length", str(4096 * 8192))
        self.end_headers()
        try:
            for _ in range(4096):
                self.wfile.write(b"A" * 8192)
                time.sleep(0.025)
        except OSError:
            pass

user = ct.WinDLL("user32")
window_callback = ct.WINFUNCTYPE(win.BOOL, win.HWND, win.LPARAM)
user.EnumWindows.argtypes = [window_callback, win.LPARAM]
user.GetWindowThreadProcessId.argtypes = [win.HWND, ct.POINTER(win.DWORD)]
user.GetWindowTextW.argtypes = [win.HWND, win.LPWSTR, ct.c_int]
user.GetClassNameW.argtypes = [win.HWND, win.LPWSTR, ct.c_int]
user.PostMessageW.argtypes = [win.HWND, win.UINT, win.WPARAM, win.LPARAM]
user.GetDlgItem.argtypes = [win.HWND, ct.c_int]
user.GetDlgItem.restype = win.HWND
status = set()
@window_callback
def inspect(hwnd, pid):
    owner = win.DWORD()
    user.GetWindowThreadProcessId(hwnd, ct.byref(owner))
    if owner.value != pid:
        return True
    title, kind = ct.create_unicode_buffer(512), ct.create_unicode_buffer(128)
    user.GetWindowTextW(hwnd, title, 512)
    user.GetClassNameW(hwnd, kind, 128)
    if title.value and title.value not in status:
        print(title.value, flush=True)
        status.add(title.value)
    # Incognito can request a save location. Only accept the test process's Save As dialog.
    if kind.value == "#32770" and title.value == "Save As":
        button = user.GetDlgItem(hwnd, 1)
        if button:
            user.PostMessageW(button, 0x00F5, 0, 0)
    return True

script = """
let phase = 0, before = 0;
const paintOriginal = window.renderDownloads;
window.renderDownloads = raw => {
  paintOriginal(raw);
  const row = JSON.parse(raw)[0];
  if (!phase) {
    phase = 1;
    document.title = 'DL-READY';
    location.assign('LOOPBACK_URL');
    return;
  }
  if (!row) {
    if (phase === 5) document.title = 'DL-PASSED';
    return;
  }
  if (phase === 1 && row.state === 'running' && row.bytes > 0 && row.speed > 0 && row.percent > 0) {
    document.title = 'DL-RECEIVING';
    phase = 2;
    document.querySelector('[data-action=pause]').click();
  } else if (phase === 2 && row.state === 'paused') {
    document.title = 'DL-PAUSED';
    phase = 3;
    before = row.bytes;
    document.querySelector('[data-action=resume]').click();
  } else if (phase === 3 && row.state === 'running' && row.bytes > before) {
    document.title = 'DL-RESUMED';
    phase = 4;
    window.confirm = () => true;
    document.querySelector('[data-action=cancel]').click();
  } else if (phase === 4 && row.state === 'canceled') {
    document.title = 'DL-CANCELED';
    phase = 5;
    document.querySelector('#clear').click();
  }
};
refresh();
"""
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as temp, ThreadingHTTPServer(("127.0.0.1", 0), Stream) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    app = shutil.copytree("dist/JavanBrowser", pathlib.Path(temp) / "app")
    page = app / "ui/dashboard"
    with (page / "index.html").open("a", encoding="utf8") as index:
        index.write('<script>if(!location.search)location.replace("downloads.html")</script>')
    with (page / "downloads.js").open("a", encoding="utf8") as js:
        js.write(script.replace("LOOPBACK_URL", f"http://127.0.0.1:{server.server_port}/{name}"))
    proc = subprocess.Popen([str(app / "JavanBrowser.exe")], cwd=app)
    try:
        for _ in range(240):
            if proc.poll() is not None:
                raise RuntimeError("Browser closed unexpectedly")
            user.EnumWindows(inspect, proc.pid)
            if any("DL-PASSED" in title for title in status):
                print("Verified progress, speed, pause, resume, cancellation and clear")
                break
            time.sleep(0.25)
        else:
            raise RuntimeError("Download lifecycle test timed out")
    finally:
        if proc.poll() is None:
            subprocess.run(["taskkill.exe", "/PID", str(proc.pid), "/T", "/F"], check=False)
        server.shutdown()
