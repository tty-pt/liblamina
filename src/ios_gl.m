/*
 * Native iOS OpenGL ES 3.0 (CAEAGLLayer + EAGLContext, or optional ANGLE-over-
 * Metal via -DLAM_IOS_ANGLE_METAL) + UIKit touch/IME/clipboard backend for
 * liblamina. Zero WKWebView / zero GLFW.
 */

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES3/gl.h>

#include "../include/ttypt/lam.h"
#include "../include/ttypt/lam-mobile.h"
#include "./gl.h"
#include "./be.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

lam_be_t lam_ios_gl;
extern GLuint g_tex;

static EAGLContext *g_eagl_ctx    = nil;
static CAEAGLLayer *g_eagl_layer  = nil;
static GLuint       g_present_fbo = 0;
static GLuint       g_color_rbo   = 0;
static GLuint       g_prog_pres   = 0;
static GLuint       g_vao_pres    = 0;
static GLuint       g_vbo_pres    = 0;

static uint32_t     g_fb_w        = 1170;
static uint32_t     g_fb_h        = 2532;
static float        g_scale       = 3.0f;
static int          g_paused      = 0;
static int          g_alive       = 1;
static char        *g_clip_buf    = NULL;

static const char *VS_PRESENT_IOS =
"#version 300 es\n"
"precision highp float;\n"
"layout (location = 0) in vec2 aPos;\n"
"out vec2 vUV;\n"
"void main() {\n"
"  vUV = aPos * 0.5 + 0.5;\n"
"  gl_Position = vec4(aPos, 0.0, 1.0);\n"
"}\n";

static const char *FS_PRESENT_IOS =
"#version 300 es\n"
"precision highp float;\n"
"in vec2 vUV;\n"
"uniform sampler2D uTex;\n"
"out vec4 FragColor;\n"
"void main() { FragColor = texture(uTex, vUV); }\n";

static void
ios_present_pipeline_init(void)
{
	if (g_prog_pres)
		return;

	GLuint vs = lam_compile(GL_VERTEX_SHADER, VS_PRESENT_IOS);
	GLuint fs = lam_compile(GL_FRAGMENT_SHADER, FS_PRESENT_IOS);
	g_prog_pres = lam_link(vs, fs);

	glGenVertexArrays(1, &g_vao_pres);
	glBindVertexArray(g_vao_pres);

	static const float verts[] = {
		-1.0f, -1.0f,
		 1.0f, -1.0f,
		 1.0f,  1.0f,
		-1.0f,  1.0f
	};
	glGenBuffers(1, &g_vbo_pres);
	glBindBuffer(GL_ARRAY_BUFFER, g_vbo_pres);
	glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void *)0);

	glUseProgram(g_prog_pres);
	glUniform1i(glGetUniformLocation(g_prog_pres, "uTex"), 0);
}

static int
ios_bind_layer_storage(void)
{
	if (!g_eagl_ctx || !g_eagl_layer)
		return -1;
	[EAGLContext setCurrentContext:g_eagl_ctx];

	if (!g_present_fbo)
		glGenFramebuffers(1, &g_present_fbo);
	if (!g_color_rbo)
		glGenRenderbuffers(1, &g_color_rbo);

	glBindFramebuffer(GL_FRAMEBUFFER, g_present_fbo);
	glBindRenderbuffer(GL_RENDERBUFFER, g_color_rbo);
	if (![g_eagl_ctx renderbufferStorage:GL_RENDERBUFFER fromDrawable:g_eagl_layer])
		return -1;
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
	                          GL_RENDERBUFFER, g_color_rbo);

	GLint rw = 0, rh = 0;
	glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &rw);
	glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &rh);
	if (rw > 0 && rh > 0) {
		g_fb_w = (uint32_t)rw;
		g_fb_h = (uint32_t)rh;
	}
	return (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) ? 0 : -1;
}

void
lam_ios_attach_layer(void *native_layer, uint32_t fb_w, uint32_t fb_h, float scale)
{
	g_eagl_layer = (__bridge CAEAGLLayer *)native_layer;
	if (fb_w > 0) g_fb_w = fb_w;
	if (fb_h > 0) g_fb_h = fb_h;
	if (scale >= 1.0f && scale <= 6.0f) {
		g_scale = scale;
		lam_set_dpi_scale(scale);
	}
	if (g_eagl_ctx && g_eagl_layer && ios_bind_layer_storage() == 0)
		lam_mobile_surface_resized(g_fb_w, g_fb_h, g_scale);
}

