/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests: the button lights (lights.h, lights_colour.c, lights.c, settings.h): the colours, the settings, and the
 * thread on a directory of plain files for the kernel's lights ($PP_LIGHTS_DIR). */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PP_HOST
#define PP_HOST 1 /* its hooks for a test: the lights' directory, the picture and the pipe from the environment */
#endif
#include "../../src/features/lights.c" /* NOLINT: built in here, with those hooks */
#include "unit.h"

static int hue_of(uint32_t c)
{
	const int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
	const int hi = r > g ? (r > b ? r : b) : g > b ? g : b, lo = r < g ? (r < b ? r : b) : g < b ? g : b;
	if (hi == lo) return -1;
	const int h = hi == r ? (g - b) * 60 / (hi - lo) : hi == g ? 120 + (b - r) * 60 / (hi - lo) : 240 + (r - g) * 60 / (hi - lo);
	return (h + 360) % 360;
}

static void test_colours(void)
{
	CHECK_EQ(pp_lights_hue(0), 0xff0000);
	CHECK_EQ(pp_lights_hue(120), 0x00ff00);
	CHECK_EQ(pp_lights_hue(-120), 0x0000ff);
	CHECK_EQ(pp_lights_hue(420), 0xffff00);
	CHECK_EQ(pp_lights_pick(1, 0), 0xffffff);
	CHECK_EQ(pp_lights_pick(2, 0), 0xff0000);
	CHECK_EQ(pp_lights_pick(26, 0), 0x0000ff);
	const uint32_t green = pp_lights_pick(0, 0x15803d); /* the menu's: as strong as any other, still its hue */
	CHECK_EQ(green >> 8 & 255, 255);
	CHECK(abs(hue_of(green) - hue_of(0x15803d)) < 5);
	CHECK_EQ(pp_lights_pick(0, 0x404040), 0xffffff);
	CHECK_EQ(pp_lights_pick(0, 0), 0xffffff);
	CHECK_EQ(pp_lights_mix(0x000000, 0xffffff, 256), 0xffffff);
	CHECK_EQ(pp_lights_mix(0xff0000, 0x0000ff, 0), 0xff0000);
	/* Never above the ceiling, brighter level by level, and a lit channel never dark. */
	CHECK_EQ(pp_lights_out(0xffffff, 10), (uint32_t)PP_LIGHTS_CEILING * 0x010101);
	CHECK_EQ(pp_lights_out(0xffffff, 99), pp_lights_out(0xffffff, 10));
	for (int l = 2; l <= 10; l++) CHECK(pp_lights_out(0xff0000, l) > pp_lights_out(0xff0000, l - 1));
	CHECK_EQ(pp_lights_out(0x500000, 1) >> 16, 1);
	CHECK_EQ(pp_lights_out(0, 10), 0);
}

static void test_dominant(void)
{
	uint32_t px[100];
	for (int i = 0; i < 100; i++) px[i] = 0;
	CHECK_EQ(pp_lights_dominant(px, 100), 0);
	CHECK_EQ(pp_lights_dominant(px, 0), 0);
	for (int i = 0; i < 100; i++) px[i] = 0x808080; /* grey stays grey */
	CHECK_EQ(hue_of(pp_lights_dominant(px, 100)), -1);
	CHECK(pp_lights_dominant(px, 100) != 0);
	for (int h = 0; h < 360; h += 15) { /* each hue comes back as itself, on a bin's edge too */
		for (int i = 0; i < 100; i++) px[i] = pp_lights_hue(h);
		const int off = abs(hue_of(pp_lights_dominant(px, 100)) - h);
		CHECK(off <= 4 || off >= 356);
	}
	for (int i = 0; i < 100; i++) px[i] = i < 30 ? 0xf01010 : 0x9898a0; /* a red thing on a grey ground */
	int h = hue_of(pp_lights_dominant(px, 100));
	CHECK(h < 10 || h > 350);
	for (int i = 0; i < 100; i++) px[i] = i < 60 ? 0x4080f0 : 0x30c030; /* sky over grass */
	h = hue_of(pp_lights_dominant(px, 100));
	CHECK(h > 200 && h < 235);
	for (int i = 0; i < 100; i++) px[i] = 0x5c94fc; /* a pale blue: stronger on a light */
	const uint32_t c = pp_lights_dominant(px, 100);
	CHECK((c >> 16 & 255) * 2 < (c & 255));
	for (int i = 0; i < 100; i++) px[i] = 0x000020; /* a dark picture: a dim light */
	CHECK((pp_lights_dominant(px, 100) & 255) < 100);
}

