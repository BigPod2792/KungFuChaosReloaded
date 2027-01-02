# Third-party software

## In the release

**xboxrecomp** (`toolkit\`), https://github.com/sp00nznet/xboxrecomp, MIT licence,
Copyright (c) 2026 sp00nz. Changed for this port; the changes are in the `toolkit.patch` of the
[recomp framework](https://github.com/BigPod2792/xbox-recomp-tools), MIT licence, which is in `framework\`.

Some of its files come from **xemu**, https://github.com/xemu-project/xemu, and are under
the GNU LGPL, version 2.1 or later. `toolkit\NOTICE` lists them with their authors and
`toolkit\LICENSES` has the licence text. They are supplied as source, and the launcher
compiles that source, so you can change them and build again.

**bc7enc** (`framework\runtime\bc7enc.c`), https://github.com/richgel999/bc7enc_rdo, MIT licence or public domain,
Copyright (c) 2020 Richard Geldreich, Jr.. It compresses the upscaled textures.

## Texture Upscaling in the release

In `tools\upscaler`, with their licence texts; the two DLLs are also part of the built game.

| Part | From | Licence |
| --- | --- | --- |
| Real-ESRGAN, general x4v3 (`model.onnx`, converted to ONNX) | github.com/xinntao/Real-ESRGAN | BSD 3-Clause, `model-LICENSE.txt` |
| ONNX Runtime | github.com/microsoft/onnxruntime | MIT, `onnxruntime-LICENSE.txt` |
| DirectML | nuget.org, Microsoft.AI.DirectML | Microsoft's own terms, `DirectML-LICENSE.txt` |

## Build tools in the release

In `tools\`, from their makers, with parts that are not needed left out. They are used during setup;
the licence texts are in the folders named here.

| Tool | From | Licence |
| --- | --- | --- |
| Python (embeddable) | python.org | PSF License, `python\LICENSE.txt` |
| Capstone | pypi.org | BSD 3-Clause, `pylib\capstone-5.0.9.dist-info` |
| Ninja | github.com/ninja-build/ninja | Apache 2.0, `ninja\COPYING` |
| CMake | github.com/Kitware/CMake | BSD 3-Clause, `cmake\doc\cmake` |
| SDL 2 | github.com/libsdl-org/SDL | zlib licence, `sdl2\LICENSE.txt`; its `SDL2.dll` is also part of the built game |
| llvm-mingw | github.com/mstorsjo/llvm-mingw | Apache 2.0 with LLVM exceptions, `llvm\LICENSE.TXT`; MinGW-w64 runtime licences, `llvm\x86_64-w64-mingw32\share\mingw32` |
