/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the button lights (lights.h): their driver, the thread, and the picture's colour from the display. */
#define _GNU_SOURCE
#include "lights.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "battery.h"
#include "chip.h"
#include "kernel_mainline.h"
#include "platform.h"
#include "pp.h"
#include "settings.h"

#define LIGHTS_MAX 32
#define TICK_MS 50       /* while something moves */
#define AMBIENT_MS 100   /* between two looks at the picture */
#define STILL_MS 500     /* the same, once it stopped changing */
#define PLUGGED_MS 10000 /* the charge shows this long after the charger is plugged in */
#ifdef PP_HOST
#define BATTERY_MS 100
#else
#define BATTERY_MS 5000  /* between two looks at the battery: this thread's own, as the menu's stop for a game (battery.c) */
#endif

struct want { int mode, colour, level, cheevo, low, charge, dark; uint32_t accent; };

enum { DARK_NIGHT = 1, DARK_SCREEN = 2 };

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static struct want g_want;
static uint32_t g_accent = 0x15803d; /* until the menu has its colours: Hangar's green (theme.c) */
static int g_known, g_dark, /* DARK_*: why they stay off */ g_thread, g_wake = -1;

int pp_lights_present(void)
{
#ifdef PP_HOST
	return getenv("PP_LIGHTS_DIR") != NULL;
#else
	return pp_chip->lights != NULL;
#endif
}

/* ---- the lights: /sys/class/leds/pp-light0 and on, in the order they are lit in ---- */

static struct { int n, level_fd[LIGHTS_MAX], mix_fd[LIGHTS_MAX]; uint32_t sent[LIGHTS_MAX]; int loaded; } L;

static const char *leds_dir(void) { return pp_env("PP_LIGHTS_DIR", "/sys/class/leds"); }

static int open_in(int i, const char *name)
{
	char path[300];
	snprintf(path, sizeof path, "%s/pp-light%d/%s", leds_dir(), i, name);
#ifdef PP_HOST
	return open(path, O_WRONLY | O_CLOEXEC | O_APPEND); /* a test's plain file: the last line is the newest */
#else
	return open(path, O_WRONLY | O_CLOEXEC);
#endif
}

static void run_modprobe(int load)
{
#ifndef PP_HOST
	const char *const words[] = { "-r", pp_chip->lights };
	char out[120] = "";
	const int rc = load ? pp_module_load(pp_chip->lights, out, sizeof out) : pp_modules_load(words, 2, out, sizeof out);
	if (rc) pp_log_event("lights", "module load=%d rc=%d out='%s'", load, rc, out);
#else
	(void)load;
#endif
}

static int lights_open(void)
{
	if (L.n) return 1;
	run_modprobe(1);
	L.loaded = 1;
	for (int i = 0; i < LIGHTS_MAX; i++) {
		const int level = open_in(i, "brightness"), mix = open_in(i, "multi_intensity");
		if (level < 0 || mix < 0) {
			if (level >= 0) close(level);
			if (mix >= 0) close(mix);
			break;
		}
		L.level_fd[i] = level;
		L.mix_fd[i] = mix;
		L.sent[i] = 0; /* the driver starts dark */
		L.n = i + 1;
	}
	pp_log_event("lights", "open n=%d", L.n);
	return L.n > 0;
}

static void light(int i, uint32_t c)
{
	char text[32];
	if (c == L.sent[i]) return;
	const int n = snprintf(text, sizeof text, "%d %d %d\n", (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255));
	/* The mix alone changes nothing on the light: the level sends it (the kernel's multicolor class). */
	const int ok = write(L.mix_fd[i], text, (size_t)n) == n && (c ? write(L.level_fd[i], "255\n", 4) == 4 : write(L.level_fd[i], "0\n", 2) == 2);
	if (ok) L.sent[i] = c;
}

static void all(uint32_t c)
{
	for (int i = 0; i < L.n; i++) light(i, c);
}

