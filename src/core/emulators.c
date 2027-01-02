/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the systems with more than one emulator (emulators.h). scripts/systems_list.py reads the rows. */
#include <stddef.h>
#include <string.h>

#include "emulators.h"

static const char *const ex_mgba[] = { "gba", NULL };
static const char *const ex_arqgba[] = { "gba", "bin", NULL };
static const char *const ex_supafaust[] = { "sfc", "smc", "swc", "fig", NULL };
static const char *const ex_arqsnes[] = { "sfc", "smc", "bs", "st", NULL };

static const char *const ex_swanstation[] = { "cue", "chd", "pbp", "m3u", "img", "iso", "exe", NULL };
static const char *const ex_arqm68k[] = { "adf", "ipf", "lha", "cue", "ccd", "chd", "iso", "mds", "m3u", "7z", NULL };

/* Drawn at the console's size and scaled up by the GPU. Names and values: the core's
 * libretro/libretro_core_options.h (CORE_NAME "mupen64plus"). */
#define MUPEN_OPTIONS \
	"mupen64plus-rdp-plugin = \"gliden64\"\n" \
	"mupen64plus-rsp-plugin = \"hle\"\n" \
	"mupen64plus-cpucore = \"dynamic_recompiler\"\n" \
	"mupen64plus-43screensize = \"640x480\"\n" \
	"mupen64plus-aspect = \"4:3\"\n" \
	"mupen64plus-EnableNativeResFactor = \"1\"\n" \
	"mupen64plus-ThreadedRenderer = \"True\"\n" \
	"mupen64plus-FrameDuping = \"True\"\n" \
	"mupen64plus-EnableCopyColorToRDRAM = \"Async\"\n" \
	"mupen64plus-EnableCopyDepthToRDRAM = \"Software\"\n" \
	"mupen64plus-EnableHWLighting = \"True\"\n" \
	"mupen64plus-EnableLegacyBlending = \"False\"\n" \
	"mupen64plus-EnableNativeResTexrects = \"Optimized\"\n" \
	"mupen64plus-BackgroundMode = \"Stripped\"\n" \
	"mupen64plus-HybridFilter = \"False\"\n" \
	"mupen64plus-pak1 = \"memory\"\n"

/* The left stick is the mouse, as in PUAE, so that the D-pad as a stick is one too; and PUAE's keys (systems.c). */
#define ARQM68K_OPTIONS \
	"arq_m68k_left_stick_dpad = \"disabled\"\n" \
	"arq_m68k_key_x = \"Left Alt\"\n" \
	"arq_m68k_key_y = \"Space\"\n" \
	"arq_m68k_key_l = \"Esc\"\n" \
	"arq_m68k_key_r = \"F1\"\n" \
	"arq_m68k_key_start = \"Return\"\n"

/* The console's own resolution, drawn by the processor on a second thread: on the PowerVR GE8300 the core's Vulkan renderer
 * reaches half the speed, as each of a picture's many parts is a render pass of its own. Names and values:
 * the core's src/libretro/libretro_core_options.h. */
#define SWANSTATION_OPTIONS \
	"swanstation_GPU_Renderer = \"Software\"\n" \
	"swanstation_GPU_UseThread = \"true\"\n"

static const struct pp_emulator g_rows[] = {
	{ "GBA",   "mgba",       "mGBA",               "mgba_libretro.so",               ex_mgba,      0, NULL },
	{ "GBA",   "gpsp",       "gpSP",               "gpsp_libretro.so",               NULL,         0, NULL },
	{ "GBA",   "arqgba",     "arqGBA",             "arq_gba_libretro.so",            ex_arqgba,    PP_EMU_F_CASUAL, NULL },
	{ "SNES",  "snes9x",     "Snes9x",             "snes9x_libretro.so",             NULL,         0, NULL },
	{ "SNES",  "supafaust",  "Supafaust",          "mednafen_supafaust_libretro.so", ex_supafaust, PP_EMU_F_CASUAL, NULL },
	{ "SNES",  "arqsnes",    "arqSNES",            "arq_snes_libretro.so",           ex_arqsnes,   PP_EMU_F_CASUAL, NULL },
	{ "N64",   "parallel",   "ParaLLEl N64",       "parallel_n64_libretro.so",       NULL,         0, NULL },
	{ "N64",   "mupen",      "Mupen64Plus-Next",   "mupen64plus_next_libretro.so",   NULL,         0, MUPEN_OPTIONS },
	{ "PSP",   "standalone", "PPSSPP",             NULL,                             NULL,         0, NULL },
	{ "PSP",   "retroarch",  "PPSSPP (RetroArch)", "ppsspp_libretro.so",             NULL,         0, NULL },
	{ "AMIGA", "puae2021",   "PUAE 2021",          "puae2021_libretro.so",           NULL,         0, NULL },
	{ "AMIGA", "arqm68k",    "arqM68K",            "arq_m68k_libretro.so",           ex_arqm68k,   0, ARQM68K_OPTIONS },
	{ "NDS",   "dsperate",   "DSperate",           "dsperate_libretro.so",           NULL,         PP_EMU_F_CASUAL, NULL },
	{ "NDS",   "arqnds",     "arqNDS",             "arq_nds_libretro.so",            NULL,         PP_EMU_F_CASUAL, "arq_nds_layout = \"large-small\"\n" },
	/* RetroAchievements has not taken Hardcore unlocks from PCSX-ReARMed since July 2025: its memory is laid out in
	 * another way than in the cores the achievements are made with. */
	{ "PS",    "pcsx",       "PCSX-ReARMed",       "pcsx_rearmed_libretro.so",       NULL,         PP_EMU_F_CASUAL, NULL },
	{ "PS",    "swanstation", "SwanStation",       "swanstation_libretro.so",        ex_swanstation, PP_EMU_F_CPU_TOP, SWANSTATION_OPTIONS },
};
#define ROWS ((int)(sizeof g_rows / sizeof g_rows[0]))

