# Changelog

## [2.0.1] - 2026-12-05

### Changed
- feat(win64): add LAM_NO_CTOR guard and idempotent lam_static_init()

## [2.0.0] - 2026-12-04

### Added
- **Pure-C 2D/3D Graphics, Tilemap, Camera, Particle & Unified WebGL2 Core**:
  - Immediate-mode 2D rendering primitives (`lam_clear`, `lam_fill`, `lam_rect`, `lam_line`, `lam_render`), PNG and built-in pure-C JPEG texture decoding (`src/jpeg.c`), texture lookup and blitting (`lam_gl_tex_lookup`, `lam_gl_draw_tex_rect_f`, `lam_tint`, `lam_tint_get`), and sprite tilemaps (`<ttypt/lam-tm.h>`).
  - 3D perspective/orthographic camera & matrix math (`<ttypt/lam-cam.h>`), ground-plane ray unprojection, 3D ground & billboard tiles, and 3D ballistic particle simulation (`lam_particle_*`).
  - Unified native OpenGL 3.3 / GLES 3.0 & browser WebGL2 hardware bridge (`<ttypt/webgl.h>`, `src/webgl_native.c`, `htdocs/webgl-cap.js`, `htdocs/lamina-cap.js`) with VAOs, UBOs, flat command ring (`glCmdFlush`), instancing, 2D/3D texture arrays, half-float FBOs, GPU pass timers, and parallel shader compilation.
  - Cross-platform display and input backends: desktop GLFW/OpenGL (Linux X11/Wayland, OpenBSD/BSD, macOS, Windows), embedded Linux `/dev/fb0`, native Android EGL + GLES 3.0 (`src/android_egl.c`), native iOS `CAEAGLLayer` + GLES 3.0 (`src/ios_gl.m`), and mobile multi-touch/IME (`<ttypt/lam-mobile.h>`, `src/input-mobile.c`).