static void test_effect(void)
{
	int done, lit = 0;
	for (int ms = 0; ms < 2600; ms += 30) {
		for (int i = 0; i < 14; i++) lit += pp_lights_effect('a', ms, i, 14, &done) != 0;
		CHECK(!done);
	}
	CHECK(lit > 1000);
	CHECK_EQ(pp_lights_effect('a', 2600, 0, 14, &done), 0);
	CHECK(done);
	pp_lights_effect('m', 5000, 0, 14, &done);
	CHECK(!done);
	pp_lights_effect('m', 6000, 0, 14, &done);
	CHECK(done);
}

static void test_battery_lights(void)
{
	CHECK_EQ(pp_lights_battery_state(-1, 0, 0), PP_LIGHTS_BAT_NONE);
	CHECK_EQ(pp_lights_battery_state(16, 0, 0), PP_LIGHTS_BAT_NONE);
	CHECK_EQ(pp_lights_battery_state(15, 0, 0), PP_LIGHTS_BAT_LOW);
	CHECK_EQ(pp_lights_battery_state(5, 0, 0), PP_LIGHTS_BAT_CRITICAL);
	CHECK_EQ(pp_lights_battery_state(5, 1, 0), PP_LIGHTS_BAT_CHARGING);
	CHECK_EQ(pp_lights_battery_state(97, 1, 1), PP_LIGHTS_BAT_FULL);
	CHECK_EQ(pp_lights_battery_state(100, 1, 0), PP_LIGHTS_BAT_FULL);
	uint32_t c = 1;
	CHECK(!pp_lights_battery_show(PP_LIGHTS_BAT_NONE, 0, &c));
	CHECK(pp_lights_battery_show(PP_LIGHTS_BAT_LOW, 20000, &c) && c == 0xff0000);
	CHECK(pp_lights_battery_show(PP_LIGHTS_BAT_LOW, 20500, &c) && c == 0);
	CHECK(pp_lights_battery_show(PP_LIGHTS_BAT_LOW, 20900, &c) && c == 0xff0000);
	CHECK(!pp_lights_battery_show(PP_LIGHTS_BAT_LOW, 21600, &c));
	for (uint64_t ms = 0; ms < 4000; ms += 50) {
		CHECK(pp_lights_battery_show(PP_LIGHTS_BAT_CRITICAL, ms, &c) && c > 0x3e0000 && !(c & 0xffff));
		CHECK(pp_lights_battery_show(PP_LIGHTS_BAT_CHARGING, ms, &c) && c > 0x3e0000);
	}
}

static void test_words(void)
{
	struct pp_settings s, back;
	char text[4096], v[64];
	pp_settings_defaults(&s);
	pp_settings_format(&s, text, sizeof text);
	CHECK(!strstr(text, "light"));
	pp_setting_value(&s, SET_LIGHTS, v, sizeof v);
	CHECK_STR(v, "Breathing");
	pp_setting_value(&s, SET_LIGHT_COLOUR, v, sizeof v);
	CHECK_STR(v, "Menu colour");
	s.lights = PP_LIGHTS_OFF; /* off is kept: it is not the default */
	pp_settings_format(&s, text, sizeof text);
	pp_settings_defaults(&back);
	pp_settings_parse(&back, text, strlen(text));
	CHECK_EQ(back.lights, PP_LIGHTS_OFF);
	CHECK(pp_setting_locked(&s, SET_LIGHT_COLOUR) && pp_setting_locked(&s, SET_LIGHT_LEVEL) && !pp_setting_locked(&s, SET_LIGHT_CHEEVO));
	pp_setting_step(&s, SET_LIGHTS, 1);
	pp_setting_step(&s, SET_LIGHT_COLOUR, -1);
	pp_setting_value(&s, SET_LIGHT_COLOUR, v, sizeof v);
	CHECK_STR(v, "350\xc2\xb0");
	pp_setting_step(&s, SET_LIGHT_LEVEL, 1);
	pp_setting_step(&s, SET_LIGHT_CHEEVO, 1);
	pp_setting_step(&s, SET_LIGHT_LOW, 1);
	pp_setting_step(&s, SET_LIGHT_CHARGE, 1);
	pp_settings_format(&s, text, sizeof text);
	CHECK(strstr(text, "lights=colour\nlight_colour=37\nlight_level=6\nlight_cheevo=0\nlight_low=0\nlight_charge=0\n") != NULL);
	pp_settings_defaults(&back);
	pp_settings_parse(&back, text, strlen(text));
	CHECK(back.lights == PP_LIGHTS_COLOUR && back.light_colour == 37 && back.light_level == 6 && !back.light_cheevo);
	static const char bad[] = "lights=disco\nlight_colour=38\nlight_level=0\nlight_cheevo=2\n";
	pp_settings_parse(&back, bad, sizeof bad - 1);
	CHECK(back.lights == PP_LIGHTS_COLOUR && back.light_colour == 37 && back.light_level == 6 && !back.light_cheevo);
	s.lights = PP_LIGHTS_RAINBOW;
	CHECK(pp_setting_locked(&s, SET_LIGHT_COLOUR) && !pp_setting_locked(&s, SET_LIGHT_LEVEL));
}