void
lam_ios_detach_layer(void)
{
	g_eagl_layer = nil;
}

void
lam_ios_set_paused(int paused)
{
	g_paused = paused ? 1 : 0;
}

static const char *
ios_clip_get(void *ud)
{
	(void)ud;
	NSString *s = [UIPasteboard generalPasteboard].string;
	if (!s)
		return NULL;
	const char *utf8 = [s UTF8String];
	if (!utf8)
		return NULL;
	size_t n = strlen(utf8) + 1u;
	char *next = (char *)realloc(g_clip_buf, n);
	if (!next)
		return NULL;
	g_clip_buf = next;
	memcpy(g_clip_buf, utf8, n);
	return g_clip_buf;
}

static void
ios_clip_set(void *ud, const char *text)
{
	(void)ud;
	if (!text)
		return;
	NSString *s = [NSString stringWithUTF8String:text];
	if (s)
		[UIPasteboard generalPasteboard].string = s;
}

/* Reusable native UIView host for iOS apps (touches, safeAreaInsets, UIKeyInput). */
@interface LamIOSView : UIView <UIKeyInput>
@property (nonatomic, assign) UIKeyboardType lamKeyboardType;
@end

#if __has_feature(objc_arc)
static __weak LamIOSView *g_ios_view = nil;
#else
static LamIOSView *g_ios_view = nil;
#endif

static void
ios_show_ime(void *ud, int flags)
{
	(void)ud;
	LamIOSView *v = g_ios_view;
	if (!v)
		return;
	dispatch_async(dispatch_get_main_queue(), ^{
		v.lamKeyboardType = (flags & LAM_INPUT_NUMERIC)
		                    ? UIKeyboardTypeDecimalPad
		                    : UIKeyboardTypeDefault;
		[v becomeFirstResponder];
	});
}

static void
ios_hide_ime(void *ud)
{
	(void)ud;
	LamIOSView *v = g_ios_view;
	if (!v)
		return;
	dispatch_async(dispatch_get_main_queue(), ^{
		[v resignFirstResponder];
	});
}

@implementation LamIOSView

+ (Class)layerClass
{
	return [CAEAGLLayer class];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	self = [super initWithFrame:frame];
	if (self) {
		self.multipleTouchEnabled = YES;
		self.contentScaleFactor = [UIScreen mainScreen].scale;
		CAEAGLLayer *layer = (CAEAGLLayer *)self.layer;
		layer.opaque = YES;
		layer.drawableProperties = @{
			kEAGLDrawablePropertyRetainedBacking : @NO,
			kEAGLDrawablePropertyColorFormat     : kEAGLColorFormatRGBA8,
		};
		g_ios_view = self;
		lam_mobile_ops_t ops = {
			.show_ime      = ios_show_ime,
			.hide_ime      = ios_hide_ime,
			.clipboard_get = ios_clip_get,
			.clipboard_set = ios_clip_set,
			.ud            = NULL,
		};
		lam_mobile_set_ops(&ops);
	}
	return self;
}

- (void)dealloc
{
	if (g_ios_view == self)
		g_ios_view = nil;
#if !__has_feature(objc_arc)
	[super dealloc];
#endif
}

- (void)safeAreaInsetsDidChange
{
	[super safeAreaInsetsDidChange];
	UIEdgeInsets in = self.safeAreaInsets;
	lam_mobile_set_safe_insets((float)in.top, (float)in.right,
	                           (float)in.bottom, (float)in.left);
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	float sc = (float)self.contentScaleFactor;
	uint32_t pw = (uint32_t)(self.bounds.size.width * sc + 0.5f);
	uint32_t ph = (uint32_t)(self.bounds.size.height * sc + 0.5f);
	lam_ios_attach_layer((__bridge void *)self.layer, pw, ph, sc);
	UIEdgeInsets in = self.safeAreaInsets;
	lam_mobile_set_safe_insets((float)in.top, (float)in.right,
	                           (float)in.bottom, (float)in.left);
}

- (BOOL)canBecomeFirstResponder { return YES; }
- (BOOL)hasText                 { return YES; }
- (UIKeyboardType)keyboardType  { return self.lamKeyboardType; }

- (void)insertText:(NSString *)text
{
	if (!text) return;
	const char *utf8 = [text UTF8String];
	if (utf8)
		lam_mobile_commit_utf8(utf8);
}