static unsigned g_absent; /* a bit a row: pp_emu_look */

const char *pp_emu_system(int k)
{
	for (int i = 0; i < ROWS; i++)
		if ((!i || strcmp(g_rows[i].system, g_rows[i - 1].system)) && k-- == 0) return g_rows[i].system;
	return "";
}

static const struct pp_emulator *row(const char *system, int i, unsigned absent)
{
	for (int k = 0; k < ROWS; k++)
		if (!(absent >> k & 1u) && !strcmp(g_rows[k].system, system) && i-- == 0) return &g_rows[k];
	return NULL;
}

const struct pp_emulator *pp_emu_row(const char *system, int i) { return row(system, i, 0); }

const struct pp_emulator *pp_emu_find(const char *system, const char *word)
{
	const struct pp_emulator *e = NULL;
	for (int i = 0; (e = pp_emu_row(system, i)) && strcmp(e->word, word); i++) {}
	return e;
}

const struct pp_emulator *pp_emu_of_core(const char *system, const char *core)
{
	const struct pp_emulator *e = NULL;
	for (int i = 0; core && (e = pp_emu_row(system, i)) && (!e->core || strcmp(e->core, core)); i++) {}
	return e;
}

int pp_emu_standalone(const struct pp_emulator *e) { return e && !e->core; }

void pp_emu_look(int (*there)(const struct pp_emulator *e))
{
	g_absent = 0;
	for (int k = 0; k < ROWS; k++)
		if (!there(&g_rows[k])) g_absent |= 1u << k;
}

const struct pp_emulator *pp_emu_offer(const char *system, int i) { return row(system, i, g_absent); }

int pp_emu_offers(const char *system)
{
	int n = 0;
	while (pp_emu_offer(system, n)) n++;
	return n;
}

static const struct {
	const char *core, *name;
	const char *loose; /* the systems whose loose states are its (pp_loose_core), a blank round each */
} g_cores[] = {
	{ "gpsp_libretro.so",               "gpSP",              " GBA " },
	{ "gambatte_libretro.so",           "Gambatte",          " GBC GB " },
	{ "mgba_libretro.so",               "mGBA",              " SGB " },
	{ "fceumm_libretro.so",             "FCEUmm",            " NES " },
	{ "snes9x_libretro.so",             "Snes9x",            " SNES " },
	{ "parallel_n64_libretro.so",       "ParaLLEl N64",      " N64 " },
	{ "picodrive_libretro.so",          "PicoDrive",         " MD SMS GG SG1000 SEGACD 32X " },
	{ "flycastvl_libretro.so",          "Flycast",           " DC " },
	{ "pcsx_rearmed_libretro.so",       "PCSX-ReARMed",      " PS " },
	{ "ppsspp_libretro.so",             "PPSSPP",            " PSP " },
	{ "mednafen_pce_fast_libretro.so",  "Beetle PCE Fast",   " PCE " },
	{ "fbneo_libretro.so",              "FinalBurn Neo",     " ARCADE NEOGEO " },
	{ "race_libretro.so",               "RACE",              " NGP NGPC " },
	{ "mednafen_wswan_libretro.so",     "Beetle WonderSwan", " WSC WS " },
	{ "potator_libretro.so",            "Potator",           " SUPA " },
	{ "stella_libretro.so",             "Stella",            " A2600 " },
	{ "handy_libretro.so",              "Handy",             " LYNX " },
	{ "pokemini_libretro.so",           "PokeMini",          " PKM " },
	{ "fake08_libretro.so",             "fake-08",           " PICO8 " },
	{ "arq_gba_libretro.so",            "arqGBA",            "" },
	{ "mednafen_supafaust_libretro.so", "Beetle Supafaust",  "" },
	{ "arq_snes_libretro.so",           "arqSNES",           "" },
	{ "mupen64plus_next_libretro.so",   "Mupen64Plus-Next",  "" },
	{ "puae2021_libretro.so",           "PUAE 2021",         "" },
	{ "arq_m68k_libretro.so",           "arqM68K",           "" },
	{ "dsperate_libretro.so",           "DSperate",          "" },
	{ "arq_nds_libretro.so",            "arqNDS",            "" },
	{ "swanstation_libretro.so",        "SwanStation",       "" },
};
#define CORES (sizeof g_cores / sizeof g_cores[0])

const char *pp_core_name(const char *core)
{
	for (size_t i = 0; core && i < CORES; i++)
		if (!strcmp(g_cores[i].core, core)) return g_cores[i].name;
	return "";
}

const char *pp_loose_core(const char *system)
{
	const size_t n = strlen(system);
	for (size_t i = 0; n && i < CORES; i++)
		for (const char *p = g_cores[i].loose; (p = strstr(p, system)); p += n)
			if (p[-1] == ' ' && p[n] == ' ') return g_cores[i].core;
	return NULL;
}
