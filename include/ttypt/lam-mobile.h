/**
 * @file lam-mobile.h
 * @brief Native mobile host bridge (Android EGL/GLES3 & iOS GLES3/Metal) for liblamina.
 *
 * Keeps the public <ttypt/lam.h> API completely unchanged so existing apps
 * compile unmodified for mobile and desktop. Desktop builds provide safe
 * no-op defaults (zero safe-area insets, no-op IME show/hide).
 */

#ifndef LAM_MOBILE_H
#define LAM_MOBILE_H
#ifndef TTYPT_LAM_MOBILE_H
#define TTYPT_LAM_MOBILE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Logical-dp safe-area insets (notch, Dynamic Island, gesture bar). */
typedef struct {
	float top;
	float right;
	float bottom;
	float left;
} lam_safe_insets_t;

/** Optional host callbacks for mobile soft keyboard (IME) and clipboard. */
typedef struct {
	void (*show_ime)(void *ud, int flags);
	void (*hide_ime)(void *ud);
	const char *(*clipboard_get)(void *ud);
	void (*clipboard_set)(void *ud, const char *text);
	void *ud;
} lam_mobile_ops_t;

/** Register mobile host callbacks (IME show/hide & clipboard). */
void lam_mobile_set_ops(const lam_mobile_ops_t *ops);

/** Update logical-dp safe-area insets from Android WindowInsets / iOS UIView.safeAreaInsets. */
void lam_mobile_set_safe_insets(float top, float right, float bottom, float left);

/** Query current logical-dp safe-area insets (zeros on desktop). */
void lam_safe_insets(lam_safe_insets_t *out);

/** Request soft-keyboard presentation (flags: LAM_INPUT_MULTILINE / LAM_INPUT_NUMERIC). */
void lam_ime_show(int flags);

/** Dismiss the soft keyboard if visible. */
void lam_ime_hide(void);

/**
 * Multi-touch & IME ingestion hooks (called from Android JNI / iOS UIView).
 * Coordinates (px_x, px_y) are in physical surface pixels and are automatically
 * scaled by lam_get_dpi_scale() into logical dp matching desktop liblamina.
 */
void lam_mobile_touch_down(int32_t pointer_id, float px_x, float px_y);
void lam_mobile_touch_move(int32_t pointer_id, float px_x, float px_y);
void lam_mobile_touch_up(int32_t pointer_id, float px_x, float px_y);
void lam_mobile_touch_cancel(int32_t pointer_id);
void lam_mobile_touch_reset(void);

/** Commit UTF-8 text from mobile IME, emitting LAM_EV_CHAR (and LAM_EV_KEY for '\n'). */
void lam_mobile_commit_utf8(const char *utf8);

/** Forward a key event (e.g. LAM_KEY_BACKSPACE, LAM_KEY_ENTER, hardware keyboard). */
void lam_mobile_key_event(uint32_t lam_key, int action, int mods);

/** Notify liblamina of a mobile surface resize / density update. */
void lam_mobile_surface_resized(uint32_t fb_w, uint32_t fb_h, float content_scale);

/** Android ANativeWindow / EGL lifecycle hooks (src/android_egl.c). */
void lam_android_set_window(void *anative_window, uint32_t w, uint32_t h, float density);
void lam_android_surface_lost(void);
void lam_android_set_paused(int paused);

/** iOS CAEAGLLayer / CAMetalLayer lifecycle hooks (src/ios_gl.m). */
void lam_ios_attach_layer(void *native_layer, uint32_t fb_w, uint32_t fb_h, float scale);
void lam_ios_detach_layer(void);
void lam_ios_set_paused(int paused);

#ifdef __cplusplus
}
#endif

#endif /* TTYPT_LAM_MOBILE_H */
#endif /* LAM_MOBILE_H */