/* What was written last to a light: its mix, or "" when it is dark. */
static char g_leds[200];
static const char *mix(int i)
{
	static char text[256];
	char path[300];
	snprintf(path, sizeof path, "%s/pp-light%d/multi_intensity", g_leds, i);
	FILE *f = fopen(path, "r");
	if (f && fseek(f, -200, SEEK_END)) rewind(f);
	size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
	if (f) fclose(f);
	text[n] = 0;
	while (n && text[n - 1] == '\n') text[--n] = 0;
	char *nl = strrchr(text, '\n');
	return nl ? nl + 1 : text;
}

static int comes(int i, const char *want)
{
	for (int k = 0; k < 300; k++, usleep(10000))
		if (!strcmp(mix(i), want)) return 1;
	fprintf(stderr, "light %d: '%s', not '%s'\n", i, mix(i), want);
	return 0;
}

static void picture(const char *path, const char *c)
{
	FILE *f = fopen(path, "w");
	if (f) { fputs(c, f); fclose(f); }
}

static void battery(const char *percent, const char *status)
{
	char path[300];
	snprintf(path, sizeof path, "%s/class/power_supply/battery/capacity", g_leds);
	picture(path, percent);
	snprintf(path, sizeof path, "%s/class/power_supply/battery/status", g_leds);
	picture(path, status);
}

/* A light shows more of one channel than of another, within the time of a blink's turn. */
static int turns(int i, int more, int less)
{
	for (int k = 0; k < 1100; k++, usleep(10000)) {
		int c[3] = { 0 };
		if (sscanf(mix(i), "%d %d %d", &c[0], &c[1], &c[2]) == 3 && c[more] > c[less]) return 1;
	}
	fprintf(stderr, "light %d: '%s'\n", i, mix(i));
	return 0;
}

