# XMAS 2026 — Operator's Manual

An interactive Christmas program for MS-DOS: an animated Seattle waterfront at night, then a
1980s living room where everything can be clicked.

**Run it in your browser:** https://synchrite.github.io/xmas2026/
**Phone version (HTML5):** https://synchrite.github.io/xmas2026-web/

---

## 1. System requirements

| Item | Requirement |
|---|---|
| CPU | Pentium 200 MHz |
| Memory | 32 MB RAM |
| Operating system | MS-DOS 6.2, or none: disk 2 boots FreeDOS |
| Media | One 1.44 MB floppy disk; disk 2 (optional) is a boot disk with extra tunes and the game KATMAI |
| Video | VESA SVGA, 800×600, 256 colours (VGA and EGA modes also provided) |
| Sound | Sound Blaster 16 or compatible; optional MPU-401 MIDI synth (SC-55, MT-32, XG) |
| Input | Mouse and keyboard (keyboard alone also works) |

## 2. Starting the program

### 2.1 In a web browser
1. Open https://synchrite.github.io/xmas2026/.
2. Tap or click **TAP TO START**. Sound begins only after this tap.
3. Wait about 15 seconds while the floppy loads.

On a phone, use the buttons under the picture. A game pad appears for the games.

A game controller works too, once the page has been started and a button on it pressed:

| Controller | Action |
|---|---|
| Cross, left stick | Arrow keys |
| Right stick, right trigger | Move the pointer, click |
| A, B, X, Y | Space, Z, E, fireworks (F) |
| LB, RB, LT, left stick press | Saucer rescue (R), car race or stereo (D), boat race (B), Katmai (K) |
| Start, Back | Enter, Esc |

The page fits the emulated PC's speed to the computer: if the sound falls behind, the speed comes down within a few seconds (the status line then says "at speed N, fitted to this device") and goes back up when there is room. TURBO halves it by hand. `?speed=30000` in the address sets the top speed; `?fit=0` turns the fitting off.

### 2.2 On a real PC
1. Download [`XMAS2026.IMG`](docs/XMAS2026.IMG) and write it to a 1.44 MB floppy
   (Rufus, WinImage or `dd`).
2. Boot DOS, insert the disk, type `A:` then `XMAS`.
   Without DOS: write [`DANDYADD.IMG`](docs/DANDYADD.IMG) to a second floppy and start the computer from it (disk 2). It loads FreeDOS, memory and mouse drivers, asks for disk 1 and runs it
   (from B: by itself on a two-drive machine). Sound settings are the `SET BLASTER` line in its `AUTOEXEC.BAT`.
3. Optional: run `INSTALL.BAT` to copy the program to `C:\XMAS2026`.
4. The first start opens the setup screen. Choose video mode, sound card and music device.

### 2.3 Command-line switches
| Switch | Effect |
|---|---|
| `XMAS /SETUP` | Reopen the setup screen |
| `XMAS /S` | Screen-saver mode: any key or mouse movement exits |
| `XMAS /SCRIPT file` | Play timed input from a file and save screenshots (testing) |
| `XMAS /PERF` | Write frame timings to `PERF.CSV` |

`XMAS.SCR` on the disk runs the program as a Windows 95/98 screen saver.

### 2.4 KATMAI, the game on disk 2
Disk 2 also holds *KATMAI: NINE LIVES TO MIDNIGHT*, a game of its own: a cartridge for the 8-bit console (`KATMAI.NES`, made with
Wings Editor) and a player for it (`KATMAI.EXE`). Old Caw the raven has broken the star of the Space Needle; Katmai flies over a map
of the town on an owl's back, picks one of seven numbered places and fetches the five pieces. For one or two players: the second
player's START brings a grey cat in beside Katmai in any place (not on the map).

| | |
|---|---|
| Start | Press K when the boot disk asks for disk 1, or type `KATMAI` at the DOS prompt with disk 2 in the drive |
| Keys | Arrows move; X or Alt jumps (A); Z or Ctrl swipes, held it runs (B); Enter is START; Tab is SELECT; Esc leaves |
| Second player | W A S D move; G jumps; F swipes and runs; T is START (joins). Player 1 can use the right-hand Alt and Ctrl |
| Switches | `/Q` no sound, `/13` the plain 320x200 picture if the monitor does not take 256x240 |
| Needs | VGA; a Pentium for full speed; a Sound Blaster (the `BLASTER` variable) for sound |
| Saved game | `KATMAI.SAV` on the disk, written when leaving and on the map |

It is not in the web version and not on disk 1. Tested in DOSBox-X only.

## 3. The opening scene

The waterfront plays on its own with music, Santa's sleigh, boats, traffic, an aurora,
stars and fireworks from the Space Needle.

