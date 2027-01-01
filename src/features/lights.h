/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the lights around a device's buttons (the TrimUI Brick's: a bar at the top, F1 and F2, and L and R),
 * Settings > Button lights. One colour, breathing, all colours in turn, or ambient: the strongest colour of the picture on
 * the panel, whichever program draws it. And an effect when RetroAchievements unlocks an achievement, red blinks for a low
 * battery, and the charge: when the charger is plugged in, and for as long as it is while the screen is off.
 *
 * A thread of the menu's own at the lowest priority drives them, in games too, where the menu waits. It sleeps for good
 * while nothing moves, so one steady colour costs no processor time, and with the lights off their driver is not even
 * loaded: its controller and the lights' 5 V are off. Nothing of it runs before the settings are read. */
#ifndef PP_LIGHTS_H
#define PP_LIGHTS_H

#include <stdint.h>

struct pp_settings;

enum pp_lights_mode { PP_LIGHTS_OFF, PP_LIGHTS_COLOUR, PP_LIGHTS_BREATHE, PP_LIGHTS_RAINBOW, PP_LIGHTS_AMBIENT, PP_LIGHTS_MODES };
#define PP_LIGHTS_COLOURS 38   /* the menu's own (its accent colour), white, then a hue every 10 degrees */
#define PP_LIGHTS_LEVEL_MAX 10
/* The brightest a channel is lit, of 255: the vendor's system drives them no brighter. */
#define PP_LIGHTS_CEILING 60
/* The named pipe an unlock is told through (PaperPlane's RetroArch patch: 'a' an achievement, 'm' a game mastered); in a
 * game's environment as PP_LIGHTS_EVENT, on a device with lights and with the effect on. */
#define PP_LIGHTS_EVENT "/run/pplights/event"

/* The device has them (chip.h lights). */
int pp_lights_present(void);
/* The settings, once read and after every change. Any thread; nothing is waited for. */
void pp_lights_settings(const struct pp_settings *s);
/* The menu's accent colour in force, 0xRRGGBB, for the lights set to it. Any thread. */
void pp_lights_accent(uint32_t colour);
/* Night mode (side_switch.h) is on: every light stays off, an unlock's effect too. Any thread. */
void pp_lights_night(int on);
/* The panel's light is on: with it off the lights are too, but for the charge. Any thread. */
void pp_lights_screen(int on);
/* 1 when games are to be started with PP_LIGHTS_EVENT. */
int pp_lights_wants_events(void);

/* The colours, without a device (lights_colour.c). A colour is 0xRRGGBB. */
/* Settings' colour 0..PP_LIGHTS_COLOURS-1. The menu's accent as a light shows it: its hue at full strength (a preset is
 * dark, for white text on it). */
uint32_t pp_lights_pick(int colour, uint32_t accent);
uint32_t pp_lights_hue(int degrees);                                       /* the full colour of a hue, any number */
uint32_t pp_lights_mix(uint32_t from, uint32_t to, int part);              /* part 0..256 of the way */
/* The strongest colour of n pixels, 0xRRGGBB: the hue with the most strong and bright pixels, as strong as a light shows
 * it, and as bright as the picture; a picture without colour gives its grey, a black one 0. */
uint32_t pp_lights_dominant(const uint32_t *px, int n);
/* What is sent for a colour at a level 1..PP_LIGHTS_LEVEL_MAX: at most PP_LIGHTS_CEILING a channel, spaced as the eye sees. */
uint32_t pp_lights_out(uint32_t colour, int level);
/* What the battery has the lights show: low two red blinks every 10 seconds, critical a red pulse without end, charging an
 * orange one, full a steady green. percent below 0: not known. */
enum pp_lights_battery { PP_LIGHTS_BAT_NONE, PP_LIGHTS_BAT_LOW, PP_LIGHTS_BAT_CRITICAL, PP_LIGHTS_BAT_CHARGING, PP_LIGHTS_BAT_FULL };
#define PP_LIGHTS_BAT_LOW_AT 15 /* the title bar's battery turns red there too (ui.c) */
#define PP_LIGHTS_BAT_CRITICAL_AT 5
enum pp_lights_battery pp_lights_battery_state(int percent, int plugged, int full);
/* Its colour at a time. 0 when the lights are their own then (between low's blinks): *colour is not set. */
int pp_lights_battery_show(enum pp_lights_battery state, uint64_t ms, uint32_t *colour);
/* The effect ms after its start for light i of n: 'a' or 'm'. *done 1 once it is over. */
uint32_t pp_lights_effect(int kind, int ms, int i, int n, int *done);

#endif
