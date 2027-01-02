/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests: the systems' emulators and the one a game starts in (src/core/emulators.h, src/features/emu_pick.h). */
#include "emu_pick.h"
#include "unit.h"

static const char *g_missing;

static int there(const struct pp_system *sys, const struct pp_emulator *e)
{
	CHECK(sys && e);
	return !g_missing || !strstr(g_missing, e->word);
}

static const struct pp_system *sys_named(const char *key)
{
	for (int i = 0; i < pp_system_count; i++)
		if (!strcmp(pp_systems[i].key, key)) return &pp_systems[i];
	return NULL;
}

static void check_pick(const char *key, const char *word, const char *rom, const char *want)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s", g_dir, rom);
	const struct pp_emulator *e = pp_emu_pick(sys_named(key), word, path, there);
	CHECK_STR(e ? e->word : "none", want);
}

void test_emulators(void)
{
	/* The table: each row's core has a name, and a system's own core (systems.h) is one of its rows. */
	for (int k = 0; k < PP_EMU_SYSTEMS; k++) {
		const char *system = pp_emu_system(k);
		const struct pp_emulator *e;
		CHECK(sys_named(system) != NULL);
		CHECK(pp_emu_of_core(system, sys_named(system)->core) != NULL);
		for (int i = 0; (e = pp_emu_row(system, i)); i++) {
			CHECK(pp_emu_standalone(e) || *pp_core_name(e->core));
			CHECK(pp_emu_find(system, e->word) == e);
			CHECK(!e->core || pp_emu_of_core(system, e->core) == e);
		}
	}
	CHECK_STR(pp_emu_system(PP_EMU_SYSTEMS), "");
	CHECK(!pp_emu_row("SGB", 0) && !pp_emu_find("GBA", "snes9x") && !pp_emu_of_core("GBA", NULL));
	/* The loose states' cores: the ones of the first versions, for good. */
	static const char *const loose[][2] = {
		{ "GBA", "gpSP" }, { "GBC", "Gambatte" }, { "GB", "Gambatte" }, { "SGB", "mGBA" }, { "NES", "FCEUmm" }, { "SNES", "Snes9x" },
		{ "N64", "ParaLLEl N64" }, { "MD", "PicoDrive" }, { "SMS", "PicoDrive" }, { "GG", "PicoDrive" }, { "SG1000", "PicoDrive" },
		{ "SEGACD", "PicoDrive" }, { "32X", "PicoDrive" }, { "DC", "Flycast" }, { "PS", "PCSX-ReARMed" }, { "PSP", "PPSSPP" },
		{ "PCE", "Beetle PCE Fast" }, { "ARCADE", "FinalBurn Neo" }, { "NEOGEO", "FinalBurn Neo" }, { "NGP", "RACE" },
		{ "NGPC", "RACE" }, { "WSC", "Beetle WonderSwan" }, { "WS", "Beetle WonderSwan" }, { "SUPA", "Potator" },
		{ "A2600", "Stella" }, { "LYNX", "Handy" }, { "PKM", "PokeMini" }, { "PICO8", "fake-08" },
	};
	for (size_t i = 0; i < sizeof loose / sizeof loose[0]; i++) CHECK_STR(pp_core_name(pp_loose_core(loose[i][0])), loose[i][1]);
	CHECK(!pp_loose_core("PORTS") && !pp_loose_core("AMIGA") && !pp_loose_core("NDS")); /* their cores had folders from the start */
	/* PlayStation: Hardcore only in the core RetroAchievements takes it from, which has the processor at its top speed. */
	CHECK(pp_emu_row("PS", 0)->flags == PP_EMU_F_CASUAL && !strcmp(pp_emu_row("PS", 0)->word, "pcsx"));
	CHECK(pp_emu_find("PS", "swanstation")->flags == PP_EMU_F_CPU_TOP && !pp_emu_row("PS", 2));
	/* An emulator with options of its own is not its system's first. */
	for (int k = 0; k < PP_EMU_SYSTEMS; k++) CHECK(!pp_emu_row(pp_emu_system(k), 0)->options);
	for (int i = 0; i < pp_system_count; i++) CHECK(!pp_systems[i].core || *pp_core_name(pp_systems[i].core));

	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-emu-%d", (int)getpid());
	mkdir(g_dir, 0755);
	/* The chosen one, else the default; none for a system with one core. */
	check_pick("GBA", "", "a.gba", "mgba");
	check_pick("GBA", "gpsp", "a.gba", "gpsp");
	check_pick("GBA", "arqgba", "a.gba", "arqgba");
	check_pick("GBA", "newcore", "a.gba", "mgba");
	check_pick("PSP", "", "a.iso", "standalone");
	check_pick("PSP", "retroarch", "a.iso", "retroarch");
	check_pick("SGB", "", "a.gb", "none");
	/* Not in the image. */
	g_missing = "mgba standalone";
	check_pick("GBA", "", "a.gba", "gpsp");
	check_pick("GBA", "mgba", "a.gba", "gpsp");
	check_pick("PSP", "standalone", "a.iso", "retroarch");
	g_missing = "mgba gpsp";
	check_pick("GBA", "", "a.gba", "arqgba");
	check_pick("GBA", "", "a.bin", "arqgba");
	g_missing = "gpsp mgba arqgba";
	check_pick("GBA", "", "a.gba", "mgba");
	check_pick("GBA", "arqgba", "a.gba", "mgba");
	g_missing = NULL;
	/* A type of file the chosen core leaves out. */
	static const char *const types[][3] = {
		{ "sfc", "supafaust", "arqsnes" }, { "SMC", "supafaust", "arqsnes" }, { "swc", "supafaust", "snes9x" }, { "fig", "supafaust", "snes9x" },
		{ "bs", "snes9x", "arqsnes" }, { "st", "snes9x", "arqsnes" },
	};
	const char *data[] = { "text", "a game" };
	static unsigned char z[4096];
	for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
		char rom[32], in[32];
		const char *names[] = { "readme.txt", in };
		snprintf(rom, sizeof rom, "Game v1.sfc.%s", types[i][0]);
		check_pick("SNES", "supafaust", rom, types[i][1]);
		check_pick("SNES", "arqsnes", rom, types[i][2]);
		check_pick("SNES", "snes9x", rom, "snes9x");
		/* The same in a zip, whatever that is called. */
		snprintf(in, sizeof in, "Folder/%s", rom);
		put("a.zip", (const char *)z, make_zip(z, names, data, 2));
		check_pick("SNES", "supafaust", "a.zip", types[i][1]);
		check_pick("SNES", "arqsnes", "a.zip", types[i][2]);
	}
	for (const char *f = "a.agb\0a.bin\0"; *f; f += strlen(f) + 1) {
		check_pick("GBA", "", f, "gpsp");
		check_pick("GBA", "mgba", f, "gpsp");
	}
	check_pick("GBA", "arqgba", "a.agb", "gpsp");
	check_pick("GBA", "arqgba", "a.bin", "arqgba");
	for (const char *f = "a.adz\0a.hdf\0"; *f; f += strlen(f) + 1) check_pick("AMIGA", "arqm68k", f, "puae2021");
	for (const char *f = "a.adf\0a.lha\0a.m3u\0a.chd\0a.7z\0"; *f; f += strlen(f) + 1) check_pick("AMIGA", "arqm68k", f, "arqm68k");
	/* A directory too long for the first look; a zip that is none, or missing: the chosen core says so. */
	static unsigned char big[70000];
	const char *names[] = { "x.agb", "y.gba" };
	size_t n = make_zip(big, names, data, 2);
	big[n - 2] = (unsigned char)(5000 & 0xff);
	big[n - 1] = 5000 >> 8;
	put("b.zip", (const char *)big, n + 5000);
	check_pick("GBA", "mgba", "b.zip", "mgba");
	n = make_zip(big, names, data, 1);
	put("b.zip", (const char *)big, n);
	check_pick("GBA", "mgba", "b.zip", "gpsp");
	check_pick("GBA", "", "b.zip", "gpsp");
	puts_("b.zip", "not a zip");
	check_pick("GBA", "mgba", "b.zip", "mgba");
	check_pick("GBA", "mgba", "none.zip", "mgba");
	for (const char *f = "a.zip\0b.zip\0"; *f; f += strlen(f) + 1) {
		char p[300];
		snprintf(p, sizeof p, "%s/%s", g_dir, f);
		unlink(p);
	}
	rmdir(g_dir);
}
