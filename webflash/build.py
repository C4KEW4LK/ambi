#!/usr/bin/env python3
"""Rebuild the flasher pages after copying new firmware into firmware/ (Waveshare) or firmware/matrixportal/.
manifest-files.json lists each board's parts and version; this writes index.html / debug.html (the flasher,
with every board's firmware embedded in the page), so flashing never needs a second download.
--pages: the GitHub Pages copy, without Update over WiFi."""
import base64, json, os, re, struct, sys
os.chdir(os.path.dirname(os.path.abspath(__file__)))
m = json.load(open("manifest-files.json"))

def cfg_addr_of(parts):
    """Where the flasher writes its settings block: the last 4 KB sector of the FAT partition (unused),
    else of the SPIFFS partition (also unused), as readFlashConfig() in Ambi.ino looks for them."""
    pt = open([p["path"] for p in parts if p["offset"] == 0x8000][0], "rb").read()
    found = {}
    for i in range(0, len(pt), 32):
        e = pt[i:i + 32]
        if e[:2] != b"\xaa\x50":
            break
        ptype, sub, off, size = e[2], e[3], *struct.unpack("<II", e[4:12])
        if ptype == 1 and sub in (0x81, 0x82):  # data / fat, spiffs
            found.setdefault(sub, off + size - 4096)
    return found.get(0x81) or found.get(0x82)

boards = []
for b in m["builds"]:
    parts = b["parts"]
    end = max(p["offset"] + os.path.getsize(p["path"]) for p in parts)
    assert end <= b["flashMB"] << 20, f"{b['board']}: image ends past {b['flashMB']} MB"
    cfg = cfg_addr_of(parts)
    assert cfg, f"{b['board']}: no FAT or SPIFFS partition for the settings block"
    boards.append({"id": b["board"], "name": b["boardName"], "flashMB": b["flashMB"], "version": b["version"], "cfgAddr": cfg,
                   "parts": [{"path": p["path"], "offset": p["offset"],
                              "b64": base64.b64encode(open(p["path"], "rb").read()).decode()} for p in parts]})
    print(f"{b['board']}: version {b['version']}, settings block " + f"at 0x{cfg:x}")
page = open("debug.template.html").read().replace("/*FIRMWARE*/", json.dumps({"boards": boards}).replace("<", "\\u003c"))
if "--pages" in sys.argv:  # GitHub Pages: drop Update over WiFi (an https page can't reach the panel's http address)
    page = re.sub(r"\s*<!--wifi-update-->.*?<!--/wifi-update-->", "", page, flags=re.S)
open("index.html", "w").write(page)
open("debug.html", "w").write(page)  # old link still works
print(f"index.html {len(page)//1024} KB")