static void lights_close(void)
{
	all(0);
	for (int i = 0; i < L.n; i++) {
		close(L.level_fd[i]);
		close(L.mix_fd[i]);
	}
	if (L.loaded) run_modprobe(0); /* its controller and the 5 V off */
	L.n = L.loaded = 0;
}

/* ---- the picture on the panel ----
 *
 * The kernel's own structures (include/uapi/drm), only what is used here, so that no DRM header is needed. Any program's
 * framebuffer: the kernel hands it to root. Read a pixel here and there, through a mapping that is made for one look, so
 * nothing of a game's is kept. Not the picture's margins: a frame round it (frontend/a133p/bezels) has colours too. */
struct k_plane_res { uint64_t ids; uint32_t count, pad; };
struct k_plane { uint32_t plane_id, crtc_id, fb_id, possible_crtcs, gamma_size, count_formats; uint64_t formats; };
struct k_fb2 { uint32_t fb_id, width, height, pixel_format, flags, handles[4], pitches[4], offsets[4]; uint64_t modifier[4]; };
struct k_map { uint32_t handle, pad; uint64_t offset; };
struct k_close { uint32_t handle, pad; };
struct k_prime { uint32_t handle, flags; int32_t fd; };
struct k_sync { uint64_t flags; };
struct k_cap { uint64_t capability, value; };
#define K_GEM_CLOSE _IOW('d', 0x09, struct k_close)
#define K_CLIENT_CAP _IOW('d', 0x0d, struct k_cap)
#define K_DROP_MASTER _IO('d', 0x1f)
#define K_PRIME_TO_FD _IOWR('d', 0x2d, struct k_prime)
#define K_MAP_DUMB _IOWR('d', 0xb3, struct k_map)
#define K_PLANES _IOWR('d', 0xb5, struct k_plane_res)
#define K_PLANE _IOWR('d', 0xb6, struct k_plane)
#define K_FB2 _IOWR('d', 0xce, struct k_fb2)
#define K_SYNC _IOW('b', 0, struct k_sync)
#define FOURCC(a, b, c, d) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16 | (uint32_t)(d) << 24)
#define COLS 32
#define ROWS 24

static int g_card = -1;

static int read_fb(const struct k_fb2 *fb, uint32_t *px)
{
	const uint32_t f = fb->pixel_format;
	const int wide = f == FOURCC('X', 'R', '2', '4') || f == FOURCC('A', 'R', '2', '4'), swapped = f == FOURCC('X', 'B', '2', '4') || f == FOURCC('A', 'B', '2', '4');
	const int short_ = f == FOURCC('R', 'G', '1', '6');
	const size_t size = (size_t)fb->pitches[0] * fb->height + fb->offsets[0];
	if (!(wide || swapped || short_) || !fb->width || !fb->height || (fb->flags & 2 && fb->modifier[0])) return -EOPNOTSUPP;
	/* A game's comes from the GPU's memory: only its own mapping works. The menu's is the display's. */
	struct k_prime p = { .handle = fb->handles[0], .flags = O_CLOEXEC, .fd = -1 };
	uint8_t *m = MAP_FAILED;
	if (ioctl(g_card, K_PRIME_TO_FD, &p) == 0) m = mmap(NULL, size, PROT_READ, MAP_SHARED, p.fd, 0);
	else p.fd = -1;
	if (m == MAP_FAILED) {
		struct k_map d = { .handle = fb->handles[0] };
		if (ioctl(g_card, K_MAP_DUMB, &d) == 0) m = mmap(NULL, size, PROT_READ, MAP_SHARED, g_card, (off_t)d.offset);
	}
	int n = -EIO;
	if (m != MAP_FAILED) {
		struct k_sync s = { 1 }; /* the start of a read; 1 | 4 its end */
		if (p.fd >= 0) ioctl(p.fd, K_SYNC, &s);
		n = 0;
		for (int y = 0; y < ROWS; y++) {
			const uint8_t *row = m + fb->offsets[0] + (size_t)fb->pitches[0] * (fb->height * 5 / 100 + (size_t)(2 * y + 1) * (fb->height * 83 / 100) / (2 * ROWS));
			for (int x = 0; x < COLS; x++) {
				const size_t at = fb->width / 10 + (size_t)(2 * x + 1) * (fb->width * 8 / 10) / (2 * COLS);
				uint32_t c;
				if (short_) {
					const uint32_t v = ((const volatile uint16_t *)(const void *)row)[at];
					c = (v >> 11) * 255 / 31 << 16 | (v >> 5 & 63) * 255 / 63 << 8 | (v & 31) * 255 / 31;
				} else {
					c = ((const volatile uint32_t *)(const void *)row)[at] & 0xffffff;
					if (swapped) c = (c & 255) << 16 | (c & 0xff00) | c >> 16;
				}
				px[n++] = c;
			}
		}
		s.flags = 1 | 4;
		if (p.fd >= 0) ioctl(p.fd, K_SYNC, &s);
		munmap(m, size);
	}
	if (p.fd >= 0) close(p.fd);
	return n;
}

