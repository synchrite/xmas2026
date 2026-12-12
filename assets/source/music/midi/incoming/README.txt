Drop MIDI files to be arranged for the tapes here.

  python tools/xm/xmasify.py --inspect assets/source/music/midi/incoming/FILE.mid

shows what is in a file.  Then copy a settings file in tools/xm/tunes, point "source" at the
MIDI, and run  python tools/xm/xmasify.py tools/xm/tunes/NAME.json  (see docs/XM_TUNES.md).
Only public-domain tunes or the owner's own may ship: the repository is public.
