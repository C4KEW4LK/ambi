#!/usr/bin/env python3
"""Rebuild the flasher pages after copying new firmware into firmware/.
manifest-files.json lists the parts; this writes manifest.json (parts as data: URLs, for index.html)
and index.html / debug.html (the log-view flasher, firmware embedded in the page), so flashing never needs a second download.
--pages: the GitHub Pages copy, without Update over WiFi."""
import base64, json, os, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
m = json.load(open("manifest-files.json"))
parts = m["builds"][0]["parts"]
b64 = {p["path"]: base64.b64encode(open(p["path"], "rb").read()).decode() for p in parts}
emb = json.loads(json.dumps(m))
for p in emb["builds"][0]["parts"]:
    p["path"] = "data:application/octet-stream;base64," + b64[p["path"]]
json.dump(emb, open("manifest.json", "w"))
# where the flasher writes its settings block: the last 4 KB sector of the FAT partition (unused)
import struct
pt = open([p["path"] for p in parts if p["offset"] == 0x8000][0], "rb").read()
cfg_addr = None
for i in range(0, len(pt), 32):
    e = pt[i:i + 32]
    if e[:2] != b"\xaa\x50":
        break
    ptype, sub, off, size = e[2], e[3], *struct.unpack("<II", e[4:12])
    if ptype == 1 and sub == 0x81:  # data / fat
        cfg_addr = off + size - 4096
assert cfg_addr, "no FAT partition for the settings block"
fw = {"version": m["version"], "cfgAddr": cfg_addr, "parts": [{"path": p["path"], "offset": p["offset"], "b64": b64[p["path"]]} for p in parts]}
page = open("debug.template.html").read().replace("/*FIRMWARE*/", json.dumps(fw).replace("<", "\\u003c"))
if "--pages" in sys.argv:  # GitHub Pages: drop Update over WiFi (an https page can't reach the panel's http address)
    import re
    page = re.sub(r"\s*<!--wifi-update-->.*?<!--/wifi-update-->", "", page, flags=re.S)
open("index.html", "w").write(page)
open("debug.html", "w").write(page)  # old link still works
print(f"settings block at 0x{cfg_addr:x}; version {m['version']}: debug.html {len(page)//1024} KB, manifest.json {os.path.getsize('manifest.json')//1024} KB")