/* The picture's pixels, sampled; how many, or below 0. */
static int look(uint32_t *px)
{
#ifdef PP_HOST
	/* Host tests: the picture is one colour, $PP_LIGHTS_PICTURE's (a file with RRGGBB). */
	FILE *f = fopen(pp_env("PP_LIGHTS_PICTURE", "/nonexistent"), "r");
	unsigned c = 0;
	if (!f) return -ENOENT;
	const int got = fscanf(f, "%x", &c);
	fclose(f);
	for (int i = 0; i < COLS * ROWS; i++) px[i] = c;
	return got == 1 ? COLS * ROWS : -EIO;
#endif
	uint32_t ids[32];
	if (g_card < 0) return -ENODEV;
	struct k_plane_res r = { .ids = (uint64_t)(uintptr_t)ids, .count = 32 };
	if (ioctl(g_card, K_PLANES, &r) < 0) return -errno;
	int best = -ENOENT;
	for (uint32_t i = 0; i < r.count && i < 32 && best < 0; i++) {
		struct k_plane p = { .plane_id = ids[i] };
		if (ioctl(g_card, K_PLANE, &p) < 0 || !p.fb_id || !p.crtc_id) continue;
		struct k_fb2 fb = { .fb_id = p.fb_id };
		if (ioctl(g_card, K_FB2, &fb) < 0) { best = -errno; continue; }
		best = fb.handles[0] ? read_fb(&fb, px) : -EACCES;
		for (int k = 0; k < 4; k++) {
			struct k_close c = { .handle = fb.handles[k] };
			int seen = !c.handle;
			for (int j = 0; j < k; j++) seen |= fb.handles[j] == c.handle;
			if (!seen) ioctl(g_card, K_GEM_CLOSE, &c);
		}
	}
	return best;
}

/* ---- the thread ---- */

/* Once, as the thread starts: the menu draws then, so it is the display's master. Opened while nothing is (between the
 * menu and a game), this would become it and the game could not draw; it is given back at once in case it did. */
static void card_open(void)
{
#ifndef PP_HOST
	struct k_cap planes = { 2, 1 }; /* DRM_CLIENT_CAP_UNIVERSAL_PLANES: the main plane is listed too */
	g_card = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
	if (g_card < 0) return;
	ioctl(g_card, K_DROP_MASTER);
	ioctl(g_card, K_CLIENT_CAP, &planes);
#endif
}

static int event_pipe(void)
{
	const char *path = pp_env("PP_LIGHTS_EVENT", PP_LIGHTS_EVENT);
	char dir[200];
	snprintf(dir, sizeof dir, "%s", path);
	char *slash = strrchr(dir, '/');
	if (slash) *slash = 0;
	mkdir(dir, 0755);
	if (mkfifo(path, 0600) < 0 && errno != EEXIST) return -1;
	return open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC); /* read and write: no end of file between two games */
}

