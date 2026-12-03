/*
 * Pure-C mobile input, multi-touch -> pointer/scroll translator, UTF-8 IME
 * dispatcher, safe-area inset registry, and mobile clipboard bridge.
 *
 * Zero Android/iOS SDK dependencies: compiles and unit-tests natively on
 * Linux as well as arm64-v8a Android and arm64 iOS.
 */

#include "../include/ttypt/lam.h"
#include "../include/ttypt/lam-mobile.h"
#include "./be.h"
#include "./input.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define LAM_TOUCH_MAX_SLOTS    8
#define LAM_TOUCH_DRAG_SLOP_DP 8.0f
#define LAM_TOUCH_SCROLL_DIV   20.0f

typedef struct {
	int32_t id;
	float   start_x, start_y; /* logical dp at touch_down */
	float   last_x, last_y;   /* logical dp at last move */
	uint8_t active;
	uint8_t dragging;
	uint8_t pad[2];
} lam_touch_slot_t;

lam_input_t lam_input_mobile;

static lam_touch_slot_t g_slots[LAM_TOUCH_MAX_SLOTS];
static int32_t          g_primary_id = -1;
static lam_safe_insets_t g_insets = { 0.0f, 0.0f, 0.0f, 0.0f };
static lam_mobile_ops_t  g_ops    = { 0 };

static float
mobile_scale(void)
{
	float s = lam_get_dpi_scale();
	return (s >= 1.0f && s <= 6.0f) ? s : 1.0f;
}

static lam_touch_slot_t *
find_slot(int32_t id)
{
	for (int i = 0; i < LAM_TOUCH_MAX_SLOTS; i++) {
		if (g_slots[i].active && g_slots[i].id == id)
			return &g_slots[i];
	}
	return NULL;
}

static lam_touch_slot_t *
alloc_slot(int32_t id)
{
	lam_touch_slot_t *existing = find_slot(id);
	if (existing)
		return existing;
	for (int i = 0; i < LAM_TOUCH_MAX_SLOTS; i++) {
		if (!g_slots[i].active) {
			memset(&g_slots[i], 0, sizeof(g_slots[i]));
			g_slots[i].id = id;
			g_slots[i].active = 1;
			return &g_slots[i];
		}
	}
	return NULL;
}

static int
active_touch_count(void)
{
	int n = 0;
	for (int i = 0; i < LAM_TOUCH_MAX_SLOTS; i++)
		if (g_slots[i].active)
			n++;
	return n;
}

void
lam_mobile_set_ops(const lam_mobile_ops_t *ops)
{
	if (ops)
		g_ops = *ops;
	else
		memset(&g_ops, 0, sizeof(g_ops));
}

void
lam_mobile_set_safe_insets(float top, float right, float bottom, float left)
{
	g_insets.top    = top    > 0.0f ? top    : 0.0f;
	g_insets.right  = right  > 0.0f ? right  : 0.0f;
	g_insets.bottom = bottom > 0.0f ? bottom : 0.0f;
	g_insets.left   = left   > 0.0f ? left   : 0.0f;
}

void
lam_safe_insets(lam_safe_insets_t *out)
{
	if (out)
		*out = g_insets;
}

void
lam_ime_show(int flags)
{
	if (g_ops.show_ime)
		g_ops.show_ime(g_ops.ud, flags);
}

void
lam_ime_hide(void)
{
	if (g_ops.hide_ime)
		g_ops.hide_ime(g_ops.ud);
}

void
lam_mobile_touch_reset(void)
{
	memset(g_slots, 0, sizeof(g_slots));
	g_primary_id = -1;
}

void
lam_mobile_touch_down(int32_t pointer_id, float px_x, float px_y)
{
	float s = mobile_scale();
	float lx = px_x / s;
	float ly = px_y / s;

	lam_touch_slot_t *slot = alloc_slot(pointer_id);
	if (!slot)
		return;
	slot->start_x = lx;
	slot->start_y = ly;
	slot->last_x  = lx;
	slot->last_y  = ly;
	slot->dragging = 0;

	if (g_primary_id < 0 || active_touch_count() == 1) {
		g_primary_id = pointer_id;
		int32_t ix = (int32_t)lroundf(lx);
		int32_t iy = (int32_t)lroundf(ly);
		input_set_mouse_pos(ix, iy);

		lam_event_t mv = {0};
		mv.type = LAM_EV_MOUSE_MOVE;
		mv.x = ix;
		mv.y = iy;
		input_emit_event(&mv);

		lam_event_t btn = {0};
		btn.type   = LAM_EV_MOUSE_BTN;
		btn.x      = ix;
		btn.y      = iy;
		btn.code   = 0; /* primary button */
		btn.action = 1; /* press */
		input_emit_event(&btn);
		input_call(0, 1, 2);
	}
}

