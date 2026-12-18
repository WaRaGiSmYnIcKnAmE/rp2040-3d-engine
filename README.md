# RP2040 3D Engine

Welcome to the project page where I am making a 3D engine for a console project based on RP 2xxx microcontrollers from Raspberry Pi!
When I bought myself a Raspberry Pi Pico, I saw a huge potential in developing devices based on this board.
I write in C/C++ in PicoSDK to minimize the burden of arduino libraries or speed up work relative to the micropython program

If you are interested in this project and you don't mind $1, donate it to this project 🙏

-   [Link for donate](https://yoomoney.ru/to/4100118837781045)


## Rendering core v0.2 (RP2040)

The original scene/object/mesh model is retained; the actual rendering path is
rebuilt. Native **320×240 RGB565**, flat triangle colours, perspective camera
(+Z forward, +Y up, angles in degrees), six-plane clipping, backface culling,
16-bit reciprocal-depth testing and asynchronous double-buffered SPI DMA.

### Build / wiring

Pico SDK 2.0.0, CMake, ARM GCC; the existing default board is `pico_w`.
Use the correct board if different. No CPU overclock is required.

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPICO_BOARD=pico_w
cmake --build build -j
```

| ILI9341 | GPIO (original repository) |
|---|---:|
| CS | 13 |
| DC | 15 |
| RESET | 14 |
| SCK (SPI0) | 6 |
| MOSI (SPI0) | 7 |

SPI rate is a CMake cache setting, default requested 32 MHz:
`-DILI9341_SPI_HZ=32000000`. It may be rounded down by the peripheral
divider. The display's usable rate depends on module, datasheet and wiring;
lower it if pixels are corrupted. The driver reports actual baud rate in
the overlay. It uses 8-bit commands and 16-bit MSB-first native RGB565 DMA
(never byte-swaps the pixel buffer). The 320×240 landscape MADCTL setting
is 0x28 (MV+BGR); panel orientation / RGB-BGR variant may require adjustment.

### Pipeline

1. Build the camera view and per-object affine transform (Q16.16, integer
   products widened before multiplication, quarter-wave sine LUT).
2. Transform each unique indexed vertex once. Calculate a frustum outcode.
   Reject or clip triangles as needed; project visible points using one
   common reciprocal. No software float on the frame-rendering path.
3. Cull degenerate/back-facing triangles and build compact per-band bitsets.
   Projected vertices use subpixel Q4; depth is proportional to 1/z.
4. Rasterize horizontal spans with fixed-point edge increments and
   interpolated reciprocal depth; no float or division per pixel.
5. Render a 16-row strip while DMA shifts the previous strip out. The
   16-bit depth strip is cleared/reused per band, so occlusion is independent
   across the entire frame. DMA is claimed once; CS remains asserted until
   the final SPI word has actually shifted out.

### Memory and limits

| Allocation | Original | New |
|---|---:|---:|
| RGB565 pixel buffers | 153,600 B | 20,480 B |
| Depth storage | 76,800 B (8-bit, unused) | 10,240 B (16-bit, used) |
| Total pixel buffers | 230,400 B | 30,720 B |

The new engine also owns a **bounded** static geometry cache, setup triangles and
band index bitsets (about 94 KiB on the native compiler with the current
limits; check the ARM linker map for actual target values). Total renderer
and pixel-buffer RAM is approximately 124 KiB before meshes, SDK and stack.
No dynamic allocation during preparation or band rendering. Mesh creation still
uses vectors, so construct meshes once and reuse them. Default limits:
1,024 vertices per mesh, 1,024 prepared triangles per frame (after clipping),
100 objects. Oversize meshes and malformed indices are counted as invalid;
excess triangles are counted as dropped, rather than overrunning SRAM.
Primitive sphere tessellation supports 3–31 sectors; a sufficiently dense
scene may exceed the frame triangle limit. Cone is open at its base.

Q16.16 vectors must be within representable range; coordinate saturation is a
last-resort guard, not a way to render arbitrarily large worlds. Use a sensible
near/far ratio: near plane >= 1/16, vertical FOV 20–150 degrees. Depth precision
decreases with distance, and exactly equal quantized depths retain the first
fragment. Transparent materials, textured shading, and a wireframe mode
are not implemented in the new renderer. The old inactive triangle filler and
wireframe demo are replaced by working filled primitives.

### API changes

`Renderer::prepare(camera, scene)` once per frame, then
`Renderer::renderBand(band, color, depth)`, and
`ili9341_send_band_async(color, band*Renderer::BandHeight, Renderer::bandRows(band))`.
Wait before reusing a DMA-owned colour buffer. See `3d-renderer.cpp` for the
ping-pong sequence. Each colour/depth band must hold `Renderer::BandPixels`
uint16_t pixels. `Mesh::triangleColors` is optional, with one native RGB565
entry per triangle; otherwise mesh colour is used. Front faces use outward winding.
Pass `false` as prepare's third argument for double-sided geometry.
Vector integer constructors and fixed scalar multiplication take raw Q16.16;
use float constructors for convenient setup or multiply whole units by FIXED_ONE.
Camera three-argument setters take degrees/world units; scalar movement uses
world axes. Matrix-vector multiplication is an affine point transform; the
renderer performs perspective division separately. `Scene::filterVisibleObjects`
was removed: testing only the object origin could hide visible geometry.

### Validation / performance

```sh
bash tests/run.sh
```

Native C++17 tests use AddressSanitizer and UndefinedBehaviorSanitizer, cover
math, camera, RGB565, backface winding, perspective, depth ordering, clipping,
band transitions, malformed indices, capacity, and seeded random geometry.
CI also attempts an ARM/Pico SDK build. Native tests do not validate the LCD
electrical interface or target DMA timing.

The demo HUD reports measured FPS, rendered triangles, dropped/invalid,
geometry preparation time, total CPU strip draw time, full frame duration and
actual SPI baud. Values are in microseconds except FPS/counters/SPI kHz.
A full RGB565 320×240 SPI frame transfers 1,228,800 bits, so at 32 MHz the
**absolute wire-rate ceiling is 26.0 FPS** ignoring command gaps and CPU work.
At an actual 31.25 MHz this falls to 25.4 FPS. The original implementation
does not render a correct perspective/depth-tested frame, so a meaningful
speedup factor cannot be quoted from the old code.

No hardware FPS or electrical behaviour is claimed until measured on an RP2040.
Second-core rendering or a higher SPI rate should be considered only after
the measured frame/setup/draw times reveal the bottleneck.
