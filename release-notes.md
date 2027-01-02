A launcher builds a native Windows version of *Kung Fu Chaos* (Xbox, 2003) from **your own disc image**. No game data is included.

# New in v0.6.0

## Texture Upscaling

- New Texture Upscaling option: Off, 2x or 4x. Portraits, lettering and scenery look sharper, especially at 1440p and 4K.
- Find it in the launcher, or in the game under Game Options > Extras. It is off by default.
- Textures are upscaled on your own PC from your own disc image, the first time you start the game with the option on. This is a one time process that takes between 1-2 minutes on an average PC; slower graphics cards may take longer. This feature requires 1.5 GB of extra disk space.
- You can close the window to play right away. The rest is finished at the next start.

## Improvements

- Floors and other surfaces seen at an angle are sharper, even with Texture Upscaling off.
- The "wiggle" prompt over stunned fighters now matches your controller.
- The window shown while shaders are built now matches the launcher.

# New in v0.5.2

## Bug Fixes

- Fixed the game freezing and staying open after choosing Quit in the menu

# New in v0.5.1

- New look for the launcher.

# New in v0.5.0

## Performance Improvements

- Fixed renderer latency issues resulting in dropped frames.
- Fixed short hitches that occurred every 10 seconds.
- Fixed background shader compilation related stutters. All shaders are now precompiled the first time you start the game, which takes under a minute on most PCs, and happens again only after an update.
- Fixed original engine bugs that introduced occasional latency between button presses to improve responsiveness.

## Languages

- Play in English, French or German. The game uses your Windows language unless you choose one, in the launcher or in the game.
- A language chosen in the game shows as soon as you leave the Extras screen. Voices follow when the next scene loads.
- New menus have been translated to target language.

**Download the `KungFuChaos-…-Windows-x64.zip` file below**, not the "Source code" files.

## How to start

1. Unpack the zip somewhere you can write to, such as Documents.
2. Start `Kung Fu Chaos Reloaded.exe` and choose your disc image.
3. Wait while it builds the game, usually a few minutes. This happens once.
4. Press Play.

You need Windows 10 or 11 (64-bit), a graphics chip with Direct3D 11, about 6 GB of free space (8 GB with Texture Upscaling), and an unmodified copy of the **European** release. Other releases do not work yet.

The program is not signed, so Windows may show a "Windows protected your PC" message the first time.

## What you get

- 60 frames per second, at 480p, 1080p, 1440p or 4K
- 4:3, 16:9 and 16:10, with a wider view instead of a stretched picture
- PlayStation 5 and Xbox controllers for up to four players, with matching button icons
- windowed, borderless or full screen
- English, French and German
- an Extras screen in the game's own options, and Quit in its main menu

## Good to know

- PlayStation controllers have only been tested with simulated ones. Reports from real ones are welcome.
- Not yet tested on AMD graphics.
- Some story videos may play unevenly.

If something goes wrong, open an issue and say what the last lines of `logs\setup.log` or `logs\play.log` are. **Please do not attach game files or generated code.**

This is an unofficial fan project, not affiliated with or endorsed by Microsoft, Just Add Monsters or Ninja Theory.
