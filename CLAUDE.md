# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build Commands

### Native (Desktop OpenGL)
```bash
cmake -B build -G Ninja .
cmake --build build
./build/ocean-gestalt
```

### WebGL / Emscripten
```bash
source <path-to-emsdk>/emsdk_env.sh
./web_build.sh   # cleans build_emscripten/, builds, and serves on localhost:8000
```
The web build uses `-DCMAKE_BUILD_TYPE=MinSizeRel`. Output lands in `build_emscripten/`.

There is no automated test runner — tests are built as part of the native build only.

## Architecture Overview

The application is a real-time ocean simulation with two separate build targets sharing the same core.

### Entry point: `src/main.cpp`
Wires together the main subsystems:
- `OceanGestalt` — GLFW window + OpenGL/WebGL2 render loop
- `UniformState` — central store for all tweakable parameters
- `OceanApi` — bridges `UniformState` to `OceanGestalt`
- `UniformAnimator` — smooth parameter transitions, ticked per frame
- `RestServer` (native only) — CivetWeb HTTP API on port 8080

### Core rendering (`src/core/`, library `app-core`)
`OceanGestalt` runs the GLFW render loop (via `Application`) and delegates the rest:

- `SceneBuilder` builds the scene from `Configuration`: camera, light, ocean, glTF props, skybox. Returns a `Scene` holding the element list plus camera, light, and skybox. `SceneElement` lives in `Scene.hpp`; each element has an optional `Drawable` and optional `Moveable`.
- `DebugControls` owns per-element draw toggles, the element cursor, the HUD, and scene/uniform serialization. `OceanGestalt` exposes it through `debug()`.
- `UniformBridge` owns the matrix UBO (native only; GLES has no uniform buffers). `ShadowPass` and `ReflectionPass` upload their own matrices during capture. `loop()` uploads the main matrices once per frame.
- `ShadowPass` and `ReflectionPass` each own their whole capture block: matrix math, FBO, GL state, the element loop, and their UBO upload. Each exposes its derived matrix (`getLightSpaceMatrix`, `getReflectionMatrix`) for the main pass's `Uniforms`.

Key rendering classes: `Ocean`, `Buoy`, `Sphere`, `Skybox`, `LODSurface`, `TextRenderer`.

Sources are listed explicitly in `src/core/CMakeLists.txt`, not globbed. Add new `.cpp` files there by hand.

`Ocean` drives Gerstner wave simulation. There are two evaluations of the same wave math: CPU (`GerstnerWave.cpp`) and GPU (`wave_probe` shaders in `data/shader/` and `data/shader/webgl/`). They agree on the core Gerstner terms (k, deep-water dispersion, normalized direction, phase, amplitude/steepness displacement). The GPU path additionally applies gust displacement from a noise texture; the CPU path does not.

`WaveProbePass` is the GPU path. It evaluates the wave shader at consumer query points (camera, floating props) and reads the results back, so buoyancy rides the rendered surface. It is the primary path. The CPU evaluation is the fallback used when the probe is unavailable: the `wave_probe` shader is missing, `EXT_color_buffer_float` is unavailable (WebGL2 needs it to render to 32-bit float textures), the FBO fails to complete, or the user disables the probe with V. `VELOCITY_SCALE` in `wave_probe.frag` is a GPU-only knob with no CPU counterpart; changing it desyncs the fallback.

### API layer (`src/api/`, library `app-api`)
Hierarchical dot-path uniform access (e.g. `"gust.heading"`, `"buoy.position"`). The REST server maps URL paths (`/`) to these dot-paths. `ApiValue` is a type-safe variant; `UniformValue` wraps GLM types. Conversion: `apiToUniform()` / `uniformToApi()`.

### Shader duplication
There are two shader directories:
- `data/shader/` — desktop GLSL
- `data/shader/webgl/` — WebGL2 GLSL ES versions

Changes to shader logic often need to be applied in both places. The web shaders are bundled into the WASM binary via Emscripten `--preload-file`.

### WebGL2 / ANGLE constraints to keep in mind
- Use **sized** internal formats (`GL_RGB8`, `GL_RGBA8`, `GL_DEPTH_COMPONENT24`) — unsized formats like `GL_RGB` are rejected by ANGLE
- `GL_DEPTH_COMPONENT24` requires `GL_UNSIGNED_INT` pixel type (not `GL_FLOAT`); use `GL_DEPTH_COMPONENT32F` for float depth
- Depth-only FBOs need `glDrawBuffers(1, [GL_NONE])` in the `__EMSCRIPTEN__` branch (not `glDrawBuffer(GL_NONE)`)
- `glCheckError()` will surface stale GL errors from earlier calls — an FBO error can appear attributed to a completely unrelated subsequent operation

### Uniform configuration
Wave and scene parameters live in `data/config/`. The web build uses `uniforms_web.json`; native uses `uniforms_min.json`. These are manually maintained and can diverge. Uniforms can also be fetched from a URL at startup.
