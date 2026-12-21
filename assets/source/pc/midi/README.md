Dandy PC sing-along source material

Saved_By_The_Bell.mid was supplied by the owner. Its vocal track is used for the
sing-along; lyrics were supplied in the chat. No lyrics were present in the MIDI.
`tools/import_sbaitso_midi.py` imports its timing and maps the supplied words.
Near-simultaneous harmony attacks are reduced to one upper note for the solo voice.
The score preserves the complete 55.5-second timeline, including silent sections.

Only compact text scores enter XMAS.DAT. Original MIDI/audio and rendered review
WAV files are not loaded or streamed by the DOS program. Live singing uses the
existing SBTALKER capture driver with pitch shifting and WSOLA time fitting.

Super_Mario_Brothers_Super_Show.mid is a vocal/rap MIDI transcription of the
owner-supplied MP3 (59.136 seconds), with MIDI lyric events. It is not a full
instrumental arrangement. Word timing came from isolated vocals and local
speech recognition; pitches are estimated with pYIN. Rap pitch and sampled
interjections are approximate and the editable score JSON records that limit.
`tools/build_mario_singalong.py` rebuilds both MIDI and text from the JSON.
The original MP3 remains at the supplied Desktop path; its SHA-256 is in JSON.

21 December 2026: the owner removed both songs from the Dandy PC's song list.
Their scores now live in assets/source/archive/pc_singalongs_removed_2026-12-21.txt,
which is where both tools write; they are not in pc.txt or on the floppy.
