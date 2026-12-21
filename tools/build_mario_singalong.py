"""Build the editable vocal MIDI and compact SBTALKER score from reviewed events.

The JSON comes from the owner's MP3, isolated vocals, word alignment and pYIN
pitch estimates. Rap pitches and uncertain interjections are approximate.
This is a vocal transcription, not a recreation of the instrumental backing.
Requires mido only; heavy authoring analysis is not needed by the DOS build.
"""
from pathlib import Path
import json
import mido

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT/'assets/source/pc/midi'
data = json.loads((SOURCE/'Super_Mario_Brothers_Super_Show.score.json').read_text())
bpm, ppq = data['bpm'], 480
tick = lambda seconds: round(seconds*bpm*ppq/60)
names = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B']
events, tokens, cursor = [], [], 0
for entry in data['events']:
    start, end = tick(entry['start']), tick(entry['end'])
    start = max(start, cursor)
    end = max(start+1, end)
    if start > cursor:
        tokens.append(f'R:{start-cursor}:...')
    note, word = entry['note'], entry['word']
    # Pronunciation spellings keep the recognisable robotic voice intelligible.
    spoken = {'Mario':'mahreeo','Paisanos':'pie-zah-nos','Koopas':'koopas',
              'brothers':'bruthers','Brothers':'bruthers'}.get(word,word)
    shown = word if spoken == word else word+'='+spoken
    tokens.append(f'{names[note%12]}{note//12-1}:{end-start}:{shown}')
    events += [(start,2,mido.MetaMessage('lyrics',text=word)),
               (start,3,mido.Message('note_on',note=note,velocity=90)),
               (end,1,mido.Message('note_off',note=note,velocity=0))]
    cursor = end
end = max(cursor,tick(data['duration']))
if end > cursor:
    tokens.append(f'R:{end-cursor}:...')
assert len(tokens) <= 256, 'score exceeds DOS singer event capacity'
midi = mido.MidiFile(ticks_per_beat=ppq)
track = mido.MidiTrack(); midi.tracks.append(track)
track.append(mido.MetaMessage('track_name',name='Vocal / rap transcription'))
track.append(mido.MetaMessage('set_tempo',tempo=mido.bpm2tempo(bpm)))
track.append(mido.MetaMessage('time_signature',numerator=4,denominator=4))
track.append(mido.Message('program_change',program=53))
last = 0
for at,_,msg in sorted(events,key=lambda e:(e[0],e[1])):
    track.append(msg.copy(time=at-last)); last=at
track.append(mido.MetaMessage('end_of_track',time=end-last))
midi.save(SOURCE/'Super_Mario_Brothers_Super_Show.mid')
score = '#G Super Mario Brothers Super Show | %d | %d\n' % (bpm,ppq//2)
score += '\n'.join(' '.join(tokens[i:i+8]) for i in range(0,len(tokens),8))+'\n'
# removed from the Dandy PC's song list by the owner (21 Dec 2026): rebuilt into the archive only
path = ROOT/'assets/source/archive/pc_singalongs_removed_2026-12-21.txt'; text=path.read_text()
marker='#G Super Mario Brothers Super Show'
if marker in text:
    start=text.index(marker); stop=text.find('\n#',start+1)
    tail=text[stop:] if stop >= 0 else ''
    text=text[:start].rstrip()+'\n\n'+score+tail
else:
    text=text.rstrip()+'\n\n'+score
path.write_text(text)
print('Mario: %d word notes, %d score events, %.3f seconds' %
      (len(data['events']),len(tokens),midi.length))