**Press Enter to go inside.** Nothing else leaves this scene.

The scene reads the date from DOS: the line along the foot counts the days to Christmas, Santa drops twice the presents
on Christmas Eve and Christmas Day, and the Space Needle fires by itself when midnight brings Christmas in.

Click or tap anything in the picture: the tree, its star, the moon, Santa, the plane, the
Needle, the Kingdome, the ferry, the small boats, the water, the sky. Each answers.

### 3.1 Scene keys
| Key | Function |
|---|---|
| Enter | Go inside |
| F | Fireworks now |
| X | Fireworks off |
| M | Next song |
| S | Screen saver: the tree and text go, and the scene plays its games by itself, in turn (see below) |
| C | Tree on / off |
| A | Aurora on / off |
| N | Snow on / off. It falls by itself on Christmas Day |
| T | Text on / off |
| O | Show all keys on screen |

### 3.2 Games in the opening scene
Press the key again to quit a game. One game at a time: another game's key does nothing while one runs, nor while the
sleigh is coming down after K, nor while the closing camera show is on its way or panned up to the sky.

| Key | Game | Controls |
|---|---|---|
| G | Aim fireworks | Mouse aims; click or Space fires. Hit the moon or the plane. A rocket bursting anywhere near the team, or on the sleigh, scares off the nearest reindeer to its own hiding place. When the last reindeer goes, the sleigh glides away into the side of Mt Rainier and Santa parachutes onto a Christmas boat |
| R | Saucer rescue | Nobody shoots the sleigh. With the team flying, five elves bail out of it as it crosses the town; with the sleigh down on Mt Rainier, the elves come down with its pieces. They parachute onto roofs. The Needle's saucer flies with the arrows or W A S D; hover over a roof to beam people up. E (or Tab) takes the saucer behind the front towers or out in front of them, down to the shore and over the bay. With the sleigh down, carry the elves and pieces to the flashing pier (out in front): the elves build it again, and after the 4th lot it rises with Santa and the reindeer come home. Click (or tap): a beam to exactly that spot; Space: a beam across the whole screen the way you last flew. Right-click: a mortar shell that bursts at that spot; Z: a mortar lobbed upwards. 4 levels |
| D | Car race | → faster, ← slower, ↑ ↓ change lane. 3 heats. Shortcut: now and then a tunnel mouth stands in the inner (upper) lane, marked by a flashing arrow; drive into it and you come out on the upper deck of the Alaskan Way Viaduct, faster and free of traffic, to a Mario Kart bonus tune (Koopa Beach), and a ramp brings you down at its far end |
| B | Boat race | ← → choose a boat, Space to start. Space turbo, ↑ ↓ tilt in the air, Z roll. 3 heats |
| K | Play as Katmai the cat | Sends all six reindeer off at once and crashes the sleigh into Mt Rainier, then starts. With the sleigh down, a flashing box asks for her: press K or click it. Arrows fly; collect Santa and the sleigh, then find each hidden reindeer (gold markers show those in view, arrows at the sides point to the rest) and fly up to it or drop a cookie with Space. W A S D fly too. Leaving and starting again keeps what is already saved |

Move the mouse and a grid of icons appears in the bottom right corner: what is on and off (a red cross), which game is running; click one for its key.
In the games R and K, flying against either side of the screen scrolls the town that way.
Santa now and then drops a present: click it while it falls for a bonus, before a seagull takes it or it lands in the bay.

The best time or score of each game is kept in `XMAS.CFG` and shown when that game starts.

### 3.3 Screen saver
S, or the scene left alone (a whole title song, or 5 minutes), or `XMAS /S`, turns on the screen saver. It plays the games
itself, one at a time with a short quiet look at the town between: the car race, aiming fireworks (at the team, the plane and
the moon), Katmai saving Christmas (if the sleigh is still flying, the whole team bolts first), the boat race and the saucer
rescue (which builds the sleigh again if it is down). The music stays the screen saver's own round of tunes. Any key or the
mouse ends the screen saver and the game it was playing, as before; a game's own key (G R D B K) ends it and starts that
game for you.

## 4. The living room

Click anything. The pointer changes to a hand over things that respond.

### 4.1 Room keys
| Key | Function |
|---|---|
| C | Dandy PC |
| D | Cassette deck |
| T | Tape rack |
| Esc / F10 | Close a close-up, or open the menu |

