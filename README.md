# Upscalers for the Wii U

GPU upscalers running on a real Wii U, on top of [wiiu-sdl3-gx2](https://github.com/N3koSempai/wiiu-sdl3-gx2)
(`SDL_gpu` on GX2), with the cost of each one measured on the console. Includes **n3ko Scaler 1.0**, a temporal upscaler.

## Results (720p → 1080p, "Quality" 1.5x)

| Upscaler | Type | GPU ms | Passes (ms) | Needs |
|---|---|---|---|---|
| Bilinear (reference) | spatial | 1.11 | | color |
| Snapdragon GSR 1 | spatial | 6.93 | 6.93 | color |
| Snapdragon GSR 2 (fragment) | temporal | 14.00 | convert 4.50 + upscale 9.50 | color, depth, motion, jitter |
| FSR 1.0 | spatial | 17.23 | EASU 13.40 + RCAS 3.83 | color (anti-aliased) |

## n3ko Scaler 1.0 (1080p output)

| Preset | Input size | n3ko ms | GSR 2 ms |
|---|---|---|---|
| Ultra Quality 1.3x | 1477x831 | **14.32** | 15.31 |
| Quality 1.5x | 1280x720 | not measured | 14.00 |
| Balanced 1.7x | 1129x635 | **12.33** | 12.92 |
| Performance 2x | 960x540 | not measured | 12.00 |

I designed n3ko Scaler 1.0.0 (experimental) to be balanced and to offer the best performance on the Wii U in the Balanced preset.

It is two passes:

1. **Dilation + depthclip** (input resolution, `core/n3ko/fused.frag`): takes the motion of the nearest pixel in a 3x3
   neighbourhood, so the edge of an object moves with the object, and computes SGSR 2's depthclip from the same depth
   reads, in one pass.
2. **Temporal upscale** (output resolution): SGSR 2's upscale pass, unchanged from the GSR 2 port here.

## How to read the numbers

- One console. Time is that of the upscaler's GPU passes only: drawing the scene is not included.
- Measured as (16 passes − an empty submission) / 16, best of 5.
- The test scene is synthetic, with a fixed camera and moving objects. A moving camera or a real game may behave
  differently.
- Output is 1080p with a console set to 1080p. No game has been ported with these yet.

## Wii U findings

- `textureGather` with a component returned wrong results on the console, so the ports use `texelFetch`.
- For plain full-screen passes, `pixels × VLIW instruction groups / (32 × 550 MHz)` came within about 5 % of the measured
  time for FSR 1. It missed by more on other passes.

## Build

You need devkitPro (wut), and a [wiiu-sdl3-gx2](https://github.com/N3koSempai/wiiu-sdl3-gx2) checkout with its tools and SDL
built in `workspace/sdl_build` (see its documentation).

```sh
export SDLPROJ=/path/to/wiiu-sdl3-gx2
cd demos/compare
./build_shaders.sh
$SDLPROJ/tools/wiiu-cmake.sh -B build -S .
$SDLPROJ/tools/wiiu-cmake.sh --build build
```

Copy `build/*.wuhb` to `sd:/wiiu/apps/`. Each app appends its timings to `sd:/wiiu/compare_<technique>.txt`.

## Controls

| Button | Action |
|---|---|
| A | view: bilinear \| upscaler, upscaler \| native, upscaler only |
| B | preset |
| X / Y | zoom / text |
| + | pause the animation |
| D-pad left/right | move the split |
| D-pad up (n3ko) | swap n3ko's first pass for GSR 2's convert |

The on-screen text is in Spanish. The "whole frame" counter includes the scene and the comparison image.

## Layout

```
core/common/        interface shared by all techniques
core/<technique>/   one folder per upscaler
demos/compare/      test harness and scene
```

## How this was made

Built with AI assistance (Claude). The author directed the work, designed n3ko Scaler and ran the measurements on the console.

## License

[Apache 2.0](LICENSE) with a [NOTICE](NOTICE) file: **attribution is required**. Third-party code keeps its own license.
