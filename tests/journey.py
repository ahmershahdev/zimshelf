# SPDX-License-Identifier: GPL-3.0-or-later
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit
import os
from pathlib import Path
import shutil
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import zlib


def write_illustration(path):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    pixels = (b"\0" + bytes((81, 65, 173)) * 48) * 48
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", 48, 48, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(pixels))
        + chunk(b"IEND", b"")
    )


@contextmanager
def catalogue(source, temporary):
    cert, key = temporary / "server.crt", temporary / "server.key"
    subprocess.run([
        "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
        "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost",
        "-keyout", str(key), "-out", str(cert)
    ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    data = source.read_bytes()
    validator = '"field-atlas-test"'
    pages, offsets = [], []
    closing = threading.Event()

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            request = urlsplit(self.path)
            if request.path == "/entries":
                params = parse_qs(request.query)
                query = params.get("q", [""])[0]
                start = int(params["start"][0])
                pages.append((query, start))
                filename = "atlas.zim" if start == 0 else "spare.zim"
                xml = b"Not an Atom feed" if query == "error" else (
                    '<feed xmlns="http://www.w3.org/2005/Atom" xmlns:os="http://a9.com/-/spec/opensearch/1.1/">'
                    '<os:totalResults>2</os:totalResults><entry><title>Field atlas</title>'
                    '<link rel="http://opds-spec.org/acquisition/open-access" type="application/x-zim" '
                    f'href="/{filename}" length="{len(data)}"/></entry></feed>'
                ).encode()
                self.send_response(200)
                self.send_header("Content-Length", str(len(xml)))
                self.end_headers()
                self.wfile.write(xml)
                return
            if request.path not in ("/atlas.zim", "/spare.zim"):
                self.send_error(404)
                return
            offset = 0
            if byte_range := self.headers.get("Range"):
                offset = int(byte_range.removeprefix("bytes=").removesuffix("-"))
                if self.headers.get("If-Range") != validator or not 0 < offset < len(data):
                    self.send_error(412)
                    return
                self.send_response(206)
                self.send_header("Content-Range", f"bytes {offset}-{len(data) - 1}/{len(data)}")
            else:
                self.send_response(200)
            offsets.append((request.path, offset))
            self.send_header("ETag", validator)
            self.send_header("Content-Length", str(len(data) - offset))
            self.end_headers()
            try:
                if offset == 0:
                    split = min(2048, len(data) // 2)
                    self.wfile.write(data[:split])
                    self.wfile.flush()
                    closing.wait(timeout=30)
                else:
                    self.wfile.write(data[offset:])
            except (BrokenPipeError, ConnectionResetError, ssl.SSLError):
                pass

    with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(cert, key)
        server.socket = tls.wrap_socket(server.socket, server_side=True)
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            yield f"https://localhost:{server.server_port}/entries", cert
            assert pages == [("error", 0), ("spores + ferns & moss", 0), ("spores + ferns & moss", 1)], pages
            assert offsets == [("/atlas.zim", 0), ("/spare.zim", 0), ("/atlas.zim", min(2048, len(data) // 2))], offsets
        finally:
            closing.set()
            server.shutdown()
            worker.join()


def main():
    persona, native_test, app, project = sys.argv[1:]
    project = Path(project)
    with tempfile.TemporaryDirectory(prefix=f"zimshelf-{persona}-") as directory:
        temporary = Path(directory)
        article_tree = temporary / "pages"
        shutil.copytree(project / "examples" / "field-atlas", article_tree)
        write_illustration(article_tree / "illustration.png")
        first = temporary / "Field atlas.zim"
        second = temporary / "Reference atlas.zim"
        for file, language in ((first, "eng"), (second, "fra")):
            subprocess.run([
                "zimwriterfs", "--welcome", "index.html", "--illustration", "illustration.png",
                "--language", language, "--name", f"zimshelf-integration-{language}",
                "--title", file.stem, "--description", "Integration fixture",
                "--creator", "ZimShelf", "--publisher", "ZimShelf", "--threads", "1",
                str(article_tree), str(file)
            ], check=True)
        env = dict(os.environ, LANG="C.UTF-8", XDG_CONFIG_HOME=str(temporary / "config"),
                   XDG_DATA_HOME=str(temporary / "data"), XDG_CACHE_HOME=str(temporary / "cache"))
        args = [native_test, persona, first, second]
        if persona == "downloader":
            with catalogue(first, temporary) as (feed, certificate):
                subprocess.run([*args, feed, certificate], env=env, check=True)
        else:
            invalid = temporary / "invalid.zim"
            invalid.write_text("An ordinary text file.", encoding="utf-8")
            subprocess.run([*args, temporary / "missing.zim", invalid], env=env, check=True)
        if persona == "reader":
            subprocess.run([
                "xvfb-run", "-a", "--server-args=-noreset", sys.executable,
                str(project / "tests" / "reader_gui.py"), app, str(first)
            ], env=env, check=True)


if __name__ == "__main__":
    main()
