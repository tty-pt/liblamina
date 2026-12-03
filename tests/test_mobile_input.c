/**
 * test_mobile_input.c - Unit tests for liblamina pure-C mobile input, IME,
 * multi-touch pointer/scroll state machine, and safe-area insets.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ttypt/lam.h>
#include <ttypt/lam-mobile.h>

#define MAX_LOG 64

static lam_event_t g_log[MAX_LOG];
static size_t g_log_n = 0;

static void reset_log(void)
{
	g_log_n = 0;
	memset(g_log, 0, sizeof(g_log));
}

static void on_ev(const lam_event_t *ev, void *user)
{
	(void)user;
	if (g_log_n < MAX_LOG)
		g_log[g_log_n++] = *ev;
}

typedef struct {
	int ime_shows;
	int ime_hides;
	int last_flags;
} host_stub_t;

static void stub_show_ime(void *ud, int flags)
{
	host_stub_t *s = (host_stub_t *)ud;
	s->ime_shows++;
	s->last_flags = flags;
}

static void stub_hide_ime(void *ud)
{
	host_stub_t *s = (host_stub_t *)ud;
	s->ime_hides++;
}

static void test_safe_insets(void)
{
	lam_safe_insets_t in;
	lam_safe_insets(&in);
	assert(in.top == 0.0f && in.right == 0.0f && in.bottom == 0.0f && in.left == 0.0f);

	lam_mobile_set_safe_insets(48.0f, 0.0f, 34.0f, 12.0f);
	lam_safe_insets(&in);
	assert(fabsf(in.top - 48.0f) < 1e-4f);
	assert(fabsf(in.right - 0.0f) < 1e-4f);
	assert(fabsf(in.bottom - 34.0f) < 1e-4f);
	assert(fabsf(in.left - 12.0f) < 1e-4f);

	/* Negative values must clamp to 0 */
	lam_mobile_set_safe_insets(-5.0f, -1.0f, 20.0f, 0.0f);
	lam_safe_insets(&in);
	assert(in.top == 0.0f && in.right == 0.0f && fabsf(in.bottom - 20.0f) < 1e-4f);
	lam_mobile_set_safe_insets(0.0f, 0.0f, 0.0f, 0.0f);
	printf("  test_safe_insets: PASS\n");
}

static void test_ime_ops(void)
{
	host_stub_t st = { 0, 0, 0 };
	lam_mobile_ops_t ops = {
		.show_ime = stub_show_ime,
		.hide_ime = stub_hide_ime,
		.ud = &st
	};
	lam_mobile_set_ops(&ops);

	lam_ime_show(3);
	assert(st.ime_shows == 1 && st.last_flags == 3);
	lam_ime_hide();
	assert(st.ime_hides == 1);

	lam_mobile_set_ops(NULL);
	lam_ime_show(1);
	lam_ime_hide();
	assert(st.ime_shows == 1 && st.ime_hides == 1);
	printf("  test_ime_ops: PASS\n");
}

static void test_tap_and_dpi_scaling(void)
{
	lam_set_dpi_scale(2.0f);
	lam_mobile_touch_reset();
	reset_log();

	/* Single tap at physical (200, 400) -> logical (100, 200) */
	lam_mobile_touch_down(1, 200.0f, 400.0f);
	int32_t mx = 0, my = 0;
	lam_mouse_pos(&mx, &my);
	assert(mx == 100 && my == 200);

	lam_mobile_touch_up(1, 202.0f, 402.0f);

	assert(g_log_n == 3);
	assert(g_log[0].type == LAM_EV_MOUSE_MOVE && g_log[0].x == 100 && g_log[0].y == 200);
	assert(g_log[1].type == LAM_EV_MOUSE_BTN && g_log[1].code == 0 && g_log[1].action == 1);
	assert(g_log[2].type == LAM_EV_MOUSE_BTN && g_log[2].code == 0 && g_log[2].action == 0);

	lam_mouse_pos(&mx, &my);
	assert(mx == 101 && my == 201);

	lam_set_dpi_scale(1.0f);
	printf("  test_tap_and_dpi_scaling: PASS\n");
}

