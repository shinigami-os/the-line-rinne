#!/usr/bin/env python3
"""Imports the Life Lexicon (Release 29) into Rinne's pattern catalogue.

    tools/import-patterns.py <Golly's Help/Lexicon folder> [addon/patterns/lexicon]

Run by hand; its output is committed (a build never downloads anything). The Lexicon is not on conwaylife.com for
scripts (it answers 403); Golly's source ships the same release in Help/Lexicon (lex_a.htm ... lex_z.htm).

Each entry with a picture is sorted into a family of the compass from its tag, its name and its first sentence, then
simulated: one that does not do what its tag says (a period that is not its period, a spaceship that does not come back
moved, a gun that does not grow...) is left out and listed. So is one that is already a classic (../classics), or an
earlier entry, in any phase, turned or mirrored. What is written:
    <family>/<entry>.rle   the pattern, its name, the first sentence of its description, the credit
    index.json             the patterns in the catalogue's format, with what a test can check
    LICENSE                CC BY-SA 3.0: the Lexicon's terms, which these files keep
The Lexicon is (C) Stephen Silver 1997-2018, updated by Dave Greene and David Bell, under CC BY-SA 3.0.
"""
import html
import json
import os
import re
import sys
from collections import Counter

CREDIT = ("From the Life Lexicon, Release 29 (Stephen A. Silver, 1997-2006; Dave Greene and David Bell, 2016-2018), "
          "CC BY-SA 3.0: https://conwaylife.com/ref/lexicon/lex.htm")
MAX_SIDE = 400          # larger pictures are left out
CHECK_STEPS = 600       # longer checks are trusted to the tag

ENTRY = re.compile(r'<p><a name=([^>]+)>:</a><b>(.*?)</b>(.*?)(?=<p><a name=|\Z)', re.S)
PICTURE = re.compile(r'<pre><a href="lexpatt:[^"]*"\s*>\n?(.*?)</a></pre>', re.S)


def text_of(fragment):
    return html.unescape(re.sub(r'<[^>]+>', '', fragment))


# ---------------------------------------------------------------------------------------------------- Life, on a plane

def step(cells):
    counts = Counter((x + dx, y + dy) for x, y in cells for dx in (-1, 0, 1) for dy in (-1, 0, 1) if dx or dy)
    return {c for c, n in counts.items() if n == 3 or (n == 2 and c in cells)}


def normal(cells):
    if not cells:
        return frozenset(), (0, 0)
    x0 = min(x for x, _ in cells)
    y0 = min(y for _, y in cells)
    return frozenset((x - x0, y - y0) for x, y in cells), (x0, y0)


def period_and_shift(cells, steps):
    """The first generation (up to `steps`) where the shape comes back, and how far it moved; (0, 0, 0) if none."""
    shape, origin = normal(cells)
    now = cells
    for g in range(1, steps + 1):
        now = step(now)
        s, o = normal(now)
        if s == shape:
            return g, o[0] - origin[0], o[1] - origin[1]
        if len(now) > 20000:
            break
    return 0, 0, 0


def canonical(cells):
    """The same form for a pattern whichever way it is turned or mirrored."""
    forms = []
    for sx, sy, swap in ((1, 1, 0), (-1, 1, 0), (1, -1, 0), (-1, -1, 0), (1, 1, 1), (-1, 1, 1), (1, -1, 1), (-1, -1, 1)):
        moved = {((y, x) if swap else (x, y)) for x, y in cells}
        forms.append(tuple(sorted(normal({(sx * x, sy * y) for x, y in moved})[0])))
    return min(forms)


def forms(cells, period):
    """The canonical forms of each of its phases (up to 64 of them)."""
    out, now = set(), cells
    for _ in range(max(1, min(period, 64)) if len(cells) <= 3000 else 1):
        out.add(canonical(now))
        now = step(now)
    return out


