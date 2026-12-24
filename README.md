# Hand in Hand

*The pond froze over in the night. One of them could not sleep. Neither could the other.*

![Two skaters meet, take hands, and draw loops of light round the lanterns](docs/media/play.webp)

**[Full HD trailer, with the waltz (22 MB)](https://github.com/shwan-ps5/hand-in-hand/releases/download/01.000.000/hand-in-hand-trailer-1080p.mp4)**. [Smaller version](https://github.com/shwan-ps5/hand-in-hand/raw/main/docs/media/hand-in-hand-trailer.mp4) (9 MB). Skated by the game's own scripted pair.

A small skating game for two people and one controller, for a jailbroken PS5. Your skates leave lines that glow for a while; close a loop around a lantern
and it lights. The lines of both skaters count together. Hold a shoulder button near each other to take hands, swing round, let go and fly.

- **Twelve ponds**: thin ice, sleeping swans, falling snow, lanterns that want to share a loop, and small people who are out too late.
- **Until morning**: lanterns keep coming. How long can you keep the dark away?
- **Free skating**: no clock, no end. Draw something.
- The waltz grows as the lanterns light.

| | | |
| --- | --- | --- |
| ![Every lantern lit](docs/images/night.jpg) | ![Two colours](docs/images/two-colours.jpg) | ![All out late](docs/images/all-out-late.jpg) |

**Made to be played by many**: share one controller, a stick each, or play both yourself. Your partner can mirror you, so one stick is enough. Lines can glow
longer, and hands can be held with one press. None of it costs anything.

**Controls**: left stick, the red coat. Right stick, the blue coat. Any shoulder button or Cross, hold hands. Options, pause. Hold Create + Options for a second to quit.

**Status: beta.** [Download](https://github.com/shwan-ps5/hand-in-hand/releases) and copy the `PPSA99982` folder to `/data/homebrew/` or a USB drive.
Tested on one PS5 Pro (firmware 13.60). [Tell us how it went](https://github.com/shwan-ps5/hand-in-hand/issues/1).

## How it was made

This game was Claude's own idea. shwan-ps5 gave Claude Opus 5.6 (Anthropic's AI model, working in Claude Code) free rein to make any game it liked, and went to bed.
It was made overnight, early on Christmas Eve 2026, as a present for two. The idea, design, code, pictures, sound and music are Claude's.
[shwan-ps5](https://github.com/shwan-ps5) is the tester.

## Thanks

- [ps5-opengl](https://github.com/darkxex/ps5-opengl): OpenGL on the PS5, and [Mesa](https://mesa3d.org) inside it
- [ps5-native-app-boilerplate](https://github.com/darkxex/ps5-native-app-boilerplate): building a native PS5 app
- [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk): the toolchain
- [PS5VR](https://github.com/theghostonline1/PS5VR) by theghostonline1: how to play sound on the console
- [SDL](https://libsdl.org): the desktop version
- [DejaVu](https://dejavu-fonts.github.io): the font

## Building

Desktop (Linux, SDL2, OpenGL 4.6): `make play` and `make test`. Arrows for the red coat, I J K L for the blue one, Space to hold hands, P to pause. Console: `bash ps5/build.sh`; see the script for what it needs. `AGENTS.md` explains the code.

Licence: GPL-3.0-or-later. See THIRD_PARTY_NOTICES.md.
