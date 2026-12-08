# SPDX-License-Identifier: GPL-3.0-or-later
import itertools
import json
import os
import socket
import subprocess
import sys
import time
import urllib.request
from pathlib import Path
from websocket import WebSocketTimeoutException, create_connection

app, archive = sys.argv[1:]
state = Path(os.environ["XDG_CONFIG_HOME"])
settings = state / "ZimShelf" / "ZimShelf.conf"
with socket.socket() as listener:
    listener.bind(("127.0.0.1", 0))
    debug_port = listener.getsockname()[1]
settings.parent.mkdir(parents=True, exist_ok=True)
settings.write_text("[reader]\nfontSize=21\nlineSpacing=185\ndark=true\n")
runtime = state / "runtime"
runtime.mkdir(mode=0o700)
env = dict(os.environ, LANG="C.UTF-8", XDG_RUNTIME_DIR=str(runtime), QT_QPA_PLATFORM="xcb",
           QTWEBENGINE_DISABLE_SANDBOX="1", QTWEBENGINE_REMOTE_DEBUGGING=str(debug_port),
           QTWEBENGINE_CHROMIUM_FLAGS="--disable-dev-shm-usage --disable-gpu",
           LIBGL_ALWAYS_SOFTWARE="1", LP_NUM_THREADS="2")
proc = ws = wid = None
sequence = itertools.count(1)

def wait_for(check, name, timeout=30):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            if result := check():
                return result
        except (OSError, ValueError, KeyError, StopIteration, IndexError, subprocess.CalledProcessError,
                WebSocketTimeoutException):
            pass
        time.sleep(.1)
    raise AssertionError(name)

def cdp(method, **params):
    msgid = next(sequence)
    ws.send(json.dumps(dict(id=msgid, method=method, params=params)))
    while True:
        response = json.loads(ws.recv())
        if response.get("id") == msgid:
            if "error" in response:
                raise RuntimeError(response["error"])
            return response.get("result", {})
def js(expression):
    return cdp("Runtime.evaluate", expression=expression, returnByValue=True)["result"].get("value")

def start():
    global proc, ws, wid
    wid = None
    with (state / "app.log").open("ab") as log:
        proc = subprocess.Popen([app, "--", archive], env=env, stdout=log, stderr=log)
    def window():
        if proc.poll() is not None:
            raise RuntimeError(f"The reader exited with status {proc.returncode} before showing a window")
        return subprocess.check_output(["xdotool", "search", "--onlyvisible", "--name", "ZimShelf"],
                      env=env, text=True, stderr=subprocess.DEVNULL).splitlines()[-1]
    wid = wait_for(window, "Native window", timeout=90)
    subprocess.run(["xdotool", "windowsize", wid, "540", "440", "windowfocus", wid], env=env, check=True)
    def target():
        with urllib.request.urlopen(f"http://127.0.0.1:{debug_port}/json/list", timeout=1) as response:
            return next(item["webSocketDebuggerUrl"] for item in json.load(response) if item["type"] == "page")
    ws = create_connection(wait_for(target, "Qt WebEngine target", timeout=90), suppress_origin=True, timeout=8)

def stop():
    global proc, ws
    if ws:
        ws.close()
        ws = None
    if proc:
        if proc.poll() is None and wid:
            subprocess.run(["xdotool", "key", "--clearmodifiers", "ctrl+q"], env=env, check=False)
        elif proc.poll() is None:
            proc.terminate()
        try:
            proc.wait(timeout=30)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait(timeout=12)
            raise RuntimeError("The reader did not close with its quit shortcut")
        proc = None

def keys(*arguments):
    subprocess.run(["xdotool", "key", "--clearmodifiers", *arguments], env=env, check=True)

try:
    start()
    wait_for(lambda: js("document.title") == "Field atlas", "Field atlas did not load")
    wait_for(lambda: js("document.documentElement.hasAttribute('data-zimshelf-dark')"), "Dark pages not applied")
    assert js("getComputedStyle(document.body).fontSize") == "21px"
    js("document.querySelector('a[href^=\"topics/fern.html\"]').click()")
    wait_for(lambda: js("document.title") == "Fern Field Notes", "Fern article did not open")
    article_url = js("location.href")
    js("""(() => {
        const link = document.createElement('a');
        link.href = 'https://example.invalid/';
        document.body.append(link);
        link.click();
        link.remove();
    })()""")
    assert js("location.href") == article_url, "An outside link replaced the article"
    assert js("""(() => {
        const p = document.querySelector('main p') || document.querySelector('p');
        const walker = document.createTreeWalker(p, NodeFilter.SHOW_TEXT);
        const node = walker.nextNode();
        const range = new Range();
        range.setStart(node, 0);
        range.setEnd(node, Math.min(17, node.length));
        const s = window.getSelection();
        s.removeAllRanges();
        s.addRange(range);
        return s.toString();
    })()""")
    assert js("Boolean(CSS.highlights)")
    keys("ctrl+shift+h")
    wait_for(lambda: "[highlights]" in settings.read_text(), "Highlight did not persist")
    wait_for(lambda: js("CSS.highlights.get('zimshelf-saved')?.size === 1"), "Highlight was not painted")
    js("window.scrollTo(0,(document.scrollingElement.scrollHeight-innerHeight)*.53)")
    wait_for(lambda: js("Math.abs(window.scrollY/(document.scrollingElement.scrollHeight-innerHeight)-.53)<.02"),
             "Could not scroll article to the bookmark position")
    keys("ctrl+d")
    wait_for(lambda: "[bookmarks]" in settings.read_text(), "Bookmark did not persist")
    time.sleep(.9)
    stop()
    start()
    wait_for(lambda: js("document.title") == "Fern Field Notes", "Continue reading did not reopen the article")
    wait_for(lambda: js("CSS.highlights.get('zimshelf-saved')?.size === 1"), "Highlight was not restored")
    wait_for(lambda: js("window.scrollY/(document.scrollingElement.scrollHeight-innerHeight)>.44"),
             "Continue reading did not restore scroll")
    print("Verified article links, saving after a blocked external link, highlight painting, and reading position after restart.",
          flush=True)
except Exception:
    print((state / "app.log").read_text(), flush=True)
    print(settings.read_text(), flush=True)
    raise
finally:
    failed = sys.exc_info()[0] is not None
    try:
        stop()
    except RuntimeError:
        if not failed:
            raise
