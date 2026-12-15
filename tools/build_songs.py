#!/usr/bin/env python3
"""Convert assets/source/music/songs.txt into the compact song book the program reads.

Checks every bar, glues the mash-ups together from bars of other songs, and writes
assets/build/SONGS.BIN (also packed into XMAS.DAT as the 'songs' entry).

Output text, one item per line, all lengths in sixteenths:
  =TITLE|bpm|eighths per bar|key|minor|flavor
  M melody     C chords (optional)     R riff (optional)
  @tape side i i i i i        (song numbers; 100+n = generated pentatonic original n)
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'assets', 'source', 'music', 'songs.txt')
OUT = os.path.join(ROOT, 'assets', 'build', 'SONGS.BIN')
PCS = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']


def fail(msg):
    sys.exit('songs.txt: ' + msg)


def dur(tok, where):
    m = re.fullmatch(r'(\d+)(h?)', tok)
    if not m:
        fail(f'bad length "{tok}" in {where}')
    return int(m.group(1)) * 2 + (1 if m.group(2) else 0)


def parse_notes(lines, bar, where):
    """-> list of (start, length, midi or None), total ticks.  Lines with | are checked bar by bar."""
    out, t = [], 0
    for line in lines:
        segs = line.split('|') if '|' in line else [line]
        for seg in segs:
            t0 = t
            for tok in seg.split():
                m = re.fullmatch(r'(R|[A-G][#b]?\d):(\w+)', tok)
                if not m:
                    fail(f'bad note "{tok}" in {where}')
                d = dur(m.group(2), where)
                if m.group(1) == 'R':
                    p = None
                else:
                    n = m.group(1)
                    p = 12 * (int(n[-1]) + 1) + PCS[n[0]] + (1 if '#' in n else -1 if 'b' in n[1:] else 0)
                out.append((t, d, p))
                t += d
            if '|' in line and (t - t0) % bar:
                fail(f'{where}: bar "{seg.strip()}" is {(t - t0) / 2:g} eighths, not a multiple of {bar // 2}')
    return out, t


def parse_chords(lines, where):
    out, t = [], 0
    for line in lines:
        for tok in line.replace('|', ' ').split():
            m = re.fullmatch(r'([A-G][#b]?)(m?7?):(\d+)', tok)
            if not m:
                fail(f'bad chord "{tok}" in {where}')
            root = (PCS[m.group(1)[0]] + (1 if '#' in m.group(1) else -1 if 'b' in m.group(1) else 0)) % 12
            d = int(m.group(3)) * 2
            out.append((t, d, root, m.group(2)))
            t += d
    return out, t


def cut(items, a, b):
    """items overlapping ticks [a, b), clipped and rebased to 0"""
    out = []
    for it in items:
        s, d = it[0], it[1]
        s2, e2 = max(s, a), min(s + d, b)
        if e2 > s2 and (s >= a or len(it) == 4):        # notes must start inside; chords may be split
            out.append((s2 - a, e2 - s2) + tuple(it[2:]))
    return out


def load():
    tunes, order, tapes, cur = {}, [], {}, None
    for raw in open(SRC, encoding='utf8'):
        line = raw.split('#', 1)[0].rstrip() if raw.lstrip().startswith('#') else raw.rstrip()
        if not line.strip():
            continue
        if line.startswith('='):
            f = [x.strip() for x in line[1:].split('|')]
            if len(f) < 6:
                fail('bad header: ' + line)
            cur = dict(id=f[0], title=f[1], bpm=int(f[2]), bar8=int(f[3]), key=int(f[4]), minor=int(f[5]),
                       flavor=int(f[6]) if len(f) > 6 else 0, M=[], C=[], R=[], X=None)
            if cur['id'] in tunes:
                fail('duplicate id ' + cur['id'])
            tunes[cur['id']] = cur
            order.append(cur['id'])
        elif line.startswith('@'):
            m = re.fullmatch(r'@(\d+)([AB]):\s*(.*)', line)
            if not m:
                fail('bad tape line: ' + line)
            tapes[(int(m.group(1)), 'AB'.index(m.group(2)))] = m.group(3).split()
        elif line[0] in 'MCR' and line[1] == ' ':
            cur[line[0]].append(line[2:])
        elif line.startswith('X '):
            cur['X'] = line[2:]
        else:
            fail('unknown line: ' + line)
    return tunes, order, tapes


def build():
    tunes, order, tapes = load()
    # plain tunes first
    for i in order:
        t = tunes[i]
        if t['X']:
            continue
        bar = t['bar8'] * 2
        t['mel'], t['len'] = parse_notes(t['M'], bar, i + ' melody')
        if t['len'] % bar:
            fail(f'{i}: melody is {t["len"] / bar:g} bars')
        t['chd'] = None
        if t['C']:
            t['chd'], cl = parse_chords(t['C'], i + ' chords')
            if cl != t['len']:
                fail(f'{i}: melody {t["len"] // 2} eighths but chords {cl // 2}')
        t['rif'] = None
        if t['R']:
            t['rif'], rl = parse_notes(t['R'], bar, i + ' riff')
            if rl % bar or t['len'] % rl:
                fail(f'{i}: riff length {rl / bar:g} bars does not divide the song')
            t['riflen'] = rl
    # mash-ups: bars of other songs, transposed and glued
    for i in order:
        t = tunes[i]
        if not t['X']:
            continue
        bar = t['bar8'] * 2
        mel, chd, pos, ref = [], [], 0, None
        for part in t['X'].split(';'):
            f = part.split()
            m = re.fullmatch(r'(\d+)-(\d+)', f[1]) if len(f) >= 2 else None
            if not m or f[0] not in tunes or tunes[f[0]]['X']:
                fail(f'{i}: bad mash-up part "{part.strip()}"')
            s = tunes[f[0]]
            if s['bar8'] != t['bar8']:
                fail(f'{i}: {f[0]} is in a different metre')
            if s['chd'] is None:
                fail(f'{i}: {f[0]} needs a chord chart to be used in a mash-up')
            shift = int(f[2]) if len(f) > 2 else 0
            a, b = (int(m.group(1)) - 1) * bar, int(m.group(2)) * bar
            if b > s['len']:
                fail(f'{i}: {f[0]} has only {s["len"] // bar} bars')
            notes = cut(s['mel'], a, b)
            ps = [p + shift for _, _, p in notes if p is not None]
            mean = sum(ps) / max(1, len(ps))
            if ref is None:
                ref = mean
            octs = round((ref - mean) / 12) * 12
            mel += [(st + pos, d, None if p is None else p + shift + octs) for st, d, p in notes]
            chd += [(st + pos, d, (r + shift) % 12, q) for st, d, r, q in cut(s['chd'], a, b)]
            pos += b - a
        # fill any gap left by a note that started before a cut
        t['mel'], t['chd'], t['len'], t['rif'] = mel, chd, pos, None
    # write
    index = {i: n for n, i in enumerate(order)}
    lines = []
    for i in order:
        t = tunes[i]
        lines.append(f"={t['title']}|{t['bpm']}|{t['bar8']}|{t['key']}|{t['minor']}|{t['flavor']}")

        def notes_text(notes, total):
            out, pos = [], 0
            for st, d, p in notes:
                if st > pos:
                    out.append(f'R:{st - pos}')
                out.append('R:%d' % d if p is None else f'{NAMES[p % 12]}{p // 12 - 1}:{d}')
                pos = st + d
            if pos < total:
                out.append(f'R:{total - pos}')
            return ' '.join(out)
        lines.append('M ' + notes_text(t['mel'], t['len']))
        if t['chd']:
            lines.append('C ' + ' '.join(f'{NAMES[r]}{q}:{d}' for _, d, r, q in t['chd']))
        if t['rif']:
            lines.append('R ' + notes_text(t['rif'], t['riflen']))
    for tp in sorted(set(t for t, _ in tapes)):        # every tape the book writes a side for
        for side in range(2):
            ids = tapes.get((tp, side))
            if not ids or len(ids) != 5:
                fail(f'tape {tp} side {"AB"[side]} needs five songs')
            nums = []
            for x in ids:
                if re.fullmatch(r'P\d+', x):
                    nums.append(100 + int(x[1:]))
                elif x in index:
                    nums.append(index[x])
                else:
                    fail(f'tape {tp}{"AB"[side]}: unknown song {x}')
            lines.append(f'@{tp} {side} ' + ' '.join(map(str, nums)))
    blob = ('\n'.join(lines) + '\n').encode('ascii')
    return blob, tunes, order, tapes


def report(tunes, order, tapes):
    uses = {}
    for (tp, side), ids in tapes.items():
        for x in ids:
            uses.setdefault(x, set()).add(tp)
    for i in order:
        t = tunes[i]
        bars = t['len'] // (t['bar8'] * 2)
        secs = t['len'] / 4 * 60 / t['bpm']
        print(f"  {i:13s} {bars:3d} bars {secs:5.1f} s  {'chords ' if t['chd'] else 'auto   '}"
              f"{'riff ' if t['rif'] else '     '}tapes {sorted(uses.get(i, []))}  {t['title']}")


if __name__ == '__main__':
    blob, tunes, order, tapes = build()
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, 'wb').write(blob)
    report(tunes, order, tapes)
    print(f'{len(order)} songs, {len(blob)} bytes -> {OUT}')
