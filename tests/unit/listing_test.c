/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests: the disks an .m3u names, out of the lists and the counts (src/core/listing.h). */
#include "listing.h"
#include "unit.h"

static const char *const g_exts[] = { "cue", "chd", "adf", "m3u", NULL };

/* The names in the list of sub, in its order, one after another. */
static const char *shown(const char *sub, const char *const *exts)
{
	static char out[2000];
	char p[700];
	struct pp_listing l;
	snprintf(p, sizeof p, "%s%s", g_dir, sub);
	out[0] = 0;
	CHECK_EQ(pp_list_dir(p, exts, &l, NULL, NULL), 0);
	for (size_t i = 0; i < l.count; i++) snprintf(out + strlen(out), sizeof out - strlen(out), "%s%s", l.pool + l.items[i].off, l.items[i].is_dir ? "/;" : ";");
	pp_listing_free(&l);
	return out;
}

static unsigned games(const char *sub)
{
	char p[700];
	unsigned n = 0, folders = 0;
	snprintf(p, sizeof p, "%s%s", g_dir, sub);
	CHECK_EQ(pp_count_games(p, g_exts, 1, NULL, &n, &folders), 0);
	return n;
}

void test_listing_playlists(void)
{
	char text[900], cmd[700], before[sizeof g_dir];
	memcpy(before, g_dir, sizeof before);
	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-list-%d", (int)getpid());
	mkdir(g_dir, 0755);
	/* Beside it: any case, a label, a BOM, CR LF and "./"; a comment and a file that isn't there hide nothing. */
	puts_("Big.m3u", "\xef\xbb\xbf" "Big (Disc 1).cue\r\n#Other.cue\r\n./BIG (disc 2).CUE|Second\r\nBig (Disc 3).cue  \r\n\r\nNone.cue");
	puts_("Big (Disc 1).cue", "");
	puts_("Big (Disc 2).cue", "");
	puts_("Big (Disc 3).cue", "");
	puts_("Big (Disc 1).chd", "");
	puts_("Other.cue", "");
	CHECK_STR(shown("", g_exts), "Big (Disc 1).chd;Big.m3u;Other.cue;");
	CHECK_EQ(games(""), 3u);
	/* Files shows them all, and a system without playlists has nothing hidden. */
	CHECK(strstr(shown("", NULL), "Big (Disc 2).cue;") != NULL);
	static const char *const cue[] = { "cue", NULL };
	CHECK_STR(shown("", cue), "Big (Disc 1).cue;Big (Disc 2).cue;Big (Disc 3).cue;Other.cue;");
	/* A playlist never hides a playlist, itself neither. */
	puts_("Loop.m3u", "Loop.m3u\nBig.m3u\n");
	CHECK_STR(shown("", g_exts), "Big (Disc 1).chd;Big.m3u;Loop.m3u;Other.cue;");
	/* In a folder: gone when nothing else is in it. The full path, and a PC's strokes. */
	snprintf(text, sizeof text, "Sub/One.adf\n%s/Sub/Two.adf\n.\\Mixed\\One.adf\n", g_dir);
	puts_("Subs.m3u", text);
	puts_("Sub/One.adf", "");
	puts_("Sub/Two.adf", "");
	puts_("Sub/readme.txt", "");
	puts_("Sub 2/One.adf", "");
	puts_("Mixed/One.adf", "");
	puts_("Mixed/Two.adf", "");
	CHECK_STR(shown("", g_exts), "Mixed/;Sub 2/;Big (Disc 1).chd;Big.m3u;Loop.m3u;Other.cue;Subs.m3u;");
	CHECK_EQ(games(""), 8u);
	puts_("Sub/Deep/Three.adf", "");
	CHECK(strstr(shown("", g_exts), "Sub/;") != NULL);
	puts_("More.m3u", "Sub/Deep/Three.adf");
	CHECK(strstr(shown("", g_exts), "Sub/;") == NULL);
	/* A game's own folder with its playlist in it. */
	puts_("Long/Long.m3u", "a.chd\nb.chd\n");
	puts_("Long/a.chd", "");
	puts_("Long/b.chd", "");
	CHECK_STR(shown("/Long", g_exts), "Long.m3u;");
	CHECK_EQ(games("/Long"), 1u);
	/* More than one read's room, in many playlists. */
	for (int i = 0; i < 60; i++) {
		char name[60];
		static char many[20000];
		size_t n = 0;
		for (int k = 0; k < 200; k++) n += (size_t)snprintf(many + n, sizeof many - n, "Game %d (Disk %d of many, with a long name).adf\n", i, k);
		snprintf(name, sizeof name, "Many/Game %d.m3u", i);
		puts_(name, many);
		snprintf(name, sizeof name, "Many/Game %d (Disk 7 of many, with a long name).adf", i);
		puts_(name, "");
	}
	puts_("Many/Alone.adf", "");
	CHECK_EQ(games("/Many"), 61u);
	CHECK(!strncmp(shown("/Many", g_exts), "Alone.adf;Game 0.m3u;Game 1.m3u;", 32));
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
	CHECK_EQ(system(cmd), 0);
	memcpy(g_dir, before, sizeof g_dir);
}
