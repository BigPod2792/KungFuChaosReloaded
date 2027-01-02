# Kung Fu Chaos

Built on the recomp framework. **Read `..\recomp-framework\AGENTS.md` first**; it has the rules, the order of
work and the commands. This file is only what is special about this game.

- Disc: Europe (En,Fr,De), title ID 0x4D530031, XDK 5120. Repository: KungFuChaosReloaded, public, released.
- Players have v0.6.0 and older: an update is unpacked over it and must keep saves and `settings.ini`.

## Files

- `src/game.c`: title, shader hints, button pictures, callbacks
- `src/recomp_manual.c`: hooks, each with its address and why
- `src/options_menu.c`: Extras screen and Quit (menus are text files, `.fes`), captions in three languages, live
  language change, the picture's shape
- `src/shader_list.h`: written by the framework's `tools/shader-list.py`
- `art/make-pads.ps1`: draws every picture in `art/pads`
- Texture Upscaling: textures are in `.group` and `.level`; eight light beams stay as they are (`k_kept` in `game.c`)
- `PROFILING.md`: for players whose game is slow

## Button pictures of the disc

`fe_actionbuttons` (two: English and German, French), the menus' bar, `fe_controller`, `fe_controller_s`,
`fe_controller_akebono`, and `hud_wiggle1` to `3` (over a stunned fighter). No others were found by name.

## Test

`..\recomp-framework\tools\try.ps1 -Project . -Secs 125 -FreshSettings -Keys "wait:GPU fence,14,start,4,start,4,start,wait:open 'mainmenu.fes',4,down,a,6,a,6,a,6,a,6,a,6,a,6,a,8,a,8,a"`
goes from the title into a fight of four. In the main menu `up` is Quit, `up,up` Game Options; Extras is `up` in that.

Speed: compare two builds under the same file name, `kungfuchaos.exe`, in turns. `game_cpu` moved between 4 and 6 ms
for the same build, and once stood at 9 to 12 for several runs in a row without a cause being found.
