# Turns the rendered clips (fNN.rgb, labels.txt) into GIFs.
# usage: make_gif.py all.gif each_dir [scale] [ms per frame] [colours] [frames per effect in all.gif] [use every n-th frame]
#   all.gif:  every effect in turn with a caption under each (the first few frames of each clip)
#   each_dir: one GIF per effect (the whole clip, no caption), named after the effect, plus README.md, the
#             gallery page (with each effect's sheet of settings, <name>-settings.png, where make_variants.py made one)
import os, re, sys
from PIL import Image, ImageDraw, ImageFont
W, H, CAP = int(os.environ.get('GW', 128)), int(os.environ.get('GH', 64)), 20  # panel size, as given to gallery
out_all, out_dir = sys.argv[1], sys.argv[2]
S = int(sys.argv[3]) if len(sys.argv) > 3 else 2
DUR = int(sys.argv[4]) if len(sys.argv) > 4 else 80
NCOL = int(sys.argv[5]) if len(sys.argv) > 5 else 128
NALL = int(sys.argv[6]) if len(sys.argv) > 6 else 20
SKIP = int(sys.argv[7]) if len(sys.argv) > 7 else 1
labels = [l.rstrip('\n').split('\t') for l in open('labels.txt')]
# a sentence about each effect for README.md (descriptions.txt, next to this script)
desc = dict(l.rstrip('\n').split('\t', 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'descriptions.txt'))
            if '\t' in l and not l.startswith('#'))
missing = [n for n, g in labels if n not in desc]
if missing: print('No description in descriptions.txt for:', ', '.join(missing))
font = ImageFont.load_default(size=13); small = ImageFont.load_default(size=11)

def slug(name):
    return re.sub(r'[^a-z0-9]+', '-', name.lower().replace("'", '')).strip('-')

def palette_of(frames):  # one palette per effect, from four of its frames
    w, h = frames[0].size
    strip = Image.new('RGB', (w, h * 4))
    for j in range(4): strip.paste(frames[j * (len(frames) - 1) // 3], (0, j * h))
    return strip.quantize(NCOL, method=Image.MEDIANCUT)

os.makedirs(out_dir, exist_ok=True)
allf = []
index = ['# Every effect', '',
         'Each one as it starts out, with its default settings: a 5 second clip (GIF, and as a video). Under it, '
         '"Every setting" opens a still of the effect with each of its settings changed in turn: every choice of each '
         'dropdown, both ends of each slider, each switch turned the other way, and every built-in colour choice. '
         'All rendered on a computer from the same code as the panel (the sound effects hear made-up music). '
         'Made by `tools/gallery/make_gallery.sh`.', '']
groups = []
for name, grp in labels:
    if not groups or groups[-1][0] != grp: groups.append((grp, []))
    groups[-1][1].append(name)
def anchor(t):  # how GitHub links to a heading
    return re.sub(r'[^a-z0-9 -]', '', t.lower()).replace(' ', '-')
index += ['## Contents', '']
for grp, names in groups:
    index.append('- **[%s](#%s)**: %s' % (grp or 'Other', anchor(grp or 'Other'), ', '.join('[%s](#%s)' % (n, anchor(n)) for n in names)))
index.append('')
lastgrp = None
for i, (name, grp) in enumerate(labels):
    d = open('f%02d.rgb' % i, 'rb').read(); k = len(d) // (W * H * 3)
    raw = [Image.frombytes('RGB', (W, H), d[f * W * H * 3:(f + 1) * W * H * 3]).resize((W * S, H * S), Image.NEAREST)
           for f in range(0, k, SKIP)]
    # this effect on its own
    pal = palette_of(raw)
    q = [im.quantize(palette=pal, dither=Image.Dither.NONE) for im in raw]
    fn = slug(name) + '.gif'
    q[0].save(os.path.join(out_dir, fn), save_all=True, append_images=q[1:], duration=DUR, loop=0)
    if grp != lastgrp: index += ['', '## ' + (grp or 'Other'), '']; lastgrp = grp
    index += [f'### {name}', '', f'{desc.get(name, "")} Video: [mp4]({slug(name)}.mp4), [webm]({slug(name)}.webm).', '', f'![{name}]({fn})', '']
    sheet = slug(name) + '-settings.png'
    if os.path.exists(os.path.join(out_dir, sheet)):
        index += ['<details><summary>Every setting</summary>', '', f'![{name}: every setting]({sheet})', '', '</details>', '']
    # its part of the combined GIF
    clip = []
    for im in raw[:NALL]:
        c = Image.new('RGB', (W * S, H * S + CAP), (16, 16, 18)); c.paste(im, (0, 0))
        dr = ImageDraw.Draw(c)
        dr.text((6, H * S + 3), name, fill=(235, 235, 235), font=font)
        t = f'{grp}  {i + 1}/{len(labels)}'; tw = dr.textlength(t, font=small)
        dr.text((W * S - 6 - tw, H * S + 5), t, fill=(130, 130, 140), font=small)
        clip.append(c)
    pal = palette_of(clip)
    allf += [c.quantize(palette=pal, dither=Image.Dither.NONE) for c in clip]
open(os.path.join(out_dir, 'README.md'), 'w').write('\n'.join(index) + '\n')
allf[0].save(out_all, save_all=True, append_images=allf[1:], duration=DUR, loop=0)