- (void)deleteBackward
{
	lam_mobile_key_event(LAM_KEY_BACKSPACE, 1, 0);
	lam_mobile_key_event(LAM_KEY_BACKSPACE, 0, 0);
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	(void)event;
	float sc = (float)self.contentScaleFactor;
	for (UITouch *t in touches) {
		CGPoint p = [t locationInView:self];
		lam_mobile_touch_down((int32_t)(uintptr_t)t, (float)p.x * sc, (float)p.y * sc);
	}
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	(void)event;
	float sc = (float)self.contentScaleFactor;
	for (UITouch *t in touches) {
		CGPoint p = [t locationInView:self];
		lam_mobile_touch_move((int32_t)(uintptr_t)t, (float)p.x * sc, (float)p.y * sc);
	}
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	(void)event;
	float sc = (float)self.contentScaleFactor;
	for (UITouch *t in touches) {
		CGPoint p = [t locationInView:self];
		lam_mobile_touch_up((int32_t)(uintptr_t)t, (float)p.x * sc, (float)p.y * sc);
	}
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	(void)event;
	for (UITouch *t in touches)
		lam_mobile_touch_cancel((int32_t)(uintptr_t)t);
}

@end

static void
ios_gl_init(uint32_t *w, uint32_t *h)
{
	g_eagl_ctx = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES3];
	if (g_eagl_ctx) {
		[EAGLContext setCurrentContext:g_eagl_ctx];
		if (g_eagl_layer)
			(void)ios_bind_layer_storage();
		ios_present_pipeline_init();
	}
	if (w) *w = g_fb_w;
	if (h) *h = g_fb_h;
	lam_set_dpi_scale(g_scale);
	g_alive = 1;
}

static void
ios_gl_flush(void)
{
	if (g_paused || !g_eagl_ctx || !g_present_fbo || !g_color_rbo)
		return;
	[EAGLContext setCurrentContext:g_eagl_ctx];
	if (!g_prog_pres)
		ios_present_pipeline_init();

	glBindFramebuffer(GL_FRAMEBUFFER, g_present_fbo);
	glViewport(0, 0, (GLsizei)g_fb_w, (GLsizei)g_fb_h);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_SCISSOR_TEST);
	glClear(GL_COLOR_BUFFER_BIT);

	glUseProgram(g_prog_pres);
	glBindVertexArray(g_vao_pres);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, g_tex);
	glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

	glBindRenderbuffer(GL_RENDERBUFFER, g_color_rbo);
	[g_eagl_ctx presentRenderbuffer:GL_RENDERBUFFER];
}

static void
ios_gl_deinit(void)
{
	g_alive = 0;
	if (g_eagl_ctx) {
		[EAGLContext setCurrentContext:g_eagl_ctx];
		if (g_prog_pres)   { glDeleteProgram(g_prog_pres); g_prog_pres = 0; }
		if (g_vbo_pres)    { glDeleteBuffers(1, &g_vbo_pres); g_vbo_pres = 0; }
		if (g_vao_pres)    { glDeleteVertexArrays(1, &g_vao_pres); g_vao_pres = 0; }
		if (g_color_rbo)   { glDeleteRenderbuffers(1, &g_color_rbo); g_color_rbo = 0; }
		if (g_present_fbo) { glDeleteFramebuffers(1, &g_present_fbo); g_present_fbo = 0; }
		[EAGLContext setCurrentContext:nil];
#if !__has_feature(objc_arc)
		[g_eagl_ctx release];
#endif
		g_eagl_ctx = nil;
	}
	free(g_clip_buf);
	g_clip_buf = NULL;
}

static int   ios_gl_running(void)               { return g_alive; }
static void  ios_gl_set_title(const char *t)    { (void)t; }
static void  ios_gl_set_cursor(int c)           { (void)c; }
static float ios_gl_content_scale(void)         { return g_scale; }
static void  ios_gl_resize(uint32_t w, uint32_t h)
{
	if (w > 0 && h > 0) {
		g_fb_w = w;
		g_fb_h = h;
		lam_fbo_resize(w, h);
	}
}

void
ios_gl_construct(void)
{
	lam_ios_gl.init          = ios_gl_init;
	lam_ios_gl.flush         = ios_gl_flush;
	lam_ios_gl.deinit        = ios_gl_deinit;
	lam_ios_gl.running       = ios_gl_running;
	lam_ios_gl.set_title     = ios_gl_set_title;
	lam_ios_gl.resize        = ios_gl_resize;
	lam_ios_gl.set_cursor    = ios_gl_set_cursor;
	lam_ios_gl.content_scale = ios_gl_content_scale;
}
