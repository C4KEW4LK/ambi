# Turns the rendered clips (fNN.rgb, labels.txt) into videos with ffmpeg: one per effect in each_dir (named
# like the GIFs) and all.mp4 with every effect in turn and a caption under each. Each is made twice: MP4 (H.264,
# plays nearly everywhere) and WebM (VP9, for players without H.264, such as VS Code's).
# usage: make_video.py all.mp4 each_dir [scale] [frames a second]
import os, re, subprocess, sys
from PIL import Image, ImageDraw, ImageFont
W, H = int(os.environ.get('GW', 128)), int(os.environ.get('GH', 64))  # panel size, as given to gallery
out_all, out_dir = sys.argv[1], sys.argv[2]
S = int(sys.argv[3]) if len(sys.argv) > 3 else 4
FPS = sys.argv[4] if len(sys.argv) > 4 else '25'
CAP = 10 * S  # caption bar height (even, for the encoder)
labels = [l.rstrip('\n').split('\t') for l in open('labels.txt')]
font = ImageFont.load_default(size=7 * S); small = ImageFont.load_default(size=5 * S)

def slug(name):
    return re.sub(r'[^a-z0-9]+', '-', name.lower().replace("'", '')).strip('-')

def encoder(path, w, h):  # path ends .mp4; the WebM goes next to it
    return subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{w}x{h}', '-r', FPS,
                             '-i', '-', '-pix_fmt', 'yuv420p',
                             '-c:v', 'libx264', '-preset', 'slow', '-crf', '20', '-movflags', '+faststart', path,
                             '-c:v', 'libvpx-vp9', '-crf', '32', '-b:v', '0', '-deadline', 'good', '-cpu-used', '4',
                             '-row-mt', '1', path[:-4] + '.webm'], stdin=subprocess.PIPE)

allv = encoder(out_all, W * S, H * S + CAP)
for i, (name, grp) in enumerate(labels):
    d = open('f%02d.rgb' % i, 'rb').read(); k = len(d) // (W * H * 3)
    one = encoder(f'{out_dir}/{slug(name)}.mp4', W * S, H * S)
    for f in range(k):
        im = Image.frombytes('RGB', (W, H), d[f * W * H * 3:(f + 1) * W * H * 3]).resize((W * S, H * S), Image.NEAREST)
        one.stdin.write(im.tobytes())
        c = Image.new('RGB', (W * S, H * S + CAP), (16, 16, 18)); c.paste(im, (0, 0))
        dr = ImageDraw.Draw(c)
        dr.text((3 * S, H * S + 1 * S), name, fill=(235, 235, 235), font=font)
        t = f'{grp}  {i + 1}/{len(labels)}'; tw = dr.textlength(t, font=small)
        dr.text((W * S - 3 * S - tw, H * S + 2.5 * S), t, fill=(130, 130, 140), font=small)
        allv.stdin.write(c.tobytes())
    one.stdin.close(); one.wait()
allv.stdin.close(); allv.wait()
