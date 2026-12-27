"""Brings a new version of KATMAI from wings-editor onto disk 2.

    python tools/katmai/export.py [WINGS-EDITOR FOLDER] [--no-pack] [--force]

The game is developed in wings-editor (games/katmai there). This project only holds a built copy,
tools/katmai/KATMAI.NES, and nothing here follows that work by itself: disk 2 changes when this is run.

It builds the ROM, plays the game's recorded playthrough in KATMAI.EXE's machine next to wings-editor's
own emulator (memory and every picture must be the same), copies the ROM here, writes SOURCE.txt and
packs disk 2 again (tools/package.py; disk 1 and the web bundle are left as they are). It commits nothing.

The folder: the argument, else the KATMAI_SRC variable, else ../wings-editor-katmai, else ../wings-editor.
Needs that folder's build/cli/wings2.exe (or wings2 on the PATH) and zig for the comparison.
--no-pack: do not pack the disks.  --force: go on though the comparison could not be made or the ROM is the same.
"""
import datetime, hashlib, json, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, 'build', 'katmai')


def run(cmd, **k):
    return subprocess.run(cmd, capture_output=True, text=True, **k)


def stop(msg):
    print('export stopped: ' + msg)
    sys.exit(1)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    flags = {a for a in sys.argv[1:] if a.startswith('--')}
    if flags - {'--no-pack', '--force'}: stop('unknown option %s' % ' '.join(sorted(flags - {'--no-pack', '--force'})))
    up = os.path.dirname(ROOT)
    places = args[:1] or [os.environ.get('KATMAI_SRC'), os.path.join(up, 'wings-editor-katmai'), os.path.join(up, 'wings-editor')]
    src = next((os.path.abspath(p) for p in places if p and os.path.isfile(os.path.join(p, 'games', 'katmai', 'game.json'))), None)
    if not src: stop('no wings-editor folder with games/katmai (looked in: %s)' % ', '.join(p for p in places if p))
    game = os.path.join(src, 'games', 'katmai')
    wings2 = os.path.join(src, 'build', 'cli', 'wings2.exe')
    if not os.path.isfile(wings2): wings2 = shutil.which('wings2')
    if not wings2: stop('no wings2: build it in %s (build/cli/wings2.exe)' % src)
    os.makedirs(OUT, exist_ok=True)

    commit = run(['git', '-C', src, 'rev-parse', '--short', 'HEAD']).stdout.strip() or 'unknown'
    dirty = bool(run(['git', '-C', src, 'status', '--porcelain', '--', 'games/katmai', 'engine', 'src/app/wings2']).stdout.strip())
    print('from %s at %s%s' % (src, commit, ', with changes not committed there' if dirty else ''))

    r = run([wings2, 'check', game])
    if r.returncode: stop('wings2 check:\n' + r.stdout + r.stderr)
    rom = os.path.join(OUT, 'KATMAI.NES')
    r = run([wings2, 'build', game, '-o', rom])
    if r.returncode or not os.path.isfile(rom): stop('wings2 build:\n' + r.stdout + r.stderr)
    data = open(rom, 'rb').read()
    print(r.stdout.strip().splitlines()[-1].replace(rom, 'KATMAI.NES'))
    if data[:4] != b'NES\x1a' or (data[6] >> 4 | data[7] & 0xF0) != 4: stop('the ROM is not cartridge type 4 (MMC3), which is all KATMAI.EXE plays')

    # the recorded playthrough: does it still get to the last area, and does KATMAI.EXE's machine play it as agnes does?
    play = os.path.join(game, 'tools', 'play.txt')
    lines = []
    if os.path.isfile(play):
        text = open(play).read().strip()
        frames = max(int(n) for n in re.findall(r'-(\d+)', text)) + 120
        areas = json.load(open(os.path.join(game, 'game.json')))['areas']
        watch = [x for f in range(120, frames, 120) for x in ('--watch', '%d:cur_area,lives,score' % f)]
        r = run([wings2, 'run', game, '--frames', str(frames), '--input', text, '--json'] + watch)
        try:
            w = json.loads(r.stdout.strip().splitlines()[-1])['watched']
            seen = [areas[x['cur_area']] for x in w if x['cur_area'] < len(areas)]
            order = [a for i, a in enumerate(seen) if not i or seen[i - 1] != a]
            lines.append('recorded playthrough (%d frames): %s; lives in the last area %s, highest score %d' % (frames, ' > '.join(order), min([x['lives'] for x in w if areas[min(x['cur_area'], len(areas) - 1)] == areas[-1]] or ['-']), max(x['score'] for x in w)))
            if areas[-1] not in seen: lines.append('WARNING: it never reaches the last area ("%s"): the recording is older than the game. Make a new one in wings-editor (games/katmai/tools/solve.cpp).' % areas[-1])
        except Exception:
            lines.append('WARNING: the recorded playthrough could not be replayed: ' + (r.stdout + r.stderr).strip()[-200:])
        zig = shutil.which('zig'); agnes = os.path.join(src, 'src', 'app', 'wings2', 'agnes'); cmp_exe = os.path.join(OUT, 'compare.exe')
        if zig:
            r = run([zig, 'cc', '-O2', '-w', '-DNES_TEST', '-DNES_COUNT', '-fno-strict-aliasing', '-I' + agnes, '-o', cmp_exe,
                     os.path.join(HERE, 'test', 'compare.c'), os.path.join(HERE, 'nes.c'), os.path.join(agnes, 'agnes_apu.c')])
            if r.returncode: stop('the comparison does not build:\n' + r.stderr[-1500:])
            r = run([cmp_exe, 'play', rom, play, str(frames)])
            first = next((l for l in r.stdout.splitlines() if l.startswith('play:')), r.stdout.strip()[-300:])
            if r.returncode: stop('KATMAI.EXE\'s machine does not play this ROM as wings-editor\'s emulator does:\n' + r.stdout[-1500:] + '\nNothing was copied.')
            lines.append('compared with agnes: ' + first[6:])
            lines += [l for l in r.stdout.splitlines() if l.startswith('at the end')]
        elif '--force' not in flags: stop('zig is not on the PATH, so the ROM could not be compared (--force exports it unchecked)')
        else: lines.append('WARNING: not compared with agnes (no zig)')
    elif '--force' not in flags: stop('games/katmai/tools/play.txt is missing, so nothing could be checked (--force exports it unchecked)')
    else: lines.append('WARNING: no recorded playthrough: nothing was checked')
    for l in lines: print(l)

    dest = os.path.join(HERE, 'KATMAI.NES')
    same = os.path.isfile(dest) and open(dest, 'rb').read() == data
    sha = hashlib.sha256(data).hexdigest()
    note = ['KATMAI.NES in this folder', '=========================', '',
            'Built from wings-editor, games/katmai, commit %s%s.' % (commit, ' plus changes not committed there' if dirty else ''),
            'Exported %s by tools/katmai/export.py.' % datetime.date.today().isoformat(),
            '%d bytes, SHA-256 %s' % (len(data), sha), ''] + lines + ['']
    if same:
        old = os.path.join(HERE, 'SOURCE.txt')
        if os.path.isfile(old) and sha in open(old).read() and '--force' not in flags:
            print('The ROM is the one already here: nothing to export.'); return
        print('The ROM is the one already here.')
    else:
        shutil.copyfile(rom, dest); print('copied to tools/katmai/KATMAI.NES (%d bytes)' % len(data))
    open(os.path.join(HERE, 'SOURCE.txt'), 'w', newline='\n').write('\n'.join(note))
    if '--no-pack' in flags or (same and '--force' not in flags):
        print('Disks not packed again.'); return
    # Only disk 2 changes. package.py also packs disk 1 and the web bundle again, from whatever is in dist/, which may be
    # older than the source: those are put back as they were (unless they had changes of their own before this ran).
    web = ['docs/xmas.jsdos', 'docs/XMAS2026.IMG', 'docs/index.html']
    was = run(['git', '-C', ROOT, 'status', '--porcelain', '--'] + web).stdout
    r = run([sys.executable, os.path.join(ROOT, 'tools', 'package.py')], cwd=ROOT)
    if r.returncode: stop('tools/package.py:\n' + (r.stdout + r.stderr)[-1500:])
    for l in r.stdout.splitlines():
        if 'boot and content disk' in l or l.startswith('floppy image'): print(l)
    back = [f for f in web if f not in was]
    if back:
        run(['git', '-C', ROOT, 'checkout', '--'] + back)
        if 'docs/index.html' in back: run([sys.executable, os.path.join(ROOT, 'tools', 'readme_page.py')], cwd=ROOT)      # the manual on the page follows README.md
    print('Done. Not committed: look at `git status`; docs/DANDYADD.IMG goes with tools/katmai in one commit.')


if __name__ == '__main__':
    main()
