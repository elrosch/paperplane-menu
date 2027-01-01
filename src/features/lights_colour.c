/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the button lights' colours (lights.h), arithmetic only. */
#include "lights.h"

#include <string.h>

static int ch(uint32_t c, int shift) { return (int)(c >> shift & 255); }
static uint32_t rgb(int r, int g, int b) { return (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
static int max3(int a, int b, int c) { return a > b ? (a > c ? a : c) : b > c ? b : c; }
static int min3(int a, int b, int c) { return a < b ? (a < c ? a : c) : b < c ? b : c; }

uint32_t pp_lights_hue(int degrees)
{
	int h = degrees % 360;
	if (h < 0) h += 360;
	const int up = h % 60 * 255 / 60, down = 255 - up;
	switch (h / 60) {
	case 0: return rgb(255, up, 0);
	case 1: return rgb(down, 255, 0);
	case 2: return rgb(0, 255, up);
	case 3: return rgb(0, down, 255);
	case 4: return rgb(up, 0, 255);
	default: return rgb(255, 0, down);
	}
}

/* A light mixes white in where a screen shows a pale colour, so most of the grey part goes; the strongest channel at lit. */
static uint32_t strong(int r, int g, int b, int lit)
{
	const int grey = min3(r, g, b) * 3 / 4, top = max3(r, g, b) - grey;
	return top <= 0 ? rgb(lit, lit, lit) : rgb((r - grey) * lit / top, (g - grey) * lit / top, (b - grey) * lit / top);
}

uint32_t pp_lights_pick(int colour, uint32_t accent)
{
	if (colour <= 0 || colour >= PP_LIGHTS_COLOURS) return strong(ch(accent, 16), ch(accent, 8), ch(accent, 0), 255);
	return colour == 1 ? 0xffffff : pp_lights_hue((colour - 2) * 10);
}

uint32_t pp_lights_mix(uint32_t from, uint32_t to, int part)
{
	int out[3];
	for (int k = 0; k < 3; k++) {
		const int a = ch(from, 16 - 8 * k), b = ch(to, 16 - 8 * k);
		out[k] = a + (b - a) * part / 256;
	}
	return rgb(out[0], out[1], out[2]);
}

#define BINS 24
uint32_t pp_lights_dominant(const uint32_t *px, int n)
{
	int64_t w[BINS] = { 0 }, sum[BINS][3], bright = 0, colour = 0;
	memset(sum, 0, sizeof sum);
	if (n <= 0) return 0;
	for (int i = 0; i < n; i++) {
		const int r = ch(px[i], 16), g = ch(px[i], 8), b = ch(px[i], 0);
		const int hi = max3(r, g, b), d = hi - min3(r, g, b);
		bright += hi;
		if (d < 24) continue; /* grey, or too dark to have a colour */
		int h = hi == r ? (g - b) * 60 / d : hi == g ? 120 + (b - r) * 60 / d : 240 + (r - g) * 60 / d;
		if (h < 0) h += 360;
		const int bin = h * BINS / 360 % BINS;
		const int64_t weight = (int64_t)d * d; /* a strong bright pixel counts for many pale ones */
		w[bin] += weight;
		sum[bin][0] += weight * r;
		sum[bin][1] += weight * g;
		sum[bin][2] += weight * b;
		colour += weight;
	}
	/* The light follows the picture's brightness, a dim one less than it dims. */
	int lit = (int)(bright / n) * 2;
	if (lit > 255) lit = 255;
	if (lit < 8) return 0;
	if (colour < (int64_t)n * 40 * 40 / 20) return rgb(lit, lit, lit); /* under a twentieth of it has any colour */
	int best = 0;
	int64_t most = -1;
	for (int i = 0; i < BINS; i++) { /* with its neighbours: a hue on a bin's edge is not split */
		const int64_t all = w[(i + BINS - 1) % BINS] + 2 * w[i] + w[(i + 1) % BINS];
		if (all > most) { most = all; best = i; }
	}
	int64_t c[3] = { 0 }, total = 0;
	for (int k = -1; k <= 1; k++) {
		const int i = (best + k + BINS) % BINS;
		total += w[i];
		for (int j = 0; j < 3; j++) c[j] += sum[i][j];
	}
	int v[3];
	for (int j = 0; j < 3; j++) v[j] = (int)(c[j] / total);
	return strong(v[0], v[1], v[2], lit);
}

uint32_t pp_lights_out(uint32_t colour, int level)
{
	int out[3];
	if (level < 1) level = 1;
	if (level > PP_LIGHTS_LEVEL_MAX) level = PP_LIGHTS_LEVEL_MAX;
	for (int k = 0; k < 3; k++) {
		const int v = ch(colour, 16 - 8 * k);
		/* Squared: twice the light looks half as bright again. Never rounded to dark. */
		out[k] = v * v * level * PP_LIGHTS_CEILING / (255 * 255 * PP_LIGHTS_LEVEL_MAX);
		if (!out[k] && v >= 64) out[k] = 1;
	}
	return rgb(out[0], out[1], out[2]);
}

enum pp_lights_battery pp_lights_battery_state(int percent, int plugged, int full)
{
	if (plugged) return full || percent >= 100 ? PP_LIGHTS_BAT_FULL : PP_LIGHTS_BAT_CHARGING;
	if (percent < 0 || percent > PP_LIGHTS_BAT_LOW_AT) return PP_LIGHTS_BAT_NONE;
	return percent <= PP_LIGHTS_BAT_CRITICAL_AT ? PP_LIGHTS_BAT_CRITICAL : PP_LIGHTS_BAT_LOW;
}

/* Up and down once in a period, from a quarter to full. */
static uint32_t pulse(uint32_t c, int at, int period)
{
	const int half = period / 2, up = at < half ? at : period - at;
	return pp_lights_mix(0, c, 64 + up * 192 / half);
}

int pp_lights_battery_show(enum pp_lights_battery state, uint64_t ms, uint32_t *colour)
{
	const uint32_t red = 0xff0000, orange = 0xff7000, green = 0x00ff00;
	switch (state) {
	case PP_LIGHTS_BAT_LOW: {
		const int at = (int)(ms % 10000);
		if (at >= 1600) return 0;
		*colour = at % 800 < 400 ? red : 0;
		return 1;
	}
	case PP_LIGHTS_BAT_CRITICAL: *colour = pulse(red, (int)(ms % 2000), 2000); return 1;
	case PP_LIGHTS_BAT_CHARGING: *colour = pulse(orange, (int)(ms % 4000), 4000); return 1;
	case PP_LIGHTS_BAT_FULL: *colour = green; return 1;
	default: return 0;
	}
}

uint32_t pp_lights_effect(int kind, int ms, int i, int n, int *done)
{
	const uint32_t gold = 0xffa000;
	const int length = kind == 'm' ? 6000 : 2600, fade = 600;
	*done = ms >= length;
	if (*done || ms < 0) return 0;
	const int left = length - ms, part = left < fade ? left * 256 / fade : 256;
	uint32_t c;
	if (kind == 'm') { /* every colour, running along the lights */
		c = pp_lights_hue(ms * 3 / 4 + i * 360 / (n > 0 ? n : 1));
	} else if (ms < 1200) { /* gold running along them three times, white at its head */
		const int at = ms % 400 * (n + 3) / 400, behind = at - i;
		c = behind < 0 ? 0x301e00 : behind == 0 ? 0xffffff : pp_lights_mix(gold, 0x301e00, behind * 64 > 256 ? 256 : behind * 64);
	} else { /* then all of them, twice brighter and dimmer */
		const int at = (ms - 1200) % 700, up = at < 350 ? at : 700 - at;
		c = pp_lights_mix(0x503200, gold, up * 256 / 350);
	}
	return pp_lights_mix(0, c, part);
}
