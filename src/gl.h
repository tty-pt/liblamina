/*
 * @file gl.h
 * @brief Internal OpenGL utility layer for the liblamina engine.
 */

#ifndef LAM_GL_H
#define LAM_GL_H

#define GL_GLEXT_PROTOTYPES 1

#if defined(__APPLE__)
# include <TargetConditionals.h>
# if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#  ifndef LAM_GLES3
#   define LAM_GLES3 1
#  endif
#  ifndef LAM_NO_GLFW
#   define LAM_NO_GLFW 1
#  endif
#  define GLES_SILENCE_DEPRECATION
#  include <OpenGLES/ES3/gl.h>
#  ifndef GL_BGRA
#   define GL_BGRA GL_RGBA
#  endif
# else
#  define GL_SILENCE_DEPRECATION
#  include <OpenGL/glext.h>
#  include <OpenGL/gl3.h>
# endif
#elif defined(__ANDROID__) || defined(LAM_GLES3)
# ifndef LAM_GLES3
#  define LAM_GLES3 1
# endif
# ifndef LAM_NO_GLFW
#  define LAM_NO_GLFW 1
# endif
# include <GLES3/gl3.h>
# ifndef GL_BGRA
#  define GL_BGRA GL_RGBA
# endif
#else
# ifndef _WIN32
#  define GLEW_STATIC
# endif
# include <GL/glew.h>
# include <GL/gl.h>
#endif

#ifdef LAM_GLES3
# define LAM_GLSL_HDR "#version 300 es\nprecision highp float;\n"
#else
# define LAM_GLSL_HDR "#version 330 core\n"
#endif

#include <stdint.h>

/* Off-screen framebuffer object used as the engine’s main render target. */
extern GLuint g_fbo;

/* Dummy vertex array (required by core profile). */
extern GLuint g_vao_dummy;

/* Uniform locations for the texture drawing program. */
extern GLint g_uProj_tex;
extern GLint g_uDst_tex;
extern GLint g_uUV_tex;
extern GLint g_uTint_tex;
extern GLint g_uSampler;

/* Active texture drawing shader program. */
extern GLuint g_prog_tex;

/* Global orthographic projection matrix. */
extern float lam_ortho_M[16];

/* 3D Depth buffer and pipeline */
extern GLuint g_rbo_depth;
extern GLuint g_prog_3d;
extern GLint g_uMVP_3d;
extern GLint g_uV0_3d, g_uV1_3d, g_uV2_3d, g_uV3_3d;
extern GLint g_uUV_3d;
extern GLint g_uTint_3d;
extern GLint g_uSampler_3d;

/* Vertex shader source for solid-color fills. */
extern const char *VS_FILL;

void lam_ortho(float w, float h, float *m);
GLuint lam_link(GLuint vs, GLuint fs);
GLuint lam_compile(GLenum type, const char *src);
void lam_set_viewport(GLuint fbo, uint32_t w, uint32_t h);
void lam_reset_viewport(void);
void lam_apply_ortho(GLint uProj);
GLuint lam_current_fbo(void);

void lam_tex_draw_quad_3d(uint32_t ref,
                          const float v0[3], const float v1[3],
                          const float v2[3], const float v3[3],
                          uint32_t cx, uint32_t cy,
                          uint32_t sw, uint32_t sh,
                          uint32_t tint);

int lam_has_gl(void);

extern GLuint g_view_fbo;
extern uint32_t g_view_w, g_view_h;

void lam_gl_draw_tex_rect(GLuint tex_id, uint32_t tw, uint32_t th,
                          uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh,
                          int32_t dx, int32_t dy, uint32_t dw, uint32_t dh,
                          uint32_t tint);

void lam_gl_draw_tex_rect_f(uint32_t tex_id, uint32_t tw, uint32_t th,
                            uint32_t sx, uint32_t sy, uint32_t sw, uint32_t sh,
                            float dx, float dy, float dw, float dh,
                            uint32_t tint);

int lam_gl_tex_lookup(uint32_t ref, uint32_t *out_id, uint32_t *out_w, uint32_t *out_h);

#endif /* LAM_GL_H */
