#!/usr/bin/env python3
# Prints a Ambi's diagnostics (/api/diag) with effect names, slowest effects first.
# usage: diag.py [address]          default ambi.local
#        diag.py 192.168.1.120 --json   (the raw JSON)
import json, os, re, sys, urllib.request
host = next((a for a in sys.argv[1:] if not a.startswith('-')), 'ambi.local')
d = json.load(urllib.request.urlopen(f'http://{host}/api/diag', timeout=10))
if '--json' in sys.argv: print(json.dumps(d, indent=1)); sys.exit()
js = urllib.request.urlopen(f'http://{host}/modes.js', timeout=10).read().decode()  # the effects, by slot
names = [x.group(2).replace('\\"', '"') for x in re.finditer(r'^ \{id:"[^"]*",name:("?)((?:[^"\\]|\\.)*)\1', js, re.M)]
name = lambda i: names[i] if 0 <= i < len(names) else f'#{i}'
up = d['uptime']; c, r, p, pf, pn, w, se = d['chip'], d['ram'], d['psram'], d['perf'], d['panel'], d['wifi'], d['sensors']
print(f"Ambi {d['fw']} (built {d['built']}), up {up // 86400}d {up // 3600 % 24}h {up // 60 % 60}m, last reset: {d['reset']}")
print(f"Chip     {c['model']} rev {c['rev']}, {c['cores']} cores at {c['mhz']} MHz, {c['tempC']} °C; "
      f"firmware {c['sketch']} KB, {c['sketchFree']} KB free for updates")
print(f"RAM      {r['free']} KB free (lowest {r['min']}, biggest block {r['biggest']}), {r['beforePanel']} KB before the panel; "
      f"loop stack spare {r['loopStack']} B")
print(f"PSRAM    {p['free']} of {p['size']} KB free (lowest {p['min']}, biggest block {p['biggest']})")
print(f"Panel    {pn['w']}x{pn['h']} ({pn['lw']}x{pn['lh']} as shown), {pn['bits']}-bit, {'double' if pn['double'] else 'single'} buffered, "
      f"{'on' if pn['on'] else 'off'}, brightness {pn['brightness']}% -> {pn['applied']}/255, about {pn['amps']} A"
      + (f" (limit {pn['psuAmps']} A, scaled {pn['powerScale']})" if pn['psuAmps'] else ''))
print(f"WiFi     " + (f"{w.get('ssid')} at {w.get('rssi')} dBm, channel {w.get('channel')}, {w.get('ip')}" if w['sta'] else 'access point') + f", MAC {w['mac']}")
print(f"Sensors  IMU {'ok' if se['imu'] else 'none'}, clock chip {'ok' if se['rtc'] else 'none'}, "
      f"microphones {('ok' if se['micOk'] else 'not answering') if se['mic'] else 'off'}")
print(f"Updates  password {'set' if d['ota']['password'] else 'not set'}" + (f", last error: {d['ota']['lastError']}" if d['ota']['lastError'] else ''))
print(f"\nNow      {name(pf['mode'])}: {pf['fps']} fps (target {pf['target']}), step {pf['step']} ms + draw {pf['draw']} ms "
      f"(slowest frame {pf['worst']} ms); panel send {pf['push']} ms on the other core, waited {pf['wait']} ms")
ef = sorted(d['effects'], key=lambda e: -(e[2] + e[3]))
if ef:
    print(f"\n{'Effect':<22}{'fps':>6}{'step':>8}{'draw':>8}{'total':>8}{'worst':>8}  (ms; since boot, {len(ef)} effects seen)")
    for i, fps, st, dr, wo, n in ef:
        print(f"{name(i):<22}{fps:>6.1f}{st:>8.2f}{dr:>8.2f}{st + dr:>8.2f}{wo:>8.1f}")
