# AGENTS.md: Hand in Hand (for AI assistants)
Two skaters, one pond, a night. C++17, OpenGL 4.6; PS5 through ps5-opengl, desktop through SDL2. Title id PPSA99982 (check the catalog is still free of it before a release).
- core/pond.*: the rules, platform-free. Lines of both skaters are painted on a 320 x 180 grid; a flood from each unlit lantern that cannot reach the edge = a closed loop. Groups need one loop; a swan inside spoils it. core/levels.inc: the ponds, each with rings (loops that solve it: the hint, the bot and the tests use them).
- core/bot.h: skates the rings, one half each; `alone` = one skater. Tests: every pond at 41, 60 and 120 Hz, and by one person with one stick and long lines.
- game/main.cpp: screens, input (left stick red, right stick blue, second pad if signed in), modes Story, Endless ("Until morning"), Free. game/waltz.h: the music, grows with the lights. game/sound.*: every sound is synthesised.
- render/: the pond is one full-screen shader (light, thin ice, aurora, scratches that stay); everything else one batch, ONE draw call.
Commands: `make play`, `make test`, `bash ps5/build.sh` (dev, logs to this PC), `bash ps5/release.sh` (no network code), `bash tools/art.sh`.
Look at it: `./build/hand --pond N --bot --shot SECONDS out.ppm`, `--screen intro|title|ponds|options|how|endless|free|ending|icon`.
Self-test on the console (dev builds): a file auto.txt in assets/ plays everything silently with the bot and quits, saving nothing. DELETE it afterwards.
Rules: nothing goes to a repo or the catalog without the user's go. No private paths or addresses in the repo.
