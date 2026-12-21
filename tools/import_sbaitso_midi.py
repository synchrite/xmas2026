"""Convert the supplied vocal MIDI track to the Dandy PC's compact sing score.

Requires mido. No synthesized audio or accompaniment is bundled; SBTALKER sings
the selected vocal track at runtime. The source MIDI contains no lyric events.
"""
from pathlib import Path
import argparse
import mido

def convert(path):
    midi = mido.MidiFile(path)
    tempos = {m.tempo for t in midi.tracks for m in t if m.type == 'set_tempo'}
    assert len(tempos) == 1, 'This importer expects a constant-tempo vocal score'
    bpm = round(mido.tempo2bpm(tempos.pop()))
    tracks = [t for t in midi.tracks if 'vocal' in t.name.lower()]
    assert len(tracks) == 1, 'Select one unambiguous vocal melody track'
    active, notes, tick = {}, [], 0
    for msg in tracks[0]:
        tick += msg.time
        if msg.type == 'note_on' and msg.velocity:
            active[msg.channel, msg.note] = tick
        elif msg.type == 'note_off' or (msg.type == 'note_on' and not msg.velocity):
            start = active.pop((msg.channel, msg.note), None)
            if start is not None:
                notes.append((start, tick-start, msg.note))
    assert not active
    # The vocal track has one two-note harmony attack. A single voice takes
    # the upper melody note; preserve every distinct attack time.
    by_start = {}
    for note in notes:
        if note[0] not in by_start or note[2] > by_start[note[0]][2]:
            by_start[note[0]] = note
    notes = sorted(by_start.values())
    solo = []
    for n in notes:
        if solo and n[0]-solo[-1][0] <= 24:
            old = solo[-1]
            pitch = max(old[2], n[2])
            solo[-1] = (old[0], max(old[0]+old[1], n[0]+n[1])-old[0], pitch)
        else:
            solo.append(n)
    notes = solo
    end = max(sum(m.time for m in t) for t in midi.tracks)
    phrases = [
        (0, "When I wake up in the morn-=morn ing=ing And the a-=uh larm=larm gives out a warn-=worn ing=ing And_I don't think I'll ever make it on time"),
        (19, "By the time I grab my books And I give my-=my self=self a look I'm_at the cor-=kor ner=ner just_in time to_see the bus fly by"),
        (31.8, "It's all-=all right 'cause=coz I'm saved by the bell-=bell -=ell -=ell -=ell -=ell"),
        (51, "If the teach-=teech er=er pops a test-=test -=est I know I'm in a mess-=mess -=ess -=ess -=ess And_my dog ate all my home-=home work=work last night"),
        (67, "Ri-=ry ding=ding low in my chair-=chair -=air She won't know that I'm there-=thair -=air If_I can hand it_in to-=tuh mor-=more row=row it_will be all-=all right"),
        (79.8, "It's all-=all right 'cause=coz I'm saved by the bell-=bell -=ell -=ell -=ell -=ell"),
        (115, "'cause=coz I'm saved by the bell-=bell -=ell -=ell -=ell"),
        (124, "'cause=coz I'm saved by the bell-=bell -=ell -=ell -=ell"),
        (132, "'cause=coz I'm saved by the bell-=bell -=ell -=ell -=ell -=ell"),
    ]
    words = []
    for j, (beat, lyric) in enumerate(phrases):
        stop = phrases[j+1][0] if j+1 < len(phrases) else 999
        count = sum(beat <= n[0]/midi.ticks_per_beat < stop for n in notes)
        syllables = lyric.split()
        assert len(syllables) == count, (j, count, len(syllables))
        words.extend(syllables)
    tokens = [f'R:{notes[0][0]}:...'] if notes[0][0] else []
    names = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
    for i, (start, length, note) in enumerate(notes):
        span = (notes[i+1][0] if i+1 < len(notes) else start+length)-start
        assert span > 0
        word = words[i]
        tokens.append(f'{names[note%12]}{note//12-1}:{span}:{word}:{min(span,length)}')
    tail = end-(notes[-1][0]+notes[-1][1])
    if tail > 0:
        tokens.append(f'R:{tail}:...')
    # Header's third field is timing units per eighth note; old songs default to 1.
    text = f'#G Saved by the Bell | {bpm} | {midi.ticks_per_beat//2}\n'
    text += '\n'.join(' '.join(tokens[i:i+8]) for i in range(0,len(tokens),8))+'\n'
    return text, len(notes), midi.length

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('midi', type=Path)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    text, count, seconds = convert(args.midi)
    if args.write:
        # removed from the Dandy PC's song list by the owner (21 Dec 2026): rebuilt into the archive only
        dest = Path(__file__).resolve().parents[1]/'assets/source/archive/pc_singalongs_removed_2026-12-21.txt'
        old = dest.read_text(encoding='utf8')
        marker = '#G Saved by the Bell'
        if marker in old:
            start = old.index(marker); end = old.find('\n#', start+1)
            tail = old[end:] if end >= 0 else ''
            old = old[:start].rstrip()+'\n\n'+text+tail
        else:
            old = old.rstrip()+'\n\n'+text
        dest.write_text(old,encoding='utf8')
    else:
        print(text)
    print(f'# {count} melody notes, {seconds:.3f} seconds; no lyrics in source MIDI')
