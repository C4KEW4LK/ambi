# Renders a still of every effect with each of its settings changed in turn, as one sheet per effect
# (docs/effects/<name>-settings.png), for the gallery page (make_gif.py links them).
# The settings come from each effect's card in Ambi/src/effects/*.cpp:
#   a dropdown (amtOpts, amt2Opts, amt3Opts, amt4Opts): every choice
#   a slider (amt, amt2, amt3, amtCount...): its lowest and highest
#   a switch (tog, tog2, tog3, tog4): turned the other way from its default
#   the colours (pals): every one
# Each still is the effect after the same warm-up as the clips, with everything else at its defaults.
# usage: make_variants.py gallery_binary out_dir [warm-up seconds] [jobs]
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw, ImageFont

W, H, S, COLS, CAP, HEAD, GAP = 128, 64, 2, 4, 18, 22, 6
gallery, out_dir = os.path.abspath(sys.argv[1]), sys.argv[2]
warm = sys.argv[3] if len(sys.argv) > 3 else '8'
jobs = int(sys.argv[4]) if len(sys.argv) > 4 else (os.cpu_count() or 4)
src = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../Ambi/src/effects')
font = ImageFont.load_default(size=13); bold = ImageFont.load_default(size=14)


def slug(name):  # as make_gif.py names the clips
    return re.sub(r'[^a-z0-9]+', '-', name.lower().replace("'", '')).strip('-')


def strings(s):  # the quoted strings in a JavaScript array's text
    return [m.group(1).replace("\\'", "'") for m in re.finditer(r"'((?:[^'\\]|\\.)*)'", s)]


def effects():
    """id, name, defaults and card of every registered effect"""
    out = []
    for fn in sorted(os.listdir(src)):
        if not fn.endswith('.cpp'): continue
        text = open(os.path.join(src, fn)).read()
        for m in re.finditer(r'FX_REGISTER\(\w+,\s*fx::effect<[^>]+>\("([^"]+)",\s*"([^"]+)"\)(.*?)\)\);\s*$', text, re.S | re.M):
            eid, name, rest = m.groups()
            d = {'amount': 50, 'amount2': 30, 'amount3': 50, 'amount4': 50, 'flag': 0, 'flag2': 0, 'flag3': 0, 'palette': 0}
            for k, v in re.findall(r'\.(amount|amount2|amount3|amount4|flag|flag2|flag3|palette)\((\d+)\)', rest): d[k] = int(v)
            c = re.search(r'R"card\((.*?)\)card"', rest, re.S)
            out.append((eid, name, d, c.group(1) if c else ''))
    return out


def field(card, key):  # key:'text'
    m = re.search(r"(?:^|[,{\s])" + key + r":'((?:[^'\\]|\\.)*)'", card)
    return m.group(1).replace("\\'", "'") if m else None


def array(card, key):  # key:[...] (one level)
    m = re.search(r"(?:^|[,{\s])" + key + r":\[([^\]]*)\]", card)
    return m.group(1) if m else None


GLOBE_BODIES = ['Earth', 'Moon', 'Mars', 'Jupiter', 'Saturn', 'Neptune', 'Sun', 'Black hole']


def runs(d, card):
    """(setting heading, [(caption, environment)]) for one effect"""
    groups = []
    if re.search(r'(?:^|[,{\s])globe:1', card):  # the globe has its own controls: show each body
        return [('Body', [(b, {'GLOBE': str(i)}) for i, b in enumerate(GLOBE_BODIES)])]
    for n, (amt, env) in enumerate([('amt', 'A1'), ('amt2', 'A2'), ('amt3', 'A3'), ('amt4', 'A4')]):
        label = field(card, amt)
        opts = array(card, amt + 'Opts')
        if n == 0 and re.search(r'(?:^|[,{\s])hideAmt:1', card): continue
        if opts is not None:
            ch = strings(opts)
            k = len(ch)
            groups.append((label or 'Choice', [(c, {env: str(round(i * 100 / (k - 1)) if k > 1 else 0)}) for i, c in enumerate(ch)]))
        elif label:
            cnt = array(card, amt + 'Count')
            lo, hi = ([x.strip() for x in cnt.split(',')] if cnt else ('lowest', 'highest'))
            groups.append((label, [(lo, {env: '0'}), (hi, {env: '100'})]))
    tog = field(card, 'tog')  # a switch stored in amount2
    if tog:
        on = d['amount2'] >= 50
        groups.append((tog, [('off' if on else 'on', {'A2': '0' if on else '100'})]))
    for key, flag, env in (('tog2', 'flag', 'F1'), ('tog3', 'flag2', 'F2'), ('tog4', 'flag3', 'F3')):
        lab = field(card, key)
        if lab: groups.append((lab, [('off' if d[flag] else 'on', {env: '0' if d[flag] else '1'})]))
    pals = re.findall(r"\['((?:[^'\\]|\\.)*)','#[0-9a-fA-F]{6}','#[0-9a-fA-F]{6}'\]", card)
    if pals: groups.append(('Colours', [(p.replace("\\'", "'"), {'PAL': str(i)}) for i, p in enumerate(pals)]))
    return groups


def render(eid, env):
    with tempfile.TemporaryDirectory() as t:
        e = dict(os.environ); e.update(env)
        subprocess.run([gallery, warm, '1', '2', eid], cwd=t, env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
        f = [x for x in os.listdir(t) if x.endswith('.rgb')]
        if not f: return None
        d = open(os.path.join(t, f[0]), 'rb').read()
        return Image.frombytes('RGB', (W, H), d[:W * H * 3]) if len(d) >= W * H * 3 else None


def sheet(name, groups, imgs):
    tw, th = W * S, H * S + CAP
    rows = sum((len(g[1]) + COLS - 1) // COLS for g in groups)
    im = Image.new('RGB', (COLS * tw + (COLS - 1) * GAP, len(groups) * HEAD + rows * (th + GAP)), (18, 18, 22))
    dr = ImageDraw.Draw(im)
    y = 0
    for gi, (head, items) in enumerate(groups):
        dr.text((2, y + 3), head, fill=(235, 235, 240), font=bold)
        y += HEAD
        for i, (cap, _) in enumerate(items):
            x = (i % COLS) * (tw + GAP)
            if i and i % COLS == 0: y += th + GAP
            frame = imgs.get((gi, i))
            if frame: im.paste(frame.resize((W * S, H * S), Image.NEAREST), (x, y))
            dr.text((x + 2, y + H * S + 2), cap, fill=(190, 190, 200), font=font)
        y += th + GAP
    im.save(os.path.join(out_dir, slug(name) + '-settings.png'), optimize=True)


def main():
    os.makedirs(out_dir, exist_ok=True)
    todo = []
    plan = []
    for eid, name, d, card in effects():
        g = runs(d, card)
        if not g: continue
        plan.append((eid, name, g))
        for gi, (_, items) in enumerate(g):
            for i, (_, env) in enumerate(items): todo.append((eid, gi, i, env))
    print('%d stills of %d effects' % (len(todo), len(plan)))
    with ThreadPoolExecutor(jobs) as ex:
        res = list(ex.map(lambda t: render(t[0], t[3]), todo))
    got = {}
    for (eid, gi, i, _), r in zip(todo, res): got.setdefault(eid, {})[(gi, i)] = r
    for eid, name, g in plan: sheet(name, g, got.get(eid, {}))


main()