void
lam_mobile_touch_move(int32_t pointer_id, float px_x, float px_y)
{
	lam_touch_slot_t *slot = find_slot(pointer_id);
	if (!slot)
		return;

	float s = mobile_scale();
	float lx = px_x / s;
	float ly = px_y / s;
	float dx = lx - slot->last_x;
	float dy = ly - slot->last_y;
	slot->last_x = lx;
	slot->last_y = ly;

	if (pointer_id != g_primary_id)
		return;

	int32_t ix = (int32_t)lroundf(lx);
	int32_t iy = (int32_t)lroundf(ly);
	input_set_mouse_pos(ix, iy);

	if (!slot->dragging) {
		float dist_x = lx - slot->start_x;
		float dist_y = ly - slot->start_y;
		if ((dist_x * dist_x + dist_y * dist_y) >=
		    (LAM_TOUCH_DRAG_SLOP_DP * LAM_TOUCH_DRAG_SLOP_DP)) {
			slot->dragging = 1;
		}
	}

	lam_event_t mv = {0};
	mv.type = LAM_EV_MOUSE_MOVE;
	mv.x = ix;
	mv.y = iy;
	input_emit_event(&mv);
	input_call(0, 0, 3);

	if (slot->dragging && (fabsf(dx) > 0.01f || fabsf(dy) > 0.01f)) {
		lam_event_t sc = {0};
		sc.type = LAM_EV_SCROLL;
		sc.x    = ix;
		sc.y    = iy;
		sc.dx   = dx / LAM_TOUCH_SCROLL_DIV;
		sc.dy   = dy / LAM_TOUCH_SCROLL_DIV;
		input_emit_event(&sc);
	}
}

static void
touch_finish(int32_t pointer_id, float px_x, float px_y, int cancelled)
{
	lam_touch_slot_t *slot = find_slot(pointer_id);
	if (!slot)
		return;

	int was_primary = (pointer_id == g_primary_id);
	slot->active = 0;
	slot->dragging = 0;

	if (was_primary) {
		float s = mobile_scale();
		int32_t ix = (int32_t)lroundf(px_x / s);
		int32_t iy = (int32_t)lroundf(px_y / s);
		if (!cancelled)
			input_set_mouse_pos(ix, iy);

		g_primary_id = -1;
		for (int i = 0; i < LAM_TOUCH_MAX_SLOTS; i++) {
			if (g_slots[i].active) {
				g_primary_id = g_slots[i].id;
				int32_t nx = (int32_t)lroundf(g_slots[i].last_x);
				int32_t ny = (int32_t)lroundf(g_slots[i].last_y);
				input_set_mouse_pos(nx, ny);
				lam_event_t mv = {0};
				mv.type = LAM_EV_MOUSE_MOVE;
				mv.x = nx;
				mv.y = ny;
				input_emit_event(&mv);
				return;
			}
		}

		lam_event_t btn = {0};
		btn.type   = LAM_EV_MOUSE_BTN;
		btn.x      = ix;
		btn.y      = iy;
		btn.code   = 0;
		btn.action = 0; /* release */
		input_emit_event(&btn);
		input_call(0, 0, 2);
	}
}

void
lam_mobile_touch_up(int32_t pointer_id, float px_x, float px_y)
{
	touch_finish(pointer_id, px_x, px_y, 0);
}

void
lam_mobile_touch_cancel(int32_t pointer_id)
{
	lam_touch_slot_t *slot = find_slot(pointer_id);
	if (!slot)
		return;
	float s = mobile_scale();
	touch_finish(pointer_id, slot->last_x * s, slot->last_y * s, 1);
}

void
lam_mobile_key_event(uint32_t lam_key, int action, int mods)
{
	lam_event_t ev = {0};
	ev.type   = LAM_EV_KEY;
	ev.code   = lam_key;
	ev.action = action;
	ev.mods   = mods;
	lam_mouse_pos(&ev.x, &ev.y);
	input_emit_event(&ev);

	if (lam_key <= 348u)
		input_call((unsigned short)lam_key, action ? 1u : 0u, 1);
}

