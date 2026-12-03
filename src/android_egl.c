/*
 * Native Android EGL + OpenGL ES 3.0 presentation backend for liblamina.
 *
 * Zero WebView / zero GLFW: attaches directly to ANativeWindow from
 * NativeActivity or SurfaceView/SurfaceHolder via JNI, creates an ES 3.0
 * context, presents liblamina's offscreen g_tex via a GLSL 300 es fullscreen
 * quad, and swaps buffers with eglSwapBuffers().
 */

#include "../include/ttypt/lam.h"
#include "../include/ttypt/lam-mobile.h"
#include "./gl.h"
#include "./be.h"

#include <EGL/egl.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__ANDROID__) && defined(__has_include)
# if __has_include(<android/native_window.h>)
#  include <android/native_window.h>
# endif
#endif

lam_be_t lam_android_egl;

extern GLuint g_tex;

static EGLDisplay  g_dpy     = EGL_NO_DISPLAY;
static EGLContext  g_ctx     = EGL_NO_CONTEXT;
static EGLSurface  g_surf    = EGL_NO_SURFACE;
static EGLConfig   g_cfg     = NULL;
static void       *g_win     = NULL;
static uint32_t    g_win_w   = 1080;
static uint32_t    g_win_h   = 1920;
static float       g_density = 2.0f;
static int         g_paused  = 0;
static int         g_alive   = 1;

static GLuint g_prog_present = 0;
static GLuint g_vao_present  = 0;
static GLuint g_vbo_present  = 0;

static const char *VS_PRESENT_ES =
"#version 300 es\n"
"precision highp float;\n"
"layout (location = 0) in vec2 aPos;\n"
"out vec2 vUV;\n"
"void main() {\n"
"  vUV = aPos * 0.5 + 0.5;\n"
"  gl_Position = vec4(aPos, 0.0, 1.0);\n"
"}\n";

static const char *FS_PRESENT_ES =
"#version 300 es\n"
"precision highp float;\n"
"in vec2 vUV;\n"
"uniform sampler2D uTex;\n"
"out vec4 FragColor;\n"
"void main() { FragColor = texture(uTex, vUV); }\n";

static void
present_pipeline_init(void)
{
	if (g_prog_present)
		return;

	GLuint vs = lam_compile(GL_VERTEX_SHADER, VS_PRESENT_ES);
	GLuint fs = lam_compile(GL_FRAGMENT_SHADER, FS_PRESENT_ES);
	g_prog_present = lam_link(vs, fs);

	glGenVertexArrays(1, &g_vao_present);
	glBindVertexArray(g_vao_present);

	static const float verts[] = {
		-1.0f, -1.0f,
		 1.0f, -1.0f,
		 1.0f,  1.0f,
		-1.0f,  1.0f
	};
	glGenBuffers(1, &g_vbo_present);
	glBindBuffer(GL_ARRAY_BUFFER, g_vbo_present);
	glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);

	glUseProgram(g_prog_present);
	glUniform1i(glGetUniformLocation(g_prog_present, "uTex"), 0);
}

static int
egl_attach_surface(void)
{
	if (g_dpy == EGL_NO_DISPLAY || !g_cfg || !g_win)
		return -1;
	if (g_surf != EGL_NO_SURFACE)
		return 0;

	g_surf = eglCreateWindowSurface(g_dpy, g_cfg, (EGLNativeWindowType)g_win, NULL);
	if (g_surf == EGL_NO_SURFACE)
		return -1;
	if (!eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx)) {
		eglDestroySurface(g_dpy, g_surf);
		g_surf = EGL_NO_SURFACE;
		return -1;
	}
	eglSwapInterval(g_dpy, 1);

	EGLint sw = 0, sh = 0;
	eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &sw);
	eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &sh);
	if (sw > 0 && sh > 0) {
		g_win_w = (uint32_t)sw;
		g_win_h = (uint32_t)sh;
	}
	return 0;
}

void
lam_android_set_window(void *anative_window, uint32_t w, uint32_t h, float density)
{
	g_win = anative_window;
	if (w > 0) g_win_w = w;
	if (h > 0) g_win_h = h;
	if (density >= 1.0f && density <= 6.0f) {
		g_density = density;
		lam_set_dpi_scale(density);
	}
	if (g_dpy != EGL_NO_DISPLAY && g_ctx != EGL_NO_CONTEXT && g_win) {
		if (g_surf != EGL_NO_SURFACE) {
			eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
			eglDestroySurface(g_dpy, g_surf);
			g_surf = EGL_NO_SURFACE;
		}
		if (egl_attach_surface() == 0)
			lam_mobile_surface_resized(g_win_w, g_win_h, g_density);
	}
}

void
lam_android_surface_lost(void)
{
	if (g_dpy != EGL_NO_DISPLAY && g_surf != EGL_NO_SURFACE) {
		eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		eglDestroySurface(g_dpy, g_surf);
		g_surf = EGL_NO_SURFACE;
	}
	g_win = NULL;
}