static void test_thread(void)
{
	char path[300], pic[300], ev[300];
	struct pp_settings s;
	pp_settings_defaults(&s);
	unsetenv("PP_LIGHTS_DIR");
	CHECK(!pp_lights_present());
	pp_lights_settings(&s); /* a device without them: nothing */
	CHECK(!pp_lights_wants_events());
	snprintf(g_leds, sizeof g_leds, "/tmp/pp-lights-XXXXXX");
	CHECK(mkdtemp(g_leds) != NULL);
	for (int i = 0; i < 14; i++) {
		snprintf(path, sizeof path, "%s/pp-light%d", g_leds, i);
		mkdir(path, 0755);
		snprintf(path, sizeof path, "%s/pp-light%d/brightness", g_leds, i);
		picture(path, "");
		snprintf(path, sizeof path, "%s/pp-light%d/multi_intensity", g_leds, i);
		picture(path, "");
	}
	snprintf(pic, sizeof pic, "%s/picture", g_leds);
	snprintf(ev, sizeof ev, "%s/run/event", g_leds);
	picture(pic, "0000ff");
	setenv("PP_LIGHTS_DIR", g_leds, 1);
	setenv("PP_SYSFS", g_leds, 1);
	static const char *const dirs[] = { "class", "class/power_supply", "class/power_supply/battery" };
	for (int i = 0; i < 3; i++) {
		snprintf(path, sizeof path, "%s/%s", g_leds, dirs[i]);
		mkdir(path, 0755);
	}
	battery("80\n", "Discharging\n");
	setenv("PP_LIGHTS_PICTURE", pic, 1);
	setenv("PP_LIGHTS_EVENT", ev, 1);
	CHECK(pp_lights_present());
	s.lights = PP_LIGHTS_COLOUR;
	s.light_colour = 2;
	s.light_level = 10;
	pp_lights_settings(&s);
	CHECK(pp_lights_wants_events());
	CHECK(comes(0, "60 0 0") && comes(13, "60 0 0"));
	s.light_colour = 0; /* the menu's, and it follows a change of it */
	pp_lights_settings(&s);
	pp_lights_accent(0x000080);
	CHECK(comes(7, "0 0 60"));
	pp_lights_accent(0x800000);
	CHECK(comes(7, "60 0 0"));
	s.lights = PP_LIGHTS_AMBIENT;
	pp_lights_settings(&s);
	CHECK(comes(3, "0 0 60"));
	picture(pic, "00ff00");
	CHECK(comes(3, "0 60 0"));
	s.lights = PP_LIGHTS_OFF;
	pp_lights_settings(&s);
	CHECK(comes(5, "0 0 0"));
	/* Night mode: dark, an unlock too; then as they were. */
	s.lights = PP_LIGHTS_COLOUR;
	pp_lights_settings(&s);
	CHECK(comes(5, "60 0 0"));
	pp_lights_night(1);
	CHECK(comes(5, "0 0 0"));
	const int nfd = open(ev, O_WRONLY | O_NONBLOCK);
	CHECK_EQ(write(nfd, "m", 1), 1);
	close(nfd);
	usleep(200000);
	CHECK_STR(mix(5), "0 0 0");
	pp_lights_screen(0);
	pp_lights_night(0); /* the panel's light is off still */
	usleep(100000);
	CHECK_STR(mix(5), "0 0 0");
	pp_lights_screen(1);
	CHECK(comes(5, "60 0 0"));
	s.lights = PP_LIGHTS_OFF;
	pp_lights_settings(&s);
	CHECK(comes(5, "0 0 0"));
	/* An unlock with the lights off: they play it, then go off again. */
	const int fd = open(ev, O_WRONLY | O_NONBLOCK);
	CHECK(fd >= 0);
	CHECK_EQ(write(fd, "a", 1), 1);
	int seen = 0;
	for (int k = 0; k < 100 && !seen; k++, usleep(10000)) seen = strcmp(mix(13), "0 0 0") != 0;
	CHECK(seen);
	usleep(2700000);
	CHECK(comes(13, "0 0 0"));
	s.light_cheevo = 0;
	pp_lights_settings(&s);
	CHECK(!pp_lights_wants_events());
	usleep(100000);
	CHECK_EQ(write(fd, "a", 1), 1);
	usleep(200000);
	CHECK_STR(mix(13), "0 0 0");
	close(fd);
	/* The battery, with the lights off: low blinks red, then dark again; a charger shows at once, and with the screen off
	 * for as long as it is there; night mode hides both. */
	s.light_low = s.light_charge = 1;
	pp_lights_settings(&s);
	battery("12\n", "Discharging\n");
	CHECK(turns(13, 0, 1));
	CHECK(comes(13, "0 0 0"));
	battery("40\n", "Discharging\n");
	usleep(300000);
	battery("40\n", "Charging\n");
	CHECK(turns(13, 0, 2) && turns(13, 1, 2)); /* orange */
	pp_lights_night(1);
	CHECK(comes(13, "0 0 0"));
	usleep(300000);
	CHECK_STR(mix(13), "0 0 0");
	pp_lights_night(0);
	s.light_charge = 0;
	pp_lights_settings(&s);
	CHECK(comes(13, "0 0 0"));
	s.light_charge = 1;
	battery("100\n", "Full\n");
	pp_lights_screen(0);
	pp_lights_settings(&s);
	CHECK(turns(13, 1, 0)); /* green */
	pp_lights_screen(1);
	s.light_low = s.light_charge = 0;
	pp_lights_settings(&s);
	CHECK(comes(13, "0 0 0"));
	unsetenv("PP_SYSFS");
	unsetenv("PP_LIGHTS_DIR");
	unsetenv("PP_LIGHTS_PICTURE");
	unsetenv("PP_LIGHTS_EVENT");
	snprintf(path, sizeof path, "rm -rf '%s'", g_leds);
	if (system(path)) { /* a leftover in /tmp */ }
}

void test_lights(void)
{
	test_colours();
	test_dominant();
	test_effect();
	test_battery_lights();
	test_words();
	test_thread();
}
