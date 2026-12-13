# roms

Anything dropped in here is built into the program: on to the floppy image if it fits,
and always into the web bundle the GitHub Pages site serves.

The console takes a file by what is inside it, not what it is called: any file whose
first four bytes are `NES\x1a` is offered in the Dandy Entertainment System menu, under
its own name, alongside the four built-in games.  Up to eight at a time.

DOS sees short names, so a file called `Something Long.nes` appears as `SOMETH~1`.
Give it an 8.3 name if you want the menu to read well.

A holiday patch lives beside its cartridge as `NAME.IPS` and is applied when the
cartridge loads, so the mod is kept as a patch rather than a second copy of the game.
A skin - our own colour map, in `assets/source/nes/skins/` - is matched by file name.

Whatever is put here is published: it goes into the repository and on to the public web
page, where anyone can download it.