void
lam_android_set_paused(int paused)
{
	g_paused = paused ? 1 : 0;
}

static void
android_egl_init(uint32_t *w, uint32_t *h)
{
	g_dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
	if (g_dpy == EGL_NO_DISPLAY || !eglInitialize(g_dpy, NULL, NULL)) {
		fprintf(stderr, "lamina/android_egl: eglInitialize failed\n");
		return;
	}

	static const EGLint cfg_attrs[] = {
		EGL_SURFACE_TYPE,    EGL_WINDOW_BIT,
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
		EGL_RED_SIZE,        8,
		EGL_GREEN_SIZE,      8,
		EGL_BLUE_SIZE,       8,
		EGL_ALPHA_SIZE,      8,
		EGL_DEPTH_SIZE,      24,
		EGL_STENCIL_SIZE,    8,
		EGL_NONE
	};
	EGLint ncfg = 0;
	if (!eglChooseConfig(g_dpy, cfg_attrs, &g_cfg, 1, &ncfg) || ncfg < 1) {
		fprintf(stderr, "lamina/android_egl: eglChooseConfig(ES3) failed\n");
		return;
	}

	static const EGLint ctx_attrs[] = {
		EGL_CONTEXT_CLIENT_VERSION, 3,
		EGL_NONE
	};
	g_ctx = eglCreateContext(g_dpy, g_cfg, EGL_NO_CONTEXT, ctx_attrs);
	if (g_ctx == EGL_NO_CONTEXT) {
		fprintf(stderr, "lamina/android_egl: eglCreateContext(ES3) failed\n");
		return;
	}

	if (g_win && egl_attach_surface() == 0) {
		present_pipeline_init();
	}

	if (w) *w = g_win_w;
	if (h) *h = g_win_h;
	lam_set_dpi_scale(g_density);
	g_alive = 1;
}

static void
android_egl_flush(void)
{
	if (g_paused || g_dpy == EGL_NO_DISPLAY || g_surf == EGL_NO_SURFACE)
		return;
	if (!g_prog_present)
		present_pipeline_init();

	EGLint fbw = (EGLint)lam_width, fbh = (EGLint)lam_height;
	eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &fbw);
	eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &fbh);
	if (fbw <= 0) fbw = (EGLint)lam_width;
	if (fbh <= 0) fbh = (EGLint)lam_height;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, fbw, fbh);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_SCISSOR_TEST);
	glClear(GL_COLOR_BUFFER_BIT);

	glUseProgram(g_prog_present);
	glBindVertexArray(g_vao_present);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, g_tex);
	glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

	if (!eglSwapBuffers(g_dpy, g_surf)) {
		EGLint err = eglGetError();
		if (err == EGL_BAD_SURFACE || err == EGL_CONTEXT_LOST)
			lam_android_surface_lost();
		return;
	}

	if ((uint32_t)fbw != lam_width || (uint32_t)fbh != lam_height)
		lam_mobile_surface_resized((uint32_t)fbw, (uint32_t)fbh, g_density);
}

static void
android_egl_deinit(void)
{
	g_alive = 0;
	if (g_dpy != EGL_NO_DISPLAY) {
		if (g_prog_present) { glDeleteProgram(g_prog_present); g_prog_present = 0; }
		if (g_vbo_present)  { glDeleteBuffers(1, &g_vbo_present); g_vbo_present = 0; }
		if (g_vao_present)  { glDeleteVertexArrays(1, &g_vao_present); g_vao_present = 0; }
		eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
		if (g_surf != EGL_NO_SURFACE) { eglDestroySurface(g_dpy, g_surf); g_surf = EGL_NO_SURFACE; }
		if (g_ctx != EGL_NO_CONTEXT)  { eglDestroyContext(g_dpy, g_ctx); g_ctx = EGL_NO_CONTEXT; }
		eglTerminate(g_dpy);
		g_dpy = EGL_NO_DISPLAY;
	}
	g_cfg = NULL;
	g_win = NULL;
}

static int
android_egl_running(void)
{
	return g_alive;
}

static void
android_egl_set_title(const char *title)
{
	(void)title;
}

static void
android_egl_resize(uint32_t w, uint32_t h)
{
	if (w > 0 && h > 0) {
		g_win_w = w;
		g_win_h = h;
		lam_fbo_resize(w, h);
	}
}

static void
android_egl_set_cursor(int cursor)
{
	(void)cursor;
}

static float
android_egl_content_scale(void)
{
	return g_density;
}

void
android_egl_construct(void)
{
	lam_android_egl.init          = android_egl_init;
	lam_android_egl.flush         = android_egl_flush;
	lam_android_egl.deinit        = android_egl_deinit;
	lam_android_egl.running       = android_egl_running;
	lam_android_egl.set_title     = android_egl_set_title;
	lam_android_egl.resize        = android_egl_resize;
	lam_android_egl.set_cursor    = android_egl_set_cursor;
	lam_android_egl.content_scale = android_egl_content_scale;
}
