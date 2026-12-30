# WebGPU support plan

A spike to find out whether WebGPU is viable for this project, before
committing to a full backend. The plan assumes a full backend
abstraction is the eventual shape, but the spike itself stays small.

## What we have today

The renderer is OpenGL, reached two ways. Desktop native builds link
GLFW and GLEW and run GLSL 330 from `data/shader/`. The web build runs
through Emscripten with WebGL2 and GLSL ES 300 from `data/shader/webgl/`.
The two shader sets are maintained by hand and can diverge.

GL coupling is concentrated in a handful of files. `Shader.cpp` (70 GL
calls), `Mesh.cpp` (67), `GltfModel.cpp` (66), `LODSurface.cpp` (44),
`WaveProbePass.cpp` (43), `TextRenderer.cpp` (38), `Sphere.cpp` (38),
and the three pre-passes carry most of it. The rest of the core is
scene graph and GLM math, with no GL of its own.

The render loop is `OceanGestalt::loop()`, called once per frame. It
builds a `Uniforms` struct, runs the shadow and reflection pre-passes,
then walks the scene elements calling `draw()`. `Application` owns the
GLFW window and the frame callback. `main.cpp` wires the API, the
animator, and the native-only REST server.

Shaders are described by `data/config/shader.json`, which maps a
program name to vertex, fragment, and optional geometry stages plus
texture and cubemap bindings.

## The hard parts

**Shaders.** WebGPU wants WGSL, not GLSL. There is no WGSL in the
tree. Either hand-write WGSL for each program, or translate the GLSL
with a tool like naga or Tint and accept subtle divergence. The spike
should pick one program to port and see how it goes.

**The browser entry point.** Emscripten's WebGPU support is
experimental and is a separate compile path, not a flag on the
existing WebGL2 one. The browser surface is a canvas, not a GLFW
window. The spike needs a minimal HTML plus JS harness that creates a
WebGPU device and hands it to the C++ code.

**The window and input layer.** `Application` is built on GLFW. The
WebGPU browser path bypasses GLFW entirely. The spike does not need to
solve input; it needs to get one frame on screen.

**The pre-passes.** Shadow and reflection capture render to
framebuffers and read them back as textures. WebGPU has its own
render-pass and texture model that does not map one-to-one onto FBOs.
The spike can defer these and render the ocean surface alone first.

## The spike

Goal: get the ocean surface drawn through WebGPU in a browser, on one
shader program. Nothing else needs to work.

1. Stand up a minimal Emscripten WebGPU build. A new CMake target or a
   compile flag that pulls in the WebGPU headers and links against
   Emscripten's WebGPU support. Confirm a trivial "clear to a color"
   frame reaches the canvas.

2. Port one shader to WGSL. Pick the water surface shader
   (`mesh_shader`: `gerstner.vert` plus `water.frag`) because it is
   the visual core and it exercises uniforms, textures, and a geometry
   stage. Write the WGSL by hand first to see the translation cost,
   then try a translator and compare. Record which approach is
   realistic for the remaining programs.

3. Draw the surface. Create the vertex buffer and the pipeline from
   the WGSL, bind the wave and gust uniforms, and render the existing
   ocean mesh. Defer the pre-passes, the skybox, the props, and the
   text. The wave uniforms can stay as flat uniforms for the spike;
   the UBO question is separate.

4. Decide the abstraction from what the spike taught us. The port will
   show where the GL assumptions bite. Use that to judge whether a
   full backend interface is worth it or whether conditional
   compilation is enough.

## What the spike will not answer

Whether the full renderer is worth porting. The spike is one
program on one surface. It tells us about shader translation cost and
Emscripten WebGPU stability, not about the whole project.

## Open questions to settle after the spike

- Hand-written WGSL or a translator, for the full set.
- Full backend interface or conditional compilation.
- Whether the pre-passes can be expressed in WebGPU's render-pass
  model without a redesign.
- Whether Emscripten's experimental WebGPU support is stable enough
  to ship, or whether this stays a desktop-only capability.