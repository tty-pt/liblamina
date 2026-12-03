<p align="center">
  <img src="assets/logo.png" alt="liblamina logo" width="220" />
</p>

# liblamina

[![npm](https://img.shields.io/badge/npm-@tty--pt/lamina-CB3837?logo=npm)](npm/README.md)
[![C99](https://img.shields.io/badge/C-C99-555?logo=c)](#)
[![BSD-2-Clause](https://img.shields.io/badge/License-BSD--2--Clause-blue)](#)
[![2D & 3D Graphics](https://img.shields.io/badge/engine-2D%20%26%203D%20graphics-4B8BBE)](#)
[![OpenGL, WebGL2 & Framebuffer](https://img.shields.io/badge/backends-OpenGL%20%7C%20WebGL2%20%7C%20GLFW%20%7C%20Linux%20Framebuffer-16A34A)](#)

> Ultra-portable 2D/3D immediate-mode rendering, tilemaps, perspective camera math, particles, and unified OpenGL/GLES3/WebGL2 graphics in pure C with GLFW, WebGL2/WASM, and direct Linux framebuffer backends. Canonical header is `<ttypt/lam.h>` and pkg-config package `lamina.pc`.

`liblamina` provides an immediate-mode 2D/3D graphics layer engineered for small engines, tools, kiosks, and 2D/2.5D games. It provides a unified immediate-mode API across desktop environments (OpenGL via GLFW on Linux X11/Wayland, macOS, Windows), mobile OpenGL ES 3.0 (Android, iOS), browser environments (WebGL2 & HTML5 Canvas via WebAssembly), and direct hardware on embedded Linux (via memory-mapped `/dev/fb0` without X11 or Wayland).

---

## 1. Quickstart

Initialize the display, obtain window dimensions, fill a rectangle, and present the frame:

```c
#include <ttypt/lam.h>

int main(void)
{
	uint32_t w, h;

	lam_init();
	lam_size(&w, &h);
	lam_fill(0, 0, w, h, 0xFF202020); /* Dark gray background */
	lam_flush();
	return 0;
}
```

### Compiling and Linking

`liblamina` links via `-llamina` using the `lamina` pkg-config definition:

```bash
cc my_app.c $(pkg-config --cflags --libs lamina)
```

Or manually:

```bash
cc my_app.c -I/usr/local/include -L/usr/local/lib -llamina -lcorm -lstele -lpng -lxxhash
```

---

## 2. Why liblamina? (2D & 2.5D Graphics Without the Bloat)

Most graphics libraries either drag in massive runtime dependencies (SDL2, Raylib, heavyweight windowing systems) or lock developers into high-level GUI toolkits (GTK, Qt, Electron) that are impossible to run on headless servers, embedded Linux, browser WebAssembly reactors, or bare framebuffer kiosks (`/dev/fb0`).

`liblamina` provides an alternative path in pure C:
- **Zero Heavy Frameworks**: Compact immediate-mode rendering pipeline with procedural pixel hooks (`lam_render`), built-in PNG and pure-C JPEG decoding (`src/jpeg.c`), Porter-Duff FBO alpha compositing, and double-buffered frame presentation (`lam_flush`).
- **2.5D / 3D Camera & Unified OpenGL/WebGL2 Pipeline**: Perspective and orthographic $4 \times 4$ matrix math, ground-plane ray unprojecting, 3D tilted-camera tile drawing, ballistic 3D particles, and an identical `<ttypt/webgl.h>` API backed natively by OpenGL/GLFW (`src/webgl_native.c`) or in the browser by `htdocs/webgl-cap.js` and `htdocs/lamina-cap.js`.
- **Run on Raw Hardware or Browser WebGL2**: Seamlessly falls back to `/dev/fb0` when no display server is present, auto-detecting screen geometry and bit depth via `ioctl(fb_fd, FBIOGET_VSCREENINFO, ...)`, or streams directly to WebGL2 in the browser via `htdocs/webgl-cap.js` and `htdocs/lamina-cap.js`.
- **Ecosystem Integration**: Direct integration with [libcorm](https://github.com/tty-pt/libcorm) for texture caching and [libstele](https://github.com/tty-pt/libstele) for cross-platform system primitives and isomorphic WASM boundaries.

### The Four Jobs It Does
1. **The 2D Immediate-Mode Canvas**: Primitives, rectangle fills, lines, pixel-by-pixel procedural shaders (`lam_render`), color tinting, Porter-Duff FBO alpha, and frame presentation via `lam_flush`.
2. **Textures, Sprites & Tilemaps**: Fast PNG and built-in pure-C JPEG loading, pixel picking/painting, spritesheet subdivision (`lam_tm_new`), and batch 2D/3D tilemap drawing (`lam_tile_map_draw`, `lam_tile_draw_ground_3d`, `lam_tile_draw_billboard_3d`).
3. **3D Camera, Particles & Native/Browser WebGL2**: $4 \times 4$ column-major matrix operations, tilted-camera setup (`lam_cam_set_3d`), screen-to-ground ray casting (`lam_unproject_ground`), 3D ballistic particle simulation (`lam_particle_*`), and unified WebGL2 rendering (VAOs, UBOs, `glCmdFlush` command ring, instancing, 2D/3D texture arrays, half-float FBOs, GPU pass timers) across native OpenGL/GLFW (`src/webgl_native.c`) and WASM (`htdocs/webgl-cap.js`).
4. **Input Dispatch**: Non-blocking keyboard, mouse, touch, IME, and gamepad callbacks (`lam-key.h`, `lam-mobile.h`).

---

## 3. API Overview & Headers

The API contract lives across six modular headers in `<ttypt/>`:

### 1. Core Rendering, Textures & Particles (`<ttypt/lam.h>`)
- **Lifecycle & Frame Presentation**: `lam_init()`, `lam_deinit()`, `lam_size(&w, &h)`, `lam_has_gl()`, `lam_viewport_state(...)`, `lam_flush()`, `lam_poll()`.
- **Screen Clearing & Primitives**: `lam_clear(color)`, `lam_fill(x, y, w, h, color)`, `lam_rect(x, y, w, h, border_color, border_width)`, `lam_line(x0, y0, x1, y1, color, thickness)`.
- **Color Helpers**: `LAM_RGBA(r, g, b, a)`, `LAM_RGB(r, g, b)`, `LAM_COLOR_R/G/B/A(c)`, and standard palette constants (`LAM_COLOR_WHITE`, `LAM_COLOR_BLACK`, `LAM_COLOR_RED`, etc.).
- **Procedural Shading**: `lam_render(lambda, x, y, w, h, ctx)` for custom pixel-by-pixel generators.
- **Texture Operations**: `lam_tex_load(filename)` (PNG and built-in pure-C JPEG via `src/jpeg.c`), `lam_tex_create_rgba(...)`, `lam_tex_draw(tex, x, y, dw, dh)`, `lam_tex_draw_x(...)`, `lam_tex_draw_gl(...)`, `lam_gl_tex_lookup(...)`, `lam_gl_draw_tex_rect_f(...)`, `lam_tex_pick(tex, x, y)`, `lam_tex_paint(tex, x, y, color)`, `lam_tex_save(tex)`, `lam_tint(color)`, `lam_tint_get()`.
- **3D Particle System**: `lam_particle_sys_create()`, `lam_particle_emit()`, `lam_particle_step()`, `lam_particle_gather()`.
- **WebGL2 / WASM Streaming Hooks**: `lam_canvas_flush()`, `lam_shader_register()`, `lam_shader_bind()`, `lam_shader_uniforms()`, `lam_terrain_mesh_flush()`, `lam_billboard_batch_flush()`.

### 2. Sprite Tilemaps & 3D Sprites (`<ttypt/lam-tm.h>`)
- **Atlas Subdivision**: `lam_tm_new(tex, tile_w, tile_h)` segments a spritesheet into a 2D tile grid.
- **Tile Presentation**: Draw individual tiles by index (`lam_tile_draw(...)`).
- **Batch Grid Map Drawing**: `lam_tile_map_draw(tm_ref, tiles, map_w, map_h, x, y, scale)` renders entire 2D map grids from a tile index buffer in a single call.
- **3D Ground & Billboard Tiles**: `lam_tile_draw_ground_3d(tm_ref, idx, wx, wy, wz, tw, th)` and `lam_tile_draw_billboard_3d(tm_ref, idx, wx, wy, wz, sw, sh, anchor_y)`.

### 3. 3D Camera & Matrix Math (`<ttypt/lam-cam.h>`)
- **Matrix Math (`lam_mat4_t`)**: `lam_mat4_identity`, `lam_mat4_mul`, `lam_mat4_translate`, `lam_mat4_scale`, `lam_mat4_rotate_x/y/z`, `lam_mat4_perspective`, `lam_mat4_ortho`, `lam_mat4_look_at`, `lam_mat4_invert`.
- **Camera Control**: `lam_cam_set_3d(...)`, `lam_cam_set_2d()`, `lam_cam_is_3d()`, `lam_cam_get()`, `lam_cam_get_vp()`, `lam_unproject_ground()`.

### 4. Input Mapping & Gamepads (`<ttypt/lam-key.h>`)
- **Callbacks**: `lam_key_reg(key, callback)` and `lam_key_default_reg(callback)` for non-blocking raw key events.
- **Key Code Translation**: `lam_key_val(code)` and `lam_key_parse(target, len, code, flags)` map hardware keycodes to ASCII/UTF-8 characters.
- **Gamepads & Hats**: Constants for directional pads and buttons (`LAM_HAT_*`, `LAM_GAMEPAD_*`).

### 5. Mobile Touch, IME & Safe-Area (`<ttypt/lam-mobile.h>`)
- **Touch & IME**: Multi-touch pointer/scroll state machine, UTF-8 IME commit, safe-area insets (`lam_safe_insets()`), and soft-keyboard host hooks (`lam_ime_show()`, `lam_ime_hide()`).

### 6. Unified Native & WebGL2 Hardware Bridge (`<ttypt/webgl.h>`, `src/webgl_native.c`, `htdocs/webgl-cap.js`, `htdocs/lamina-cap.js`)
- Portable WebGL2-shaped C API backed natively by desktop OpenGL/GLFW (`src/webgl_native.c`), mobile OpenGL ES 3.0 (`LAM_NO_GLFW`), and in the browser by `htdocs/webgl-cap.js` (`createWebGlBridge`) and `htdocs/lamina-cap.js` (`createLaminaBridge`).
- Supports WebGL2 VAOs (`glCreateVertexArray`, `glBindVertexArray`, `LAM_GL_CMD_BIND_VAO`), UBOs (`glBindBufferBase`, `glGetUniformBlockIndex`, `glUniformBlockBinding`), flat `uint32_t` command ring submission (`glCmdFlush`), zero-alloc `glBufferSubData`, hardware instancing (`glDrawArraysInstanced`, `glDrawElementsInstanced`, `glVertexAttribDivisor`), 3D / 2D-array textures (`glTexStorage3D`, `glTexImage3D`, `glTexSubImage3D`, `glGenerateMipmap`), half-float formats (`GL_R16F`, `GL_RGBA16F`, `GL_HALF_FLOAT`), offscreen FBO passes with swapchain viewport isolation, GPU pass timers (`EXT_disjoint_timer_query_webgl2` via `glTimerBegin`/`glTimerEnd`), and parallel non-blocking shader compilation/linking (`KHR_parallel_shader_compile` natively and in the browser, with 1-per-frame fallback link pacing in `htdocs/webgl-cap.js`).

---

## 4. Display Backends

- **Linux Desktop**: Automatically uses GLFW when running under an active X11 or Wayland session (`DISPLAY` or `WAYLAND_DISPLAY` set), including native OpenGL execution of `<ttypt/webgl.h>` via `src/webgl_native.c`.
- **Embedded Linux Framebuffer**: Falls back to direct `/dev/fb0` rendering when no display server is present, accessing screen buffers without X11.
- **macOS & Windows**: Native GLFW backend with OpenGL acceleration (Windows builds auto-bundle static GLFW 3.4).
- **Android & iOS (OpenGL ES 3.0)**: Headless/mobile GLES3 backend (`LAM_NO_GLFW`) with cross-compiled static `libpng` sysroots.
- **Browser (WebGL2 / Canvas)**: Hardware-accelerated WebGL2 and 2D Canvas presentation via `htdocs/webgl-cap.js`, `htdocs/lamina-cap.js`, and `@tty-pt/lamina`.

### Linux Framebuffer Setup (`/dev/fb0`)

To run directly on the Linux framebuffer without an X11 or Wayland display server:

1. **Device Permissions**: Ensure your user has read/write permissions to the framebuffer and input event devices:
   ```bash
   sudo usermod -aG video,input $USER
   ```
2. **TTY Console**: Switch to a raw virtual console (e.g. `Ctrl+Alt+F3`) or run in an embedded environment (e.g. Raspberry Pi or kiosk).
3. **Auto-Detection**: `liblamina` automatically reads screen resolution, row stride, and bit depth via `ioctl(fb_fd, FBIOGET_VSCREENINFO, ...)` supporting standard 16bpp and 32bpp RGBA/BGRA modes.

---

## 5. Examples

Three complete example programs demonstrate features from raw pixels to tilemaps:

```sh
# Generate test fixtures and build examples
python3 tests/generate_fixtures.py
make examples

# Run an example
LD_LIBRARY_PATH=./lib ./examples/01_basic_rendering
```

| Example | Source File | Description |
| :--- | :--- | :--- |
| **01 Basic Rendering** | `examples/01_basic_rendering.c` | Window creation, color fills, and double-buffered presentation |
| **02 Textures** | `examples/02_textures.c` | Loading PNG images, drawing sprites, and sub-region blitting |
| **04 Tilemaps** | `examples/04_tilemaps.c` | Segmenting sprite atlases into grid tilemaps |

See [examples/README.md](examples/README.md) for detailed walkthroughs.

---

## 6. Testing & Test Suite

The library includes a test suite covering all public subsystems:

```sh
make test-build       # builds the C unit test binaries
make test             # executes unit tests across core, textures, tilemaps, 3D camera, particles, WebGL, and mobile input
make npm-test         # builds and executes the Node.js & WebAssembly test suite
```

Test coverage spans:
- Core rendering and viewport clipping (`test_core`)
- PNG/JPEG texture loading and sub-region blitting (`test_textures`)
- Tilemap indexing and bounds checking (`test_tilemaps`)
- 3D camera matrix math, perspective projection, and ground-plane ray unprojecting (`test_cam_3d`)
- Particle system simulation (`test_particle`), native OpenGL/GLFW WebGL2 surface (`test_webgl`), and mobile input dispatch (`test_mobile_input`)
- WebGL2 & WebAssembly surface/bridge integration (`npm/tests/lamina.test.mjs`)

---

## 7. Installation & Build

### Prebuilt Packages
Prebuilt packages across all 9 platforms — Linux (APT / Alpine / Arch / Fedora-RHEL), macOS (Homebrew), Windows (winget / Scoop / MSYS2), OpenBSD, plus static mobile sysroots for Android (`https://tty.pt/android/` — `arm64-v8a`, `x86_64`) and iOS (`https://tty.pt/ios/` — `liblamina.xcframework` + SwiftPM) — are distributed via [tty.pt packages](https://github.com/tty-pt/ci/blob/main/docs/install.md). Use **liblamina** as the package name.

### Dependencies

- **Core**: `libcorm`, `libstele`, `libpng`, `libxxhash`
- **Desktop (GLFW backend)**: `libglfw3-dev`, `libglew-dev`, OpenGL
- **Embedded (Framebuffer backend)**: Linux `/dev/fb0` (standard in Linux kernel)

On Debian / Ubuntu:
```bash
sudo apt-get install build-essential pkg-config libglfw3-dev libglew-dev libpng-dev libxxhash-dev
```

### Build from Source

Builds use shared `libstele` rules (`include ttypt/include.mk`; WASM reactor builds honor `WASM_GLOBAL_BASE` for collision-free multi-module shared linear memory):

```sh
make                  # builds lib/liblamina.so
make test             # runs the C unit test suite
make npm-test         # builds and runs the Node.js / WASM test suite
make examples         # builds example programs in examples/
sudo make install     # installs headers to /usr/local/include/ttypt and lib to /usr/local/lib
```

---

## 8. JavaScript & WebAssembly Bindings (`@tty-pt/lamina`)

For browser, Node.js, and WebGL2 applications, `liblamina` ships a full TypeScript, WebGL2 bridge (with `workerOwned` capability metadata for `libstele` Web Worker routing), and WebAssembly package on npm:

```sh
npm config set @tty-pt:registry https://tty.pt/npm/
npm install @tty-pt/lamina
```

See [npm/README.md](npm/README.md) for the full TypeScript, WebGL2 renderer, and WebAssembly API reference.

---

## License

Mostly BSD 2-Clause License. Copyright (c) 2025–2026, Paulo André Azevedo Quirino. See `LICENSE`. The Linux framebuffer device initialization is derived from [pedroth's linux-framebuffer](https://github.com/pedroth/linux-framebuffer) and remains under the Apache License, Version 2.0.