def rle_cells(text):
    """The live cells of a plain RLE file (the classics)."""
    body = ''.join(l.strip() for l in text.splitlines() if l.strip() and not l.startswith(('#', 'x')))
    cells, x, y = set(), 0, 0
    for n, t in re.findall(r'(\d*)([bo$!])', body):
        n = int(n or 1)
        if t == 'o':
            cells.update((x + i, y) for i in range(n))
        if t in 'bo':
            x += n
        elif t == '$':
            x, y = 0, y + n
        else:
            break
    return cells


def population_after(cells, steps):
    now = cells
    for _ in range(steps):
        now = step(now)
        if not now or len(now) > 20000:
            break
    return len(now)


# ---------------------------------------------------------------------------------------------------- entries

def picture(rows):
    lines = [l.rstrip() for l in rows.strip('\n').split('\n')]
    if not lines or any(set(l) - set('.O') for l in lines):
        return None   # a picture with marks of its own (arrows, letters): not a plain pattern
    cells = {(x, y) for y, l in enumerate(lines) for x, c in enumerate(l) if c == 'O'}
    return cells or None


def speed_of(tag):
    """'c/4 diagonally' -> ('c/4', 0.25); '2c/5' -> ('2c/5', 0.4); '(2,1)c/6' -> ('(2,1)c/6', 1/6); 'c' -> ('c', 1)."""
    m = re.search(r'\((\d+),(\d+)\)c/(\d+)', tag)
    if m:
        return '(%s,%s)c/%s' % m.groups(), 1 / int(m.group(3))
    m = re.search(r'(\d*)c/(\d+)', tag)
    if m:
        n = int(m.group(1) or 1)
        return ('%sc/%s' % (m.group(1), m.group(2))), n / int(m.group(2))
    return None, 0


def classify(name, tag, opening):
    """The family, the sub-group and the sort fields of an entry, or None to leave it out. The name and the first
    sentence decide: later sentences talk about other patterns ("See converter", "a glider synthesis was found")."""
    first = first_sentence(opening).lower()
    lname = name.lower()
    period = re.search(r'\bp(\d+)\b', tag)
    period = int(period.group(1)) if period else 0
    if not period:
        p = re.search(r'(?:^(?:an?|the)|\bthe following) (?:period[ -](\d+)|p(\d+)) oscillator\b', first)
        period = int(p.group(1) or p.group(2)) if p else 0
    speed, value = speed_of(tag)
    lifespan = re.search(r'stabilizes at time (\d+)', tag)
    if not lifespan and not period and not speed:
        lifespan = re.search(r'\b(?:until generation|vanishes in|dies (?:out )?(?:after|in)) (\d+)', opening[:300])
    if lifespan:
        return 'methuselahs', '', {'lifespan': int(lifespan.group(1))}
    if re.search(r'\bgun\b', lname):
        if not period:
            p = re.search(r'\bp(?:eriod[ -])?(\d+)\b', lname + ' ' + first)
            period = int(p.group(1)) if p else 0
        return 'guns', 'p%d' % period if period else '', {'period': period}
    growth = r'\b(breeder|spacefiller|sawtooth|infinite growth|quadratic growth|expands indefinitely)\b'
    if re.search(growth, lname) or (not period and re.search(growth, first)):
        return 'growth', '', {}
    if re.search(r'\b(agar|wick|fuse|conduit|converter|reaction|induction coil|synthesis|predecessor)\b', first):
        return None
    if re.search(r'\b(puffer|rake)s?\b', lname):
        return 'puffers', speed or '', {'speed': value, 'period': period}
    if re.search(r'\bgun\b', first) and not speed and not period:
        p = re.search(r'\bp(?:eriod[ -])?(\d+)\b', first)
        period = int(p.group(1)) if p else 0
        return 'guns', 'p%d' % period if period else '', {'period': period}
    if re.search(r'\b(puffer|rake)s?\b', first):
        return 'puffers', speed or '', {'speed': value, 'period': period}
    if speed and period:
        return 'spaceships', speed, {'speed': value, 'period': period}
    if period == 1:
        eater = 'eater' in lname or re.search(r'\beater\b', first)
        return 'still', 'eaters' if eater else 'still lifes', {'period': 1}
    if period > 1:
        return 'oscillators', 'p%d' % period, {'period': period}
    if 'methuselah' in first:
        return 'methuselahs', '', {}
    return None