/* Strict RFC 3629 UTF-8 decoder -> LAM_EV_CHAR / LAM_EV_KEY(ENTER). */
void
lam_mobile_commit_utf8(const char *utf8)
{
	if (!utf8)
		return;

	const unsigned char *p = (const unsigned char *)utf8;
	while (*p) {
		uint32_t cp = 0;
		unsigned char c0 = p[0];

		if (c0 < 0x80u) {
			cp = c0;
			p += 1;
		} else if ((c0 & 0xE0u) == 0xC0u && (p[1] & 0xC0u) == 0x80u) {
			cp = ((uint32_t)(c0 & 0x1Fu) << 6) | (uint32_t)(p[1] & 0x3Fu);
			p += 2;
			if (cp < 0x80u)
				continue; /* reject overlong */
		} else if ((c0 & 0xF0u) == 0xE0u &&
		           (p[1] & 0xC0u) == 0x80u &&
		           (p[2] & 0xC0u) == 0x80u) {
			cp = ((uint32_t)(c0 & 0x0Fu) << 12) |
			     ((uint32_t)(p[1] & 0x3Fu) << 6) |
			      (uint32_t)(p[2] & 0x3Fu);
			p += 3;
			if (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu))
				continue; /* reject overlong / UTF-16 surrogate */
		} else if ((c0 & 0xF8u) == 0xF0u &&
		           (p[1] & 0xC0u) == 0x80u &&
		           (p[2] & 0xC0u) == 0x80u &&
		           (p[3] & 0xC0u) == 0x80u) {
			cp = ((uint32_t)(c0 & 0x07u) << 18) |
			     ((uint32_t)(p[1] & 0x3Fu) << 12) |
			     ((uint32_t)(p[2] & 0x3Fu) << 6) |
			      (uint32_t)(p[3] & 0x3Fu);
			p += 4;
			if (cp < 0x10000u || cp > 0x10FFFFu)
				continue; /* reject overlong / out-of-range */
		} else {
			p += 1; /* skip invalid byte */
			continue;
		}

		if (cp == '\n' || cp == '\r') {
			lam_mobile_key_event(LAM_KEY_ENTER, 1, 0);
			lam_mobile_key_event(LAM_KEY_ENTER, 0, 0);
			continue;
		}
		if (cp == '\b' || cp == 0x7Fu) {
			lam_mobile_key_event(LAM_KEY_BACKSPACE, 1, 0);
			lam_mobile_key_event(LAM_KEY_BACKSPACE, 0, 0);
			continue;
		}

		lam_event_t ev = {0};
		ev.type   = LAM_EV_CHAR;
		ev.code   = cp;
		ev.action = 1;
		lam_mouse_pos(&ev.x, &ev.y);
		input_emit_event(&ev);
	}
}

void
lam_mobile_surface_resized(uint32_t fb_w, uint32_t fb_h, float content_scale)
{
	if (content_scale >= 1.0f && content_scale <= 6.0f)
		lam_set_dpi_scale(content_scale);
	if (fb_w > 0 && fb_h > 0)
		lam_fbo_resize(fb_w, fb_h);

	float s = mobile_scale();
	lam_event_t ev = {0};
	ev.type = LAM_EV_RESIZE;
	ev.x    = (int32_t)lroundf((float)fb_w / s);
	ev.y    = (int32_t)lroundf((float)fb_h / s);
	input_emit_event(&ev);
	input_call(0, 0, 4);
}

#ifdef LAM_NO_GLFW
const char *
lam_clipboard_get_text(void)
{
	return g_ops.clipboard_get ? g_ops.clipboard_get(g_ops.ud) : NULL;
}

void
lam_clipboard_set_text(const char *text)
{
	if (g_ops.clipboard_set && text)
		g_ops.clipboard_set(g_ops.ud, text);
}
#endif

static void
mobile_input_init(int flags)
{
	(void)flags;
	lam_mobile_touch_reset();
}

static void
mobile_input_poll(void)
{
	/* Mobile events are pushed asynchronously by Android JNI / iOS UIView. */
}

static void
mobile_input_deinit(void)
{
	lam_mobile_touch_reset();
}

void
input_mobile_construct(void)
{
	lam_input_mobile.init   = mobile_input_init;
	lam_input_mobile.deinit = mobile_input_deinit;
	lam_input_mobile.poll   = mobile_input_poll;
}