### 4.2 Things to click
| Object | Action |
|---|---|
| Fireplace | Stoke the fire |
| Window | Open the sashes; snow blows in. Now and then a cardinal or a squirrel comes in: it swaps a wall picture for its own photo, the cardinal pecks a bauble and the squirrel eats some of the cat's snacks, it leaves a cassette and the cat chases it out |
| Tree | Change the lights; each ornament does something |
| Treetop star | Star power: the lights flash in colours |
| Wall cards and pictures | Knock down; click on the floor to hang back up |
| TV | Change channel (28 channels) |
| Game console and controller | Power on; play |
| Presents | Open: the Dandy PC, the SANTA BRO cartridge, cat treats, a surprise |
| The cat | Wake her; she can be fed, dressed and sent into the box. Fed, she eats from the bag before she runs off |
| The cat's brush | On the carpet between the hearth and her rug. Click it, then move it over her while she sleeps. Click away from her, or right-click, to put it back |
| Santa's cookies | On the hearth. Click to nibble one. On Christmas Day he has been, and has left a note |

### 4.3 Cassette deck and tapes
- **T** opens the rack. Click a tape to load it.
- **D** opens the deck: Play, Pause, Stop, Rewind, Fast-forward, Eject; bass, treble, balance and
  volume knobs.
- The tape's insert card lists its tracks. Click a title to wind to it.
- A tape turns over by itself at the end of a side.
- The XMAS TALK tape speaks; its words appear on the Dandy PC's screen. Side A has A Visit from St. Nicholas, side B two stories.
- SECRET BONUS appears in the rack once the cassette a visitor leaves on the carpet is clicked (until the program is closed).

### 4.4 Game console (4-in-1 cartridge)
| Game | Notes |
|---|---|
| SANTA BRO | Platformer, 10 levels. Keys 1–9, 0 on a title card choose a level |
| Catch the Presents | Cannot be lost |
| Build a Snowman | Cannot be lost |
| Jingle Keys | Cannot be lost |

Controls: arrows, Z, X, Enter. Enter pauses.

## 5. The Dandy PC

Open it from its present under the tree, then click it or press **C**. All keys on the
drawn keyboard can be clicked. Esc or the power button closes it.

### 5.1 Disks
| Key | Disk | Function |
|---|---|---|
| 1 | Poems | Five poems, read aloud by Dr. Sbaitso |
| 2 | Stories | Three stories, read aloud |
| 3 | Dandy Paint | Paint with the mouse. `[` `]` change the brush |
| 4 | Sing with Dr. Sbaitso | Sing-alongs, with the words highlighted |
| 5 | Letter to Santa | Type a letter. F2 prints, F3 mails it, F4 switches to a letter to anyone |
| 6 | Zak McSanta | Point-and-click adventure for young children |
| I | Import | Load extra content from a disk into memory (see 5.3) |
| M | Manual | The machine's owner's manual |

While a poem or story is read, **S** stops or restarts the voice.

### 5.2 Printing
- On a real PC the letter goes to LPT1 and is saved as `LETTER.TXT`.
- In the browser, **Print** opens the browser's print window (or Save as PDF).

### 5.3 Importing content
Press **I**, insert a content disk, choose **A**, **B** or **F** (current folder).
Loaded items stay in memory until the program exits.

| File | Use |
|---|---|
| `.MOD` | ProTracker music |
| `.MID` | MIDI music |
| `GIFT2.DAT` | The extra tunes on disk 2 (`DANDYADD.IMG`) |
| `.DTV` | Animations for the living-room TV |
| `.DGA` | Adventure games for the Dandy PC |

Details: [docs/CONTENT_IMPORT.md](docs/CONTENT_IMPORT.md).

## 6. Menu and settings

**Esc** (or F10) opens the menu. Arrow keys and Enter, or the mouse.

| Item | Function |
|---|---|
| Graphics mode | SVGA 800×600, VGA 320×200, EGA 640×350 |
| Sound | Sound Blaster port, IRQ and DMA; tape music on FM, General MIDI (SC-55), MT-32 or XG |
| Mouse | Mouse driver, or arrow keys with Enter/Space to click |
| Screenshot | Saves `XMASnnnn.BMP` |
| Reset / Quit | Restart or exit |

Settings are saved in `XMAS.CFG` next to the program.

## 7. Other pages

| Page | Use |
|---|---|
| [Song player](https://synchrite.github.io/xmas2026/player.html) | Play every tape in the browser |
| [Tune test](https://synchrite.github.io/xmas2026/tunes.html) | Hear tunes on AdLib, Sound Blaster, SC-55 or MT-32 |
| [Disk image](docs/XMAS2026.IMG) | The 1.44 MB floppy |
| [Second disk](docs/DANDYADD.IMG) | FreeDOS boot disk, extra tunes and content, the game KATMAI |

## 8. Building from source

Requires DJGPP (`C:\djgpp`) and Python 3 with Pillow and numpy.

```sh
sh build.sh              # convert art and compile
sh build.sh --no-assets  # compile only
```

Output goes to `dist/`, and the web version to `docs/`. Full specification:
[docs/SPEC.md](docs/SPEC.md).
