# Finding out why the game is slow

The game can record where the time of every picture goes. It is off unless you turn it on,
and it changes nothing about how the game draws or keeps time.

## For players: making a recording

1. In the launcher, choose **Open folder**. Open `settings.ini` and add two lines:

   ```
   perf=1
   perf_overlay=1
   ```

2. Play until it is slow. Press **F9** each time it feels slow. **F8** hides or shows the
   numbers in the corner.
3. Quit, and send the newest `perf_*.csv` from the `logs` folder (or the game's folder).
4. Take the two lines out again.

The file holds the processor, graphics card, driver, Windows build, screen and timings. It
has no names, folders or serial numbers.

The corner shows `FPS`, then milliseconds: `GAME` (the game's own code, which polls while it
waits and so is always high), `DRAW` (carrying out its drawing commands), `GPU`. Below:
late pictures in the last 60, the longest, and its cause.

## Reading it

```
python ..\recomp-framework\tools\perf-report.py logs/perf_X.csv
python ..\recomp-framework\tools\perf-report.py --from 70 A.csv B.csv      # side by side
```

A picture has 16.7 ms. `frame` = `hold` + `walk` + `starve` + `present`.

| What you see | It is | Look at next |
|---|---|---|
| `hold` well above 0 in most frames | fine: that is spare time | |
| `walk` near or over 16 | CPU, the renderer | `draw`, `hash`, `upload`, `compile`, `zpass`, `trap` |
| `starve` high, `game_cpu` near `frame` | CPU, the game's own code (or its waiting loops) | `RECOMP_PROFILE` |
| `starve` high, `game_cpu` low | the game is waiting: disc, sound, a lock | `gate_wait`, `apu_mmio` |
| `gpu_tail` many ms, and `hold` near 0 | graphics card | level 2, the resolution test |
| `present` many ms | Windows or the driver holds the picture back | display mode, PresentMon |
| `frame-skipped` | two frames finished together and one was never shown | `flips` is 2 |
| `frame` and the `vblanks` clock both long | the PC stopped for a moment | LatencyMon, ETW |

`gpu_span` includes the card waiting for the CPU, so it is an upper limit. `gpu_tail` is the
safer test of whether the card is behind. `render_cpu` and `game_cpu` are always near a full
core each, because both threads poll.

The window title counts the frames the game finishes; `frame` and the corner count pictures that
reach the screen. When they differ, pictures are being skipped.

The top of the file is worth reading first: the wrong card marked `<- drawing`, a clock
slower than about 100 ns a read, `ON BATTERY`, an old driver.

## Steps

1. **Baseline.** `perf=1`, 1080p, windowed, the same fight for a minute, twice. All
   shaders are built at the first start, so `compile` should stay at zero in both.
2. **CPU or graphics card.** The same at 480p and at 4K. If only `gpu_*` grows, it is pixels.
   If nothing changes, it is not the graphics card.
3. **Where on the card.** `perf=2` splits its time into opaque, blended, full-screen effects,
   small surfaces (the blur), copies and the window. `kpixels` divided by the picture's
   pixels is the overdraw. `d_wdepth` counts draws that write their own depth, which turns
   off the card's early depth test. Level 2 costs a little: do not use it for baselines.
4. **Shape and display mode.** 4:3 against 16:9 (compare `draws`, `kprims`, `walk`), then
   windowed, borderless, full screen (compare `present`).
5. **Processor cores.** The same fight on some of the cores only. On a Ryzen with two L3 groups
   use one group's mask, which the file's second line gives:
   `cmd /c start /affinity FF "" "Kung Fu Chaos Reloaded.exe"`.
6. **First-run stutter.** Look for `shader-compile`: a shader the first start did not foresee.
   `RECOMP_SHADER_NOTES=<file>` writes down each one used; the framework's `tools/shader-list.py` turns such
   files into `src/shader_list.h`.
7. **Two graphics chips.** `RECOMP_GPU_ADAPTER=1` draws on the second one.

## Going deeper

- **CPU, by function:** `RECOMP_PROFILE=out.txt`, with `RECOMP_PROFILE_START` and `_SECS`.
  It stops the threads briefly for each sample, so not together with a baseline.
- **Windows scheduling (WPA, UIforETW):** threads are named. Late pictures are events of
  provider `{6B1D5C52-3A0E-4E0B-9E57-2C6C1D1B7A31}`; without the events, `at_ms` in the CSV
  counts from the renderer's start.
- **PresentMon:** whether pictures reach the screen evenly. Needed for anything about VSync
  or variable refresh: the game cannot see that itself.
- **RenderDoc / PIX:** start `play.ps1` from it with "capture child processes", `RECOMP_PERF=2`
  for named passes. Capture a picture in a busy fight, one with the background blurred, and
  one in a menu. Use captures for what is drawn, not for timings.

The measuring is in the toolkit: `src/kernel/nv2a_perf.h` lists every column.