/* The battery's state now; *came 1 when the charger was plugged in since the last look. */
static enum pp_lights_battery battery_look(int *came)
{
	static int was = -1;
	struct pp_battery b;
	pp_battery_read(pp_env("PP_SYSFS", "/sys"), &b);
	const int plugged = pp_battery_plugged(&b);
	*came = was == 0 && plugged;
	was = plugged;
	return pp_lights_battery_state(b.valid ? b.percent : -1, plugged, b.status == BAT_FULL);
}

static void *lights_main(void *arg)
{
	(void)arg;
	const int events = event_pipe();
	card_open();
	uint32_t px[COLS * ROWS], shown = 0, goal = 0;
	uint64_t effect_at = 0, looked = 0, bat_next = 0, plugged_at = 0;
	enum pp_lights_battery bat = PP_LIGHTS_BAT_NONE;
	int effect = 0, still = 0, failed = 0;
	struct want w = { 0 };
	setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 19);
	for (;;) {
		const uint64_t now = pp_now_ms();
		int wait = -1, over = 0;
		uint32_t bat_colour = 0;
		const int watch = w.low || w.charge;
		if (watch && now >= bat_next) {
			int came;
			bat = battery_look(&came);
			bat_next = now + BATTERY_MS;
			if (came) plugged_at = now;
		}
		if (watch && bat != PP_LIGHTS_BAT_NONE) {
			const int charge = bat == PP_LIGHTS_BAT_CHARGING || bat == PP_LIGHTS_BAT_FULL;
			if (charge ? w.charge && (w.dark || (plugged_at && now - plugged_at < PLUGGED_MS)) : w.low)
				over = pp_lights_battery_show(bat, now, &bat_colour);
		}
		if (effect) {
			int done = !lights_open();
			for (int i = 0; i < L.n && !done; i++) {
				const uint32_t c = pp_lights_effect(effect, (int)(now - effect_at), i, L.n, &done);
				if (!done) light(i, pp_lights_out(c, w.level > 6 ? w.level : 6)); /* seen even with dim lights */
			}
			wait = 30;
			if (done) { effect = 0; shown = 0; wait = 0; }
		} else if (over) {
			if (lights_open()) all(pp_lights_out(bat_colour, w.level > 3 ? w.level : 3));
			wait = TICK_MS;
		} else if (w.mode == PP_LIGHTS_OFF) {
			if (w.low && bat == PP_LIGHTS_BAT_LOW && L.n) {
				all(0); /* between two blinks: the driver stays */
				wait = TICK_MS * 4;
			} else if (L.n || L.loaded) {
				lights_close();
			}
		} else if (lights_open()) {
			switch (w.mode) {
			case PP_LIGHTS_BREATHE: { /* up and down in 4 s, never dark */
				const int at = (int)(now % 4000), up = at < 2000 ? at : 4000 - at;
				all(pp_lights_out(pp_lights_mix(0, pp_lights_pick(w.colour, w.accent), 64 + up * 192 / 2000), w.level));
				wait = TICK_MS;
				break;
			}
			case PP_LIGHTS_RAINBOW: /* once around in 12 s */
				for (int i = 0; i < L.n; i++) light(i, pp_lights_out(pp_lights_hue((int)(now % 12000 * 360 / 12000) + i * 360 / L.n), w.level));
				wait = TICK_MS;
				break;
			case PP_LIGHTS_AMBIENT:
				if (now - looked >= (uint64_t)(still > 20 ? STILL_MS : AMBIENT_MS)) {
					const int n = look(px);
					const uint32_t was = goal;
					looked = now;
					if (n > 0) goal = pp_lights_dominant(px, n);
					else if (!failed) pp_log_event("lights", "picture rc=%d", n);
					failed = n <= 0;
					still = goal == was ? still + 1 : 0;
				}
				if (shown != goal) {
					const uint32_t next = pp_lights_mix(shown, goal, 80);
					shown = next == shown ? goal : next;
				}
				all(pp_lights_out(shown, w.level));
				wait = still > 20 && shown == goal ? STILL_MS : TICK_MS;
				break;
			default:
				all(pp_lights_out(pp_lights_pick(w.colour, w.accent), w.level));
			}
		}
		if (watch) { /* the next look at the battery */
			const int left = bat_next > now ? (int)(bat_next - now) : 0;
			if (wait < 0 || wait > left) wait = left;
		}
		struct pollfd p[2] = { { .fd = g_wake, .events = POLLIN }, { .fd = events, .events = POLLIN } };
		if (poll(p, 2, wait) <= 0) continue;
		if (p[0].revents & POLLIN) {
			uint64_t n;
			if (read(g_wake, &n, sizeof n) < 0) { /* another wake took it */ }
			pthread_mutex_lock(&g_lock);
			w = g_want;
			w.dark = g_dark;
			w.accent = g_accent;
			if (w.dark) { /* dark, whatever was playing */
				w.mode = PP_LIGHTS_OFF;
				w.cheevo = w.low = effect = 0;
				if (w.dark & DARK_NIGHT) w.charge = 0;
			}
			pthread_mutex_unlock(&g_lock);
			still = 0;
		}
		if (p[1].revents & POLLIN) {
			char got[16];
			const ssize_t n = read(events, got, sizeof got);
			for (ssize_t i = 0; i < n && w.cheevo; i++) {
				if (got[i] != 'a' && got[i] != 'm') continue;
				if (effect != 'm' || got[i] == 'm') { effect = got[i]; effect_at = pp_now_ms(); }
			}
		}
	}
	return NULL;
}