static void test_drag_scroll_and_cancel(void)
{
	lam_set_dpi_scale(1.0f);
	lam_mobile_touch_reset();
	reset_log();

	/* Start touch, drag 40dp vertically -> transitions from tap into scroll */
	lam_mobile_touch_down(7, 100.0f, 200.0f);
	lam_mobile_touch_move(7, 100.0f, 240.0f);
	lam_mobile_touch_move(7, 100.0f, 260.0f);
	lam_mobile_touch_up(7, 100.0f, 260.0f);

	int saw_press = 0, saw_release = 0, saw_scroll = 0;
	float total_dy = 0.0f;
	for (size_t i = 0; i < g_log_n; i++) {
		if (g_log[i].type == LAM_EV_MOUSE_BTN && g_log[i].action == 1)
			saw_press++;
		if (g_log[i].type == LAM_EV_MOUSE_BTN && g_log[i].action == 0)
			saw_release++;
		if (g_log[i].type == LAM_EV_SCROLL) {
			saw_scroll++;
			total_dy += g_log[i].dy;
		}
	}
	assert(saw_press == 1);
	assert(saw_release == 1);
	assert(saw_scroll >= 2);
	assert(total_dy > 0.0f);

	/* Touch cancel releases active primary pointer cleanly */
	reset_log();
	lam_mobile_touch_down(9, 50.0f, 60.0f);
	lam_mobile_touch_cancel(9);
	assert(g_log_n == 3);
	assert(g_log[2].type == LAM_EV_MOUSE_BTN && g_log[2].action == 0);
	printf("  test_drag_scroll_and_cancel: PASS\n");
}

static void test_multitouch_primary_handoff(void)
{
	lam_set_dpi_scale(1.0f);
	lam_mobile_touch_reset();
	reset_log();

	lam_mobile_touch_down(10, 10.0f, 20.0f);
	lam_mobile_touch_down(11, 80.0f, 90.0f); /* secondary finger */
	lam_mobile_touch_up(10, 10.0f, 20.0f);   /* primary lifts -> hands off to 11 */
	lam_mobile_touch_up(11, 80.0f, 90.0f);

	/* Only 1 press and 1 release for the whole gesture */
	int presses = 0, releases = 0;
	for (size_t i = 0; i < g_log_n; i++) {
		if (g_log[i].type == LAM_EV_MOUSE_BTN && g_log[i].action == 1)
			presses++;
		if (g_log[i].type == LAM_EV_MOUSE_BTN && g_log[i].action == 0)
			releases++;
	}
	assert(presses == 1 && releases == 1);
	printf("  test_multitouch_primary_handoff: PASS\n");
}

static void test_utf8_ime_and_keys(void)
{
	reset_log();
	/* 1-byte 'A', 2-byte 'ã' (U+00E3), 3-byte '€' (U+20AC), 4-byte '😀' (U+1F600), newline */
	lam_mobile_commit_utf8("A\xC3\xA3\xE2\x82\xAC\xF0\x9F\x98\x80\n");

	assert(g_log_n == 6);
	assert(g_log[0].type == LAM_EV_CHAR && g_log[0].code == 'A');
	assert(g_log[1].type == LAM_EV_CHAR && g_log[1].code == 0x00E3);
	assert(g_log[2].type == LAM_EV_CHAR && g_log[2].code == 0x20AC);
	assert(g_log[3].type == LAM_EV_CHAR && g_log[3].code == 0x1F600);
	/* '\n' maps to GLFW_KEY_ENTER (257) press + release */
	assert(g_log[4].type == LAM_EV_KEY && g_log[4].code == 257 && g_log[4].action == 1);
	assert(g_log[5].type == LAM_EV_KEY && g_log[5].code == 257 && g_log[5].action == 0);

	/* Invalid / overlong UTF-8 must be rejected cleanly (0 events) */
	reset_log();
	lam_mobile_commit_utf8("\xC0\xAF\xED\xA0\x80\xFF");
	assert(g_log_n == 0);

	/* Explicit key event + surface resize */
	lam_mobile_key_event(259, 1, 0);
	lam_mobile_surface_resized(1080, 2400, 3.0f);
	assert(g_log_n == 2);
	assert(g_log[0].type == LAM_EV_KEY && g_log[0].code == 259 && g_log[0].action == 1);
	assert(g_log[1].type == LAM_EV_RESIZE && g_log[1].x == 360 && g_log[1].y == 800);
	assert(fabsf(lam_get_dpi_scale() - 3.0f) < 1e-4f);
	lam_set_dpi_scale(1.0f);
	printf("  test_utf8_ime_and_keys: PASS\n");
}

int main(void)
{
	printf("Running test_mobile_input...\n");
	lam_event_reg(on_ev, NULL);

	test_safe_insets();
	test_ime_ops();
	test_tap_and_dpi_scaling();
	test_drag_scroll_and_cancel();
	test_multitouch_primary_handoff();
	test_utf8_ime_and_keys();

	printf("All test_mobile_input tests passed!\n");
	return 0;
}