def verify(family, cells, fields):
    """What a test can check, or None when the pattern does not do what its tag says. `True` alone: trusted."""
    period = fields.get('period', 0)
    if family in ('still', 'oscillators', 'spaceships'):
        if period > CHECK_STEPS or len(cells) > 3000:
            return True
        found, dx, dy = period_and_shift(cells, period)
        if found != period:
            return None
        if (family == 'spaceships') != (dx != 0 or dy != 0):
            return None
        return {'period': period, 'dx': dx, 'dy': dy}
    if family in ('guns', 'puffers', 'growth'):
        steps = max(150, 4 * period) if period else 300
        if steps > CHECK_STEPS:
            return True
        return {'grows': steps} if population_after(cells, steps) > len(cells) + 10 else None
    if family == 'methuselahs':
        lives = min(fields.get('lifespan', 301) - 1, 300)
        return {'lives': lives} if population_after(cells, lives) > 0 else None
    return True


def rle(cells):
    shape, _ = normal(cells)
    w = max(x for x, _ in shape) + 1
    h = max(y for _, y in shape) + 1
    out, line = [], ''
    rows = []
    for y in range(h):
        runs, x = [], 0
        while x < w:
            on = (x, y) in shape
            n = 0
            while x < w and ((x, y) in shape) == on:
                n += 1
                x += 1
            runs.append((n, 'o' if on else 'b'))
        while runs and runs[-1][1] == 'b':
            runs.pop()
        rows.append(runs)
    tokens, blank = [], 0
    for i, runs in enumerate(rows):
        if not runs:
            blank += 1
            continue
        if i > 0:
            n = blank + 1
            tokens.append(('%d$' % n) if n > 1 else '$')
        blank = 0
        tokens.extend(('%d%s' % (n, t)) if n > 1 else t for n, t in runs)
    tokens.append('!')
    for t in tokens:
        if len(line) + len(t) > 70:
            out.append(line)
            line = ''
        line += t
    out.append(line)
    return w, h, '\n'.join(out)


def first_sentence(text):
    text = re.sub(r'\s+', ' ', text).strip()
    m = re.match(r'(.+?(?<!\b[A-Z])[.!?])(\s|$)', text)   # "found by Adam P. Goucher" goes on
    s = re.sub(r':$', '.', m.group(1) if m else text)   # the picture came after it
    return s if len(s) <= 200 else s[:s.rfind(' ', 0, 200)].rstrip(',;:') + '…'


