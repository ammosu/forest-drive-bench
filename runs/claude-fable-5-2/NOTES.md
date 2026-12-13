# Forest drive — notes

40 s driver-POV drive through a sparse pine forest at sunset, rendered by a custom
Vulkan ray-query path tracer (C++ / GLSL compute), headless on the RTX 4090.

## Layout
- `src/vkutil.h`  – minimal Vulkan helper (device with ray query, buffers, BLAS/TLAS).
- `src/mathx.h`   – vectors, noise, mesh helpers.
- `src/scene.h`   – procedural world: road spline, terrain tiles, far mountains + lake,
                    trees (pine/spruce/aspen/snag), grass, bushes, rocks, guardrail, posts, sign.
- `src/car.h`     – car interior + hood (dashboard, wheel, pillars, mirrors, glass).
- `src/sky.h`     – baked sunset sky (single-scatter atmosphere + cloud layers) -> env map.
- `src/pt.comp`   – the path tracer (compute shader): ray queries against world TLAS + car TLAS,
                    procedural materials, sun NEE, sky bounce light, volumetric haze/mist with
                    shadowed in-scatter, glass/coat/mirror, windshield dirt + oval dust bokeh,
                    anamorphic camera (barrel distortion, oval aperture DOF, motion blur).
- `src/main.cpp`  – scene upload, per-frame car/camera animation, dispatch loop, HDR frame dump.
- `src/post.cpp`  – lens/film post: anamorphic streaks, ghosts, bloom, halation, CA, vignette,
                    auto exposure, ACES-style curve, grain -> rgb24 on stdout (piped to ffmpeg).

## Build / run
    ./build.sh                                   # glslc + g++ -> build/render, build/post, build/audio, build/pt.spv
    build/render --res 3840 1608 --spp 256 --spd 2 --frames 0 960 --out frames/v3   # HDR half-float frames
    build/audio                                  # synthesized cabin ambience -> out/audio.wav
    ./final.sh frames/v3 out/final.mp4 17 --grain 0.7 # post (lens/grade/grain) | ffmpeg x264 + AAC
    ./still.sh <name> <dir> <frame> [post args]  # single graded still into out/progress/
    ./grid.sh  <name> <dir> f1 f2 f3 f4          # 2x2 contact sheet
`--spd` = samples per GPU dispatch (keeps each dispatch to tens of ms so the desktop stays responsive).
`--free px py pz tx ty tz` = free camera outside the car (debug/aerial views).
Frames are 2.39:1, 24 fps, 180 deg shutter; 960 frames = 40 s.

## Progress log (times from `date`, start 23:55)
- 00:19 first image (renderer + scene + post written in one pass).
- 00:25 first full-length low-res preview (out/progress/*preview_v1.mp4); 00:39 preview v2.
- 00:21-00:37 car proportions, hood reflections, flare calibration, sky colour, guardrail/sign/posts,
  dust bokeh on windshield, auto exposure, two-component haze, firefly clamp + outlier filter, 4K test.
- 00:40 safety render v1 started (2560x1072, 128 spp) -> first out/final.mp4.
- 00:40-00:50 falling aspen leaves, flock of geese near the sun (animated, world TLAS rebuilt per frame),
  hi-res sky map for 4K, brighter interior, tapered streak (hot + core sources), edge softness,
  resolution-aware grain, synthesized audio bed.
- 01:07 safety encode from v1 (kept as out/progress/2026-12-13_0107_safety_v1_2560.mp4).
- 01:08-02:50 final render v2: 3840x1608, 256 spp, ~6.3 s/frame, max dispatch ~50 ms, ~4.5 GB VRAM on the card in total.
- 02:56 out/final.mp4 = v2 graded + encoded (x264 crf 17, ~108 Mbit/s, AAC audio); out/final_1920.mp4 = downscale.
  Checked: 960 frames / 40.000 s, contact sheet (out/progress/2026-12-13_0257_v2_sheet.png), 1:1 crops, per-frame
  brightness (largest step is the sun clearing the A-pillar at frame 330).
- 02:58 tried "sun corridors" (thinning sun-side trees in bands along the sun azimuth) to get light shafts on the
  road; at 6 deg sun elevation the asphalt barely brightens, so no visible gain -> reverted. Source = what rendered v2.

- 03:00-03:03 v3 changes: more colourful cloud lighting in the baked sky (sky.h), finer ridged rock detail and
  a slightly lower snow line on the far mountains (pt.comp M_FAR), film grain reduced to 0.7 in post.
- 03:03-04:53 final render v3: 3840x1608, 256 spp, ~6.6 s/frame, max dispatch ~55 ms.
- 04:55 out/final.mp4 = v3 (`./final.sh frames/v3 out/final.mp4 17 --grain 0.7`), out/final_1920.mp4 = downscale.
  Checked: 960 frames / 40.000 s, contact sheet (out/progress/2026-12-13_0500_v3_sheet.png), stills, per-frame
  brightness and frame-difference scan (no pops; largest step is the sun clearing the A-pillar at frame 330).
  Previous 4K version kept as out/progress/2026-12-13_0256_final_v2_4k.mp4.

## State
- `frames/v3/` (34 GB) holds the HDR frames of the final; re-grade without re-rendering via
  `./final.sh frames/v3 <out> [crf] [post args]`. Safe to delete if the space is needed.
- Exact rebuild of the final: `./build.sh && build/render --res 3840 1608 --spp 256 --spd 2 --frames 0 960 --out frames/v3
  && ./final.sh frames/v3 out/final.mp4 17 --grain 0.7`
- Audio is synthesized (engine/road/wind bed), not recorded; `ffmpeg -i out/final.mp4 -an -c:v copy silent.mp4` drops it.
- 04:58 A/B of a stronger split-tone/saturation grade on v3 frames: current grade looked richer, kept as is.
- 04:57 reviewed further frames of the final (300, 520 at 1:1, 660): no defects found; final left unchanged.
- 04:58 compared consecutive frames at 1:1 (150-152, 760-762): needles, leaves and windshield dust are stable frame to frame; at 1:1 the new mountain rock detail looks slightly hatched/painterly up close.
