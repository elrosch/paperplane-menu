/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the systems with more than one emulator (Settings > Emulators), and the cores' names.
 *
 * Everywhere a NULL emulator is the only one a system has, its core in systems.h. */
#ifndef PP_EMULATORS_H
#define PP_EMULATORS_H

#include "systems.h"

struct pp_emulator {
	const char *system; /* its system's key */
	const char *word;   /* in settings.txt and recent.txt */
	const char *name;   /* as Settings shows it */
	const char *core;   /* its file in the core folder; NULL: standalone PPSSPP (psp_sa.h) */
	const char *const *exts; /* the core's own list, where it leaves out a type the system's games have; else NULL */
	unsigned flags;
	const char *options; /* what its core needs, in an options file of its own (main.c core_options_file); NULL: the system's */
};
/* RetroAchievements takes no Hardcore unlocks from the core: its games are always casual, with states. */
#define PP_EMU_F_CASUAL 1u
/* Its games keep the processor at its top speed, as those of a system with PP_SYS_F_SLOW_START (main.c pp_cpu_game_top). */
#define PP_EMU_F_CPU_TOP 2u

/* The systems with a choice, in the order Settings has them: the k-th's key. */
#define PP_EMU_SYSTEMS 7
const char *pp_emu_system(int k);
/* A system's i-th emulator, its default first; NULL past the end. */
const struct pp_emulator *pp_emu_row(const char *system, int i);
/* The one with this word, or with this core's file; NULL for none. */
const struct pp_emulator *pp_emu_find(const char *system, const char *word);
const struct pp_emulator *pp_emu_of_core(const char *system, const char *core);
int pp_emu_standalone(const struct pp_emulator *e);

/* What the image has, for Settings (there: 1 for one it has). Before it, all of them. The menu's thread. */
void pp_emu_look(int (*there)(const struct pp_emulator *e));
/* The i-th of a system's emulators that the image has; NULL past the end. */
const struct pp_emulator *pp_emu_offer(const char *system, int i);
int pp_emu_offers(const char *system);

/* The name a core gives itself, which RetroArch and States/<system>/<name> go by. */
const char *pp_core_name(const char *core);
/* The core that wrote the states loose in States/<system>, from before each core had a folder there: named here for
 * good, whatever a system's default becomes. Its file; NULL for a system without a core. */
const char *pp_loose_core(const char *system);

#endif