def display(name):
    return name[0].upper() + name[1:] if name and name[0].islower() else name


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    source = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(__file__), '..', 'addon', 'patterns', 'lexicon')
    entries, left_out = [], Counter()
    known = set()
    classics = os.path.normpath(os.path.join(out, '..', 'classics'))
    if os.path.exists(os.path.join(classics, 'index.json')):
        for c in json.load(open(os.path.join(classics, 'index.json'), encoding='utf-8'))['patterns']:
            cells = rle_cells(open(os.path.join(classics, c['file']), encoding='utf-8').read())
            known |= forms(cells, c.get('check', {}).get('period', 1))
    for f in sorted(os.listdir(source)):
        if not re.match(r'lex_[a-z1]\.htm$', f):
            continue
        page = open(os.path.join(source, f), encoding='latin-1').read()
        for m in ENTRY.finditer(page):
            anchor, name, body = m.group(1), text_of(m.group(2)).strip(), m.group(3)
            pic = PICTURE.search(body)
            if not pic:
                continue
            cells = picture(pic.group(1))
            if not cells:
                left_out['marked picture'] += 1
                continue
            text = text_of(body[:pic.start()])
            tag = ''
            t = re.match(r'\s*\(((?:[^()]|\([^()]*\))*)\)', text)
            if t:
                tag, text = t.group(1), text[t.end():]
            kind = classify(name, tag, text)
            if not kind:
                left_out['no family'] += 1
                continue
            family, group, fields = kind
            shape, _ = normal(cells)
            if max(x for x, _ in shape) >= MAX_SIDE or max(y for _, y in shape) >= MAX_SIDE:
                left_out['too large'] += 1
                continue
            if family == 'puffers' and fields['speed'] and fields['period']:
                moved = verify('spaceships', cells, fields)   # a spaceship that only talks about puffers
                if isinstance(moved, dict):
                    family = 'spaceships'
            check = verify(family, cells, fields)
            if check is None:
                left_out['not what its tag says: %s' % family] += 1
                print('left out (its tag says otherwise): %s (%s, %s)' % (name, family, tag), file=sys.stderr)
                continue
            mine = forms(cells, fields.get('period', 1))
            if mine & known:
                left_out['already there (a classic or an earlier entry)'] += 1
                continue
            known |= mine
            entries.append({'anchor': re.sub(r'[^a-z0-9]', '', anchor.lower()), 'name': display(name), 'family': family,
                            'group': group, 'fields': fields, 'check': check if isinstance(check, dict) else None,
                            'about': first_sentence(text), 'cells': cells})

    os.makedirs(out, exist_ok=True)
    index = []
    seen = set()
    for e in entries:
        if not e['anchor'] or e['anchor'] in seen:
            continue
        seen.add(e['anchor'])
        w, h, body = rle(e['cells'])
        path = os.path.join(e['family'], e['anchor'] + '.rle')
        os.makedirs(os.path.join(out, e['family']), exist_ok=True)
        with open(os.path.join(out, path), 'w', encoding='utf-8') as f:
            f.write('#N %s\n#C %s\n#C %s\nx = %d, y = %d, rule = B3/S23\n%s\n' % (e['name'], e['about'], CREDIT, w, h, body))
        item = {'name': e['name'], 'family': e['family'], 'file': path}
        if e['group']:
            item['group'] = e['group']
        item.update({k: v for k, v in e['fields'].items() if v})
        if e['check']:
            item['check'] = e['check']
        index.append(item)

    with open(os.path.join(out, 'index.json'), 'w', encoding='utf-8') as f:
        json.dump({'source': 'The Life Lexicon, Release 29', 'licence': 'CC BY-SA 3.0', 'credit': CREDIT,
                   'patterns': index}, f, indent=1, ensure_ascii=False)
        f.write('\n')
    with open(os.path.join(out, 'LICENSE'), 'w', encoding='utf-8') as f:
        f.write(LICENCE)

    by_family = Counter(i['family'] for i in index)
    print('written: %d patterns to %s' % (len(index), out))
    for fam, n in sorted(by_family.items()):
        print('  %-12s %d' % (fam, n))
    for why, n in sorted(left_out.items()):
        print('  left out, %s: %d' % (why, n))


LICENCE = """The patterns in this folder come from the Life Lexicon, Release 29, 2018 July 2.

    This lexicon is copyright (C) Stephen Silver, 1997-2018. It may be freely copied, modified and distributed under
    the terms of the Creative Commons Attribution-ShareAlike 3.0 Unported licence (CC BY-SA 3.0), as long as due credit
    is given.

Compiled by Stephen A. Silver (1997-2006), updated by Dave Greene and David Bell (2016-2018).
The Lexicon: https://conwaylife.com/ref/lexicon/lex.htm

These files (the patterns, their names and the first sentence of each description) were made from it by Rinne's
tools/import-patterns.py, and are shared under the same licence, CC BY-SA 3.0 Unported:
https://creativecommons.org/licenses/by-sa/3.0/legalcode

Rinne's code is GPL-3.0-or-later and only reads these files; they are not part of the program.
"""

if __name__ == '__main__':
    main()