void pp_lights_settings(const struct pp_settings *s)
{
	if (!pp_lights_present()) return;
	const struct want w = { s->lights, s->light_colour, s->light_level, s->light_cheevo, s->light_low, s->light_charge, 0, 0 };
	pthread_mutex_lock(&g_lock);
	const int same = g_known && !memcmp(&w, &g_want, sizeof w);
	g_want = w;
	g_known = 1;
	if (!g_thread && (w.mode != PP_LIGHTS_OFF || w.cheevo || w.low || w.charge)) {
		pthread_t t;
		pthread_attr_t a;
		pthread_attr_init(&a);
		pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
		pthread_attr_setstacksize(&a, 64 * 1024);
		g_wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
		g_thread = g_wake >= 0 && pthread_create(&t, &a, lights_main, NULL) == 0 ? 1 : -1;
		pthread_attr_destroy(&a);
	}
	if (g_thread > 0 && !same) {
		const uint64_t one = 1;
		if (write(g_wake, &one, sizeof one) < 0) { /* full: a wake is waiting already */ }
	}
	pthread_mutex_unlock(&g_lock);
}

static void dark(int why, int on)
{
	pthread_mutex_lock(&g_lock);
	const int now = on ? g_dark | why : g_dark & ~why;
	const int same = g_dark == now;
	g_dark = now;
	if (g_thread > 0 && !same) {
		const uint64_t one = 1;
		if (write(g_wake, &one, sizeof one) < 0) { /* full: a wake is waiting already */ }
	}
	pthread_mutex_unlock(&g_lock);
}

void pp_lights_accent(uint32_t colour)
{
	pthread_mutex_lock(&g_lock);
	const int same = g_accent == colour;
	g_accent = colour;
	if (g_thread > 0 && !same) {
		const uint64_t one = 1;
		if (write(g_wake, &one, sizeof one) < 0) { /* full: a wake is waiting already */ }
	}
	pthread_mutex_unlock(&g_lock);
}

void pp_lights_night(int on) { dark(DARK_NIGHT, on); }
void pp_lights_screen(int on) { dark(DARK_SCREEN, !on); }

int pp_lights_wants_events(void)
{
	pthread_mutex_lock(&g_lock);
	const int on = g_thread > 0 && g_want.cheevo;
	pthread_mutex_unlock(&g_lock);
	return on;
}
