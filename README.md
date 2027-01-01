# Kung Fu Chaos Reloaded: unofficial PC port

A launcher that turns **your own disc image** of *Kung Fu Chaos* (Xbox, 2003) into a
native Windows game. It is a static recompilation: the program on the disc is translated
to C on your PC and compiled there.

**No game data is included**, and none will be: no disc files, no translated code, no
finished game. You need your own copy of the disc. This project is not affiliated with or
endorsed by Microsoft, Just Add Monsters or Ninja Theory. Kung Fu Chaos is a trademark of
its owner.

## What you get

- Locked 60 FPS
- Supported resolutions: 480p, 1080p, 1440p and 4K
- Supported aspect ratios: 4:3, 16:9 and 16:10
- Supported display modes: windowed, borderless and fullscreen (F11 switches any time)
- Added Extras screen in the game's own options (picture, button icons, language), and Quit in its main menu
- English, French and German, chosen in the launcher or in the game
- Short input delay: a press shows one or two pictures sooner than in earlier versions
- Native support for PlayStation 5 and Xbox controllers for up to four players with matching button icons

## Playing

You need:

- Windows 10 or 11, 64-bit
- GPU with Direct3D 11 (feature level 11.0) support
- An unmodified copy of the **European** release (English, French, German): a disc image
  (`.iso`) or a folder with its files; other regions have not been tested
- Around 6 GB of free space

Then:

1. Unpack the release somewhere you can write to, such as Documents.
2. Start `Kung Fu Chaos Reloaded.exe` and choose your disc image, or drop the image or the
   folder on the window.
3. Wait for setup, which builds the game. It took about five minutes on an 8-core laptop.
4. Press Play.

The release brings the build tools along, so setup needs no internet connection. Everything
stays in the launcher's folder: saves in `saves`, settings in `settings.ini`, logs in `logs`.
Delete the folder to remove it all. Nothing about you or your disc is sent anywhere.

The first start builds every shader the game needs, with a progress bar: well under a minute on
most PCs, a minute or so on older ones. It happens once, and again after an update, so that
the game never has to stop for it while you play.

It also works from [RecompLauncher](https://recomplauncher.com), which does the setup, shows
the settings and backs up the saves. Then everything is in its data folder for the game.

| Xbox | Keyboard |
| --- | --- |
| Left stick / D-pad / right stick | W A S D / arrows / I J K L |
| A, B, X, Y | Z, X, C, V |
| Start, Back | Enter, Backspace |
| Triggers | 1, 3 |
| White, Black | Q, E |

Controllers can be plugged in at any time; the first one is player 1, and the keyboard always
plays along with it.

| OG Xbox | Modern Xbox | PlayStation |
| --- | --- | --- |
| A, B, X, Y | A, B, X, Y | Cross, Circle, Square, Triangle |
| White, Black | LB, RB | L1, R1 |
| Left, right trigger | LT, RT | L2, R2 |
| Start, Back | Menu, View | Options, Create |

The button icons follow player 1's controller. To choose them yourself, for example for an
original Xbox pad on an adapter, use Button icons in the launcher or in Game Options > Extras.
The language follows Windows unless you choose one. Chosen in the game, it shows as soon as you leave
the Extras screen; voices follow when the next scene loads.

PlayStation 4 pads work the same way but are not officially supported.

## State

Playable, with work left. Tested on NVIDIA and Intel graphics; not yet on AMD.

- PlayStation pads were tested with simulated controllers only; reports from real ones are welcome
- Some story videos may play unevenly

If setup fails, `logs\setup.log` in the launcher's folder says why. If the game stops,
look in `logs\play.log`. **Do not attach game files or generated code to an issue.**

## Building it yourself

You need git, CMake, Python 3 with `capstone`, Visual Studio 2022 or
[llvm-mingw](https://github.com/mstorsjo/llvm-mingw), and SDL2: unpack `SDL2-devel-2.32.10-VC.zip` from
[its releases](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10) as `..\sdl2`.

```powershell
.\get-toolkit.ps1                       # xboxrecomp, patched, next to this folder
python -m venv ..\xboxrecomp\.venv
..\xboxrecomp\.venv\Scripts\python -m pip install capstone
# unpack your disc image into .\game, for example:
Push-Location ..\xboxrecomp
.venv\Scripts\python -m tools.xiso unpack <your.iso> -o ..\KungFuChaosReloaded\game
Pop-Location
.\regen.ps1                             # disc program to C
cmake -S . -B build
cmake --build build --config Release
.\play.ps1
```

`package.ps1 -Zip` makes the release for players; the workflow in `.github`
does the same for every tag like `v1.2.3`. Without a window, `"Kung Fu Chaos Reloaded.exe" --setup --game=<copy>` sets
the game up and `--play` starts it.

| Path | |
| --- | --- |
| `launcher\` | the launcher (C#, built with the compiler that is part of Windows) |
| `src\` | hand-written game code: start-up, hooks, menu additions |
| `art\` | the button icons and pad pictures, and the script that draws them |
| `recomplauncher.json` | how RecompLauncher sets up, starts and configures the game |
| `toolkit.patch` | changes to xboxrecomp: the Direct3D 11 renderer and fixes |
| `game\`, `analysis\`, `src\recomp\gen\` | made from your disc; ignored by git, never to be committed |

## Credits

Built on [xboxrecomp](https://github.com/sp00nznet/xboxrecomp) by sp00nz and contributors,
which includes code from [xemu](https://github.com/xemu-project/xemu). See
[THIRD-PARTY.md](THIRD-PARTY.md).

## Licence

The code of this port is under the [MIT licence](LICENSE). That does not cover:

- the game itself, its name and its characters, which belong to their owners
- the BigPod Recomps logo and the launcher icon (`launcher\logo.png`, `icon.png`, `launcher.ico`)
- other people's software, including the parts of xboxrecomp that come from xemu and are under
  the LGPL, and the changes to those parts in `toolkit.patch`; see [THIRD-PARTY.md](THIRD-PARTY.md)
