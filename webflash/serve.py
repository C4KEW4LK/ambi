#!/usr/bin/env python3
"""Serve the flasher on port 8723 with caching turned off (so the browser always gets the current
firmware, which is embedded in index.html) and gzip compression (the page is ~2 MB).
Web Serial needs http://localhost or https.
  ./serve.py        this computer only
  ./serve.py lan    also other devices on the network"""
import gzip, http.server, os, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
cache = {}
class Handler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cache-Control", "no-store, max-age=0")
        super().end_headers()
    def do_GET(self):
        path = self.translate_path(self.path)
        if os.path.isdir(path): path = os.path.join(path, "index.html")
        gz_ok = "gzip" in self.headers.get("Accept-Encoding", "")
        if gz_ok and os.path.isfile(path) and path.endswith((".html", ".js", ".json")):
            st = os.stat(path)
            key = (path, st.st_mtime, st.st_size)
            if cache.get(path, (None,))[0] != key:
                cache[path] = (key, gzip.compress(open(path, "rb").read(), 6))
            body = cache[path][1]
            self.send_response(200)
            self.send_header("Content-Type", self.guess_type(path))
            self.send_header("Content-Encoding", "gzip")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        super().do_GET()
bind = "0.0.0.0" if len(sys.argv) > 1 and sys.argv[1] == "lan" else "127.0.0.1"
print(f"Flasher on http://{bind}:8723", flush=True)
http.server.ThreadingHTTPServer((bind, 8723), Handler).serve_forever()
