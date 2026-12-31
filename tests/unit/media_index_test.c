/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests: media_index. */
#include "media_index.h"
#include "unit.h"


static int item_named(const struct pp_listing *l, const char *name)
{
	for (size_t i = 0; i < l->count; i++)
		if (!strcmp(l->pool + l->items[i].off, name)) return (int)i;
	return -1;
}

static int count_stop_now(void) { return 1; }

/* Hidden media folders, and which game gets which file. */
void test_media_index(void)
{
	static const char *const gba[] = { "gba", "zip", NULL };
	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-media-%d", (int)getpid());
	mkdir(g_dir, 0755);
	puts_("Roms/GBA/Advance Wars.gba", "x");
	puts_("Roms/GBA/Golden Sun.gba", "x");
	puts_("Roms/GBA/Metroid.zip", "x");
	puts_("Roms/GBA/Zelda.gba", "x");
	puts_("Roms/GBA/Ms. Pac-Man.gba", "x");
	puts_("Roms/GBA/No Art.gba", "x");
	puts_("Roms/GBA/video.gba", "x");              /* a file called video is a game */
	puts_("Roms/GBA/Hacks/Hack.gba", "x");          /* a subfolder stays listed */
	puts_("Roms/GBA/boxart/Advance Wars.png", "p");
	puts_("Roms/GBA/boxart/._Advance Wars.png", "mac"); /* macOS junk: ignored */
	puts_("Roms/GBA/boxart/golden sun.jpg", "j");  /* any case, as FAT */
	puts_("Roms/GBA/boxart/Zelda.jpeg", "j");
	puts_("Roms/GBA/boxart/Zelda.JPG", "j");        /* .jpg before .jpeg */
	puts_("Roms/GBA/boxart/Ms. Pac-Man.png", "p");  /* cut at the last dot only */
	puts_("Roms/GBA/boxart/notes.txt", "t");
	puts_("Roms/GBA/.media/Advance Wars.png", "p"); /* .media first */
	puts_("Roms/GBA/.media/Metroid.png", "p");      /* used when boxart/ has nothing */
	puts_("Roms/GBA/.media/Zelda.jpg", "j");        /* .media is .png only */
	puts_("Roms/GBA/video/Advance Wars.mp4", "v");
	puts_("Roms/GBA/video/Advance Wars.mkv", "v");  /* .mp4 only */
	puts_("Roms/GBA/.videos/Advance Wars.mp4", "v");
	puts_("Roms/GBA/.videos/Golden Sun.mp4", "v");
	puts_("Roms/GBA/labels/Advance Wars.png", "l");   /* label scans: their own column */
	puts_("Roms/GBA/labels/golden sun.jpeg", "l");
	puts_("Roms/GBA/labels/Golden Sun.jpg", "l");     /* .jpg before .jpeg */
	puts_("Roms/GBA/labels/No Art.png", "l");         /* a label without box art */
	puts_("Roms/GBA/labels/Zelda.gif", "l");          /* .png, .jpg, .jpeg only */
	puts_("Roms/GBA/screenshots/Zelda.jpg", "s");     /* screenshots: their own column */
	puts_("Roms/GBA/screenshots/zelda.png", "s");     /* .png first */
	puts_("Roms/GBA/screenshots/No Art.mp4", "s");

	CHECK(!pp_name_visible("boxart", 1, gba));
	CHECK(!pp_name_visible("Boxart", 1, gba));
	CHECK(!pp_name_visible("VIDEO", 1, gba));
	CHECK(!pp_name_visible(".media", 1, gba));
	CHECK(pp_name_visible("Hacks", 1, gba));
	CHECK(pp_name_visible("video.gba", 0, gba));
	{ /* Ports (systems.c): the scripts only, never a folder (PP_EXT_NO_DIRS) */
		static const char *const ports[] = { PP_EXT_NO_DIRS, "sh", NULL };
		CHECK(pp_name_visible("PortMaster.sh", 0, ports));
		CHECK(pp_name_visible("Game.SH", 0, ports));
		CHECK(!pp_name_visible("PortMaster", 1, ports));
		CHECK(!pp_name_visible("game.sh", 1, ports));
		CHECK(!pp_name_visible("notes.txt", 0, ports));
		CHECK(!pp_name_visible("._Game.sh", 0, ports));
	}
	CHECK_EQ(pp_media_dir_kind("Video"), MD_VIDEO);
	CHECK_EQ(pp_media_dir_kind(".Videos"), MD_VIDEOS);
	CHECK_EQ(pp_media_dir_kind("videos"), MD_ES_VIDEOS);
	CHECK_EQ(pp_media_dir_kind("Labels"), MD_LABELS);
	CHECK(!pp_name_visible("labels", 1, gba));
	CHECK_EQ(pp_media_dir_kind("Screenshots"), MD_SHOTS);
	CHECK(!pp_name_visible("screenshots", 1, gba));
	CHECK_EQ(pp_media_dir_kind("Box3D"), MD_BOX3D);
	CHECK_EQ(pp_media_dir_kind("titles"), MD_TITLES);
	CHECK_EQ(pp_media_dir_kind("logos"), MD_LOGOS);
	CHECK(!pp_name_visible("box3d", 1, gba) && !pp_name_visible("Titles", 1, gba) && !pp_name_visible("logos", 1, gba));

	char dir[512];
	struct pp_listing l;
	struct pp_media_index ix;
	snprintf(dir, sizeof dir, "%s/Roms/GBA", g_dir);
	CHECK_EQ(pp_list_dir(dir, gba, &l, NULL, NULL), 0);
	CHECK_EQ(l.count, 8);
	CHECK_EQ(l.media_dirs, MD_BOXART | MD_VIDEO | MD_MEDIA | MD_VIDEOS | MD_LABELS | MD_SHOTS);
	CHECK_EQ(item_named(&l, "labels"), -1);
	CHECK_EQ(item_named(&l, "screenshots"), -1);
	CHECK_EQ(item_named(&l, "boxart"), -1);
	CHECK_EQ(item_named(&l, "video"), -1);
	CHECK(item_named(&l, "Hacks") >= 0);
	CHECK_EQ(pp_media_index_build((const char *const[]){ dir }, 1, NULL, 0, &l, &ix), 0);
	CHECK_EQ(ix.count, l.count);
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Advance Wars.gba")]), "boxart/Advance Wars.png");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Golden Sun.gba")]), "boxart/golden sun.jpg");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Zelda.gba")]), "boxart/Zelda.JPG");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Ms. Pac-Man.gba")]), "boxart/Ms. Pac-Man.png");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Metroid.zip")]), ".media/Metroid.png");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "No Art.gba")]), "");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Hacks")]), "");
	CHECK_STR(media_rel(&ix, ix.video[item_named(&l, "Advance Wars.gba")]), "video/Advance Wars.mp4");
	CHECK_STR(media_rel(&ix, ix.video[item_named(&l, "Golden Sun.gba")]), ".videos/Golden Sun.mp4");
	CHECK_STR(media_rel(&ix, ix.video[item_named(&l, "Zelda.gba")]), "");
	CHECK_EQ(ix.n_art, 5);
	CHECK_EQ(ix.n_video, 2);
	CHECK_STR(media_rel(&ix, ix.label[item_named(&l, "Advance Wars.gba")]), "labels/Advance Wars.png");
	CHECK_STR(media_rel(&ix, ix.label[item_named(&l, "Golden Sun.gba")]), "labels/Golden Sun.jpg");
	CHECK_STR(media_rel(&ix, ix.label[item_named(&l, "No Art.gba")]), "labels/No Art.png");
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "No Art.gba")]), "");
	CHECK_STR(media_rel(&ix, ix.label[item_named(&l, "Zelda.gba")]), "");
	CHECK_STR(media_rel(&ix, ix.label[item_named(&l, "Hacks")]), "");
	CHECK_EQ(ix.n_label, 3);
	CHECK_STR(media_rel(&ix, ix.shot[item_named(&l, "Zelda.gba")]), "screenshots/zelda.png");
	CHECK_STR(media_rel(&ix, ix.shot[item_named(&l, "No Art.gba")]), "");
	CHECK_EQ(ix.n_shot, 1);
	CHECK_STR(media_rel(&ix, ix.art[item_named(&l, "Zelda.gba")]), "boxart/Zelda.JPG"); /* never a screenshot */
	pp_media_index_free(&ix);
	pp_listing_free(&l);

	/* No media folders: nothing found and nothing read. Only .media: used. */
	snprintf(dir, sizeof dir, "%s/Roms/GBA/Hacks", g_dir);
	CHECK_EQ(pp_list_dir(dir, gba, &l, NULL, NULL), 0);
	CHECK_EQ(l.media_dirs, 0);
	pp_listing_free(&l);
	puts_("Roms/NES/Mario.nes", "x");
	puts_("Roms/NES/.media/Mario.png", "p");
	static const char *const nes[] = { "nes", NULL };
	snprintf(dir, sizeof dir, "%s/Roms/NES", g_dir);
	CHECK_EQ(pp_list_dir(dir, nes, &l, NULL, NULL), 0);
	CHECK_EQ(l.media_dirs, MD_MEDIA);
	CHECK_EQ(pp_media_index_build((const char *const[]){ dir }, 1, NULL, 0, &l, &ix), 0);
	CHECK_STR(media_rel(&ix, ix.art[0]), ".media/Mario.png");
	pp_media_index_free(&ix);
	pp_listing_free(&l);

	/* Game picture's own folders (gamepic.h): each its column, a system with only one of them found too. */
	puts_("Roms/NES/box3d/mario.PNG", "p");
	puts_("Roms/NES/titles/Mario.jpg", "p");
	puts_("Roms/NES/logos/Mario.png", "p");
	CHECK_EQ(pp_list_dir(dir, nes, &l, NULL, NULL), 0);
	CHECK_EQ(l.count, 1);
	CHECK_EQ(l.media_dirs, MD_MEDIA | MD_BOX3D | MD_TITLES | MD_LOGOS);
	CHECK_EQ(l.src_media[0], l.media_dirs);
	CHECK_EQ(pp_media_index_build((const char *const[]){ dir }, 1, NULL, 0, &l, &ix), 0);
	CHECK_STR(media_rel(&ix, ix.art[0]), ".media/Mario.png");
	CHECK_STR(media_rel(&ix, ix.box3d[0]), "box3d/mario.PNG");
	CHECK_STR(media_rel(&ix, ix.title[0]), "titles/Mario.jpg");
	CHECK_STR(media_rel(&ix, ix.logo[0]), "logos/Mario.png");
	CHECK(ix.n_box3d == 1 && ix.n_title == 1 && ix.n_logo == 1 && ix.n_shot == 0);
	pp_media_index_free(&ix);
	pp_listing_free(&l);

	/* The carousel's game count (pp_count_games): the files the lists show, in every folder under it,
	 * not the folders; media folders, hidden names and other files left out. */
	puts_("Roms/GBA/Hacks/Deeper/Deepest/Last.gba", "x");
	puts_("Roms/GBA/Hacks/Deeper/notes.txt", "t");
	puts_("Roms/GBA/Hacks/boxart/Hack.png", "p");
	puts_("Roms/GBA/Hacks/.hidden.gba", "x");
	puts_("Roms/GBA/Hacks/Second.zip", "x");
	snprintf(dir, sizeof dir, "%s/Roms/GBA/Empty", g_dir);
	mkdir(dir, 0755);
	unsigned games = 0, folders = 0;
	snprintf(dir, sizeof dir, "%s/Roms/GBA", g_dir);
	CHECK_EQ(pp_count_games(dir, gba, 0, NULL, &games, &folders), 0);
	CHECK_EQ(games, 10); /* the 7 files here, Hack.gba, Second.zip, Last.gba */
	CHECK_EQ(folders, 5); /* GBA, Empty, Hacks, Deeper, Deepest: not boxart, video, .media, .videos */
	games = folders = 0;
	snprintf(dir, sizeof dir, "%s/Roms/GBA/Hacks", g_dir);
	CHECK_EQ(pp_count_games(dir, gba, PP_COUNT_DEPTH_MAX, NULL, &games, &folders), 0);
	CHECK_EQ(games, 2); /* the deepest level counted: the folders in it are left out */
	CHECK_EQ(folders, 1);
	games = folders = 0;
	CHECK_EQ(pp_count_games(dir, gba, 1, count_stop_now, &games, &folders), 1);
	games = folders = 0;
	snprintf(dir, sizeof dir, "%s/Roms/None", g_dir);
	CHECK_EQ(pp_count_games(dir, gba, 1, NULL, &games, &folders), -1);
	CHECK_EQ(games + folders, 0);

	char cmd[300];
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
	if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
}

/* The game a file in a folder is of ("Foo:<kind>" for each place that has it, one after another). */
static const char *places_of(const char *folder, const char *name)
{
	static char out[200];
	out[0] = 0;
	for (const struct pp_media_place *p = pp_media_places; p->folder; p++) {
		const size_t n = strcmp(p->folder, folder) ? 0 : pp_media_stem(p, name, NULL);
		if (n) snprintf(out + strlen(out), sizeof out - strlen(out), "%.*s:%d ", (int)n, name, p->kind);
	}
	return out;
}

/* Which game a file belongs to, by its name. */
void test_media_places(void)
{
	_Static_assert(PM_BOX == 0 && PM_SHOT == 2 && PM_TITLE == 3 && PM_LOGO == 4 && PM_VIDEO == 6, "the numbers below");
	CHECK_STR(places_of("images", "Foo-thumb.png"), "Foo:0 ");
	CHECK_STR(places_of("images", "Foo-image.JPG"), "Foo:2 ");
	CHECK_STR(places_of("images", "Foo-titleshot.jpeg"), "Foo:3 ");
	CHECK_STR(places_of("images", "Foo-Marquee.png"), "Foo:4 ");
	/* Only the last one is the suffix. */
	CHECK_STR(places_of("images", "Foo-image-image.png"), "Foo-image:2 ");
	CHECK_STR(places_of("images", "Foo-image-thumb.png"), "Foo-image:0 ");
	CHECK_STR(places_of("images", "A - B-C (USA)-image.png"), "A - B-C (USA):2 ");
	CHECK_STR(places_of("images", "Ms. Pac-Man-thumb.png"), "Ms. Pac-Man:0 ");
	/* No picture of ours, or of no game. */
	CHECK_STR(places_of("images", "Foo.png"), "");
	CHECK_STR(places_of("images", "Foo-cartridge.png"), "");
	CHECK_STR(places_of("images", "Foo-box.png"), "");
	CHECK_STR(places_of("images", "Foo-wheel.png"), "");
	CHECK_STR(places_of("images", "Foo-fanart.jpg"), "");
	CHECK_STR(places_of("images", "Foo-thumb.qoi"), "");
	CHECK_STR(places_of("images", "Foo-thumb"), "");
	CHECK_STR(places_of("images", "-thumb.png"), "");
	CHECK_STR(places_of("images", "._Foo-thumb.png"), "");
	/* A clip with the suffix may also be of a game whose name ends in it. */
	CHECK_STR(places_of("videos", "Foo-video.mp4"), "Foo:6 Foo-video:6 ");
	CHECK_STR(places_of("videos", "Foo.mp4"), "Foo:6 ");
	CHECK_STR(places_of("videos", "Foo.mkv"), "");
	CHECK_STR(places_of("Imgs", "Foo-image.png"), "Foo-image:0 ");
	CHECK_STR(places_of("Imgs", "Foo.qoi"), "");
	CHECK_STR(places_of("boxart", "Foo-thumb.png"), "Foo-thumb:0 ");

	/* One folder of ours for each kind, found under any case; the others are only read. */
	for (int k = 0; k < PM_KINDS; k++) {
		CHECK(pp_media_own_folder(k) && !pp_media_foreign(pp_media_own_folder(k)));
		CHECK(pp_media_dir_kind(pp_media_own_folder(k)) & pp_media_kind_dirs(k));
	}
	CHECK_STR(pp_media_own_folder(PM_SHOT), "screenshots");
	CHECK(pp_media_foreign("images") && pp_media_foreign("Videos") && pp_media_foreign("imgs") && pp_media_foreign("Imgs_med") &&
	      pp_media_foreign("manuals") && pp_media_foreign(".media"));
	CHECK(!pp_media_foreign("Hacks") && !pp_media_foreign("Boxart"));
	CHECK_EQ(pp_media_top_dirs(), MD_ES_IMAGES | MD_ES_VIDEOS | MD_IMGS);
}

static struct pp_listing g_l;
static struct pp_media_index g_ix;

/* sub (below Roms/SYS/) listed and indexed, with the media folders the system's own listing saw. */
static void index_of(const char *sys, const char *sub, const char *const *exts)
{
	char top[600], dir[700];
	unsigned media;
	pp_media_index_free(&g_ix);
	pp_listing_free(&g_l);
	snprintf(top, sizeof top, "%s/Roms/%s", g_dir, sys);
	snprintf(dir, sizeof dir, "%s%s%s", top, *sub ? "/" : "", sub);
	CHECK_EQ(pp_list_dir(top, exts, &g_l, NULL, NULL), 0);
	media = g_l.media_dirs & pp_media_top_dirs();
	pp_listing_free(&g_l);
	CHECK_EQ(pp_list_dir(dir, exts, &g_l, NULL, NULL), 0);
	const struct pp_media_more more = { pp_media_places, media, 0, top, "" };
	CHECK_EQ(pp_media_index_build((const char *const[]){ dir }, 1, &more, *sub != 0, &g_l, &g_ix), 0);
}

static const char *of(const uint32_t *column, const char *name)
{
	const int i = item_named(&g_l, name);
	return i < 0 ? "(not listed)" : media_rel(&g_ix, column[i]);
}

/* The pictures and clips other systems leave on a card. */
void test_media_other_systems(void)
{
	static const char *const gba[] = { "gba", "zip", NULL };
	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-media-%d", (int)getpid());
	mkdir(g_dir, 0755);
	puts_("Roms/gba/Foo.gba", "x");
	puts_("Roms/gba/Foo-image.gba", "x");
	puts_("Roms/gba/Bar.zip", "x");
	puts_("Roms/gba/Mixed.gba", "x");
	puts_("Roms/gba/Hacks/Foo Hack.gba", "x");
	puts_("Roms/gba/Hacks/Beside.gba", "x");
	puts_("Roms/gba/Hacks/Bar.gba", "x");
	puts_("Roms/gba/images/Foo-image.png", "p");
	puts_("Roms/gba/images/Foo-thumb.jpg", "p");
	puts_("Roms/gba/images/foo-THUMB.jpeg", "p"); /* .jpg first */
	puts_("Roms/gba/images/Foo-marquee.png", "p");
	puts_("Roms/gba/images/Foo-titleshot.png", "p");
	puts_("Roms/gba/images/Foo-image-image.png", "p");
	puts_("Roms/gba/images/Bar.png", "p");
	puts_("Roms/gba/images/Bar-cartridge.png", "p");
	puts_("Roms/gba/images/Mixed-thumb.png", "p");
	puts_("Roms/gba/images/Mixed-image.png", "p");
	puts_("Roms/gba/images/Mixed-marquee.png", "p");
	puts_("Roms/gba/images/Foo Hack-thumb.png", "p");
	puts_("Roms/gba/images/Beside-thumb.png", "p");
	puts_("Roms/gba/videos/Foo.mp4", "v");
	puts_("Roms/gba/videos/Foo-video.mp4", "v"); /* before the plain name */
	puts_("Roms/gba/videos/Bar.mp4", "v");
	puts_("Roms/gba/videos/Mixed-video.mp4", "v");
	puts_("Roms/gba/boxart/Mixed.jpeg", "p");    /* ours first, whatever the extension */
	puts_("Roms/gba/screenshots/Mixed.png", "p");
	puts_("Roms/gba/video/Mixed.mp4", "v");
	puts_("Roms/gba/boxart/Bar.png", "p");
	puts_("Roms/gba/Hacks/images/Beside-thumb.jpg", "p");

	index_of("gba", "", gba);
	CHECK_EQ(g_l.count, 5); /* four games and Hacks */
	CHECK_EQ(g_l.media_dirs, MD_BOXART | MD_SHOTS | MD_VIDEO | MD_ES_IMAGES | MD_ES_VIDEOS);
	CHECK_STR(of(g_ix.art, "Foo.gba"), "images/Foo-thumb.jpg");
	CHECK_STR(of(g_ix.shot, "Foo.gba"), "images/Foo-image.png");
	CHECK_STR(of(g_ix.logo, "Foo.gba"), "images/Foo-marquee.png");
	CHECK_STR(of(g_ix.title, "Foo.gba"), "images/Foo-titleshot.png");
	CHECK_STR(of(g_ix.video, "Foo.gba"), "videos/Foo-video.mp4");
	CHECK_STR(of(g_ix.label, "Foo.gba"), "");
	CHECK_STR(of(g_ix.box3d, "Foo.gba"), "");
	CHECK_STR(of(g_ix.shot, "Foo-image.gba"), "images/Foo-image-image.png");
	CHECK_STR(of(g_ix.art, "Foo-image.gba"), "");
	CHECK_STR(of(g_ix.art, "Bar.zip"), "boxart/Bar.png");
	CHECK_STR(of(g_ix.shot, "Bar.zip"), "");
	CHECK_STR(of(g_ix.label, "Bar.zip"), "");
	CHECK_STR(of(g_ix.video, "Bar.zip"), "videos/Bar.mp4");
	CHECK_STR(of(g_ix.art, "Mixed.gba"), "boxart/Mixed.jpeg");
	CHECK_STR(of(g_ix.shot, "Mixed.gba"), "screenshots/Mixed.png");
	CHECK_STR(of(g_ix.logo, "Mixed.gba"), "images/Mixed-marquee.png"); /* each kind by itself */
	CHECK_STR(of(g_ix.video, "Mixed.gba"), "video/Mixed.mp4");

	/* A folder below: beside the game first, then the system's folder, but not what is ours there. */
	index_of("gba", "Hacks", gba);
	CHECK_EQ(g_l.count, 3);
	CHECK_STR(of(g_ix.art, "Foo Hack.gba"), "images/Foo Hack-thumb.png");
	CHECK_STR(of(g_ix.art, "Beside.gba"), "Hacks/images/Beside-thumb.jpg");
	CHECK_STR(of(g_ix.art, "Bar.gba"), "");
	CHECK_STR(of(g_ix.video, "Bar.gba"), "videos/Bar.mp4");

	/* Imgs: one picture a game, after every other place. */
	puts_("Roms/SFC/Foo.sfc", "x");
	puts_("Roms/SFC/Bar.sfc", "x");
	puts_("Roms/SFC/Baz.sfc", "x");
	puts_("Roms/SFC/Sub/Deep.sfc", "x");
	puts_("Roms/SFC/Imgs/foo.png", "p");
	puts_("Roms/SFC/Imgs/Bar.jpg", "p");
	puts_("Roms/SFC/Imgs/Baz.qoi", "p");
	puts_("Roms/SFC/Imgs/Deep.png", "p");
	puts_("Roms/SFC/Imgs_med/Baz.png", "p");
	puts_("Roms/SFC/images/Bar-thumb.png", "p");
	static const char *const sfc[] = { "sfc", NULL };
	index_of("SFC", "", sfc);
	CHECK_EQ(g_l.count, 4);
	CHECK_STR(of(g_ix.art, "Foo.sfc"), "Imgs/foo.png");
	CHECK_STR(of(g_ix.art, "Bar.sfc"), "images/Bar-thumb.png");
	CHECK_STR(of(g_ix.art, "Baz.sfc"), "");
	index_of("SFC", "Sub", sfc);
	CHECK_STR(of(g_ix.art, "Deep.sfc"), "Imgs/Deep.png");
	pp_media_index_free(&g_ix);
	pp_listing_free(&g_l);

	/* Several folders of one system: each game's pictures are those of its own. */
	char a[600], b[600];
	snprintf(a, sizeof a, "%s/Roms/snes", g_dir);
	snprintf(b, sizeof b, "%s/Roms/SFC", g_dir);
	puts_("Roms/snes/Foo.sfc", "x");
	puts_("Roms/snes/images/Baz-thumb.png", "p");
	CHECK_EQ(pp_list_dirs((const char *const[]){ a, b }, 2, sfc, &g_l, NULL, NULL), 0);
	CHECK_EQ(pp_media_index_build((const char *const[]){ a, b }, 2, NULL, 0, &g_l, &g_ix), 0);
	CHECK_EQ(g_ix.n_art, 2);
	CHECK_STR(of(g_ix.art, "Baz.sfc"), "");
	pp_media_index_free(&g_ix);
	pp_listing_free(&g_l);

	char cmd[300];
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
	if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
}

/* sys's folders (two at most, below Roms/) listed and indexed with the tree at top; sub: a folder in the first. */
static void index_tree(const char *top, const char *const *sys, int n, const char *sub, const char *const *exts)
{
	static char dir[2][700], at[2][PP_TREE_PATH];
	struct pp_media_tree t;
	struct pp_media_more more[2];
	const char *const dirs[] = { dir[0], dir[1] };
	pp_media_index_free(&g_ix);
	pp_listing_free(&g_l);
	pp_media_tree_find(top, &t);
	for (int i = 0; i < n; i++) {
		snprintf(dir[i], sizeof dir[i], "%s/Roms/%s%s%s", g_dir, sys[i], *sub ? "/" : "", sub);
		at[i][0] = 0;
		more[i] = (struct pp_media_more){ pp_media_tree_places, pp_media_tree_dirs(&t, sys[i], strlen(sys[i]), at[i], sizeof at[i]), i, at[i], sub };
	}
	CHECK_EQ(pp_list_dirs(dirs, n, exts, &g_l, NULL, NULL), 0);
	CHECK_EQ(pp_media_index_build(dirs, n, more, n, &g_l, &g_ix), 0);
}

/* ... a file by its path below g_dir. */
static const char *at(const uint32_t *column, const char *name)
{
	static char path[1024];
	const int i = item_named(&g_l, name);
	path[0] = 0;
	if (i >= 0) pp_media_index_path(&g_ix, column[i], path, sizeof path);
	return path[0] ? path + strlen(g_dir) + 1 : "";
}

static int ix_none(int i)
{
	return i >= 0 && !g_ix.art[i] && !g_ix.box3d[i] && !g_ix.shot[i] && !g_ix.title[i] && !g_ix.logo[i] && !g_ix.video[i];
}

/* What another system keeps apart from the games: <system>/<kind>/<the game's folder>/<its name>. */
void test_media_tree(void)
{
	static const char *const gba[] = { "gba", NULL }, *const one[] = { "gba" }, *const two[] = { "gba", "Game Boy Advance (GBA)" };
	struct pp_media_tree t;
	char out[PP_TREE_PATH], cmd[300], want[400];
	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-media-%d", (int)getpid());
	mkdir(g_dir, 0755);
	puts_("Roms/gba/Foo.gba", "x");
	puts_("Roms/gba/Bar.gba", "x");
	puts_("Roms/gba/Hacks/Foo.gba", "x");
	puts_("Roms/gba/Hacks/Deep.gba", "x");
	puts_("Roms/Game Boy Advance (GBA)/Foo.gba", "x");
	puts_("Roms/Game Boy Advance (GBA)/Other.gba", "x");

	/* No tree: nothing is asked for. */
	pp_media_tree_find(g_dir, &t);
	CHECK(!t.media[0] && !t.texts[0]);
	CHECK_EQ(pp_media_tree_dirs(&t, "gba", 3, out, sizeof out), 0);

	/* The second place, then the first before it, whatever it has. */
	puts_("downloaded_media/gba/covers/Bar.png", "p");
	pp_media_tree_find(g_dir, &t);
	snprintf(want, sizeof want, "%s/downloaded_media", g_dir);
	CHECK_STR(t.media, want);
	CHECK(!t.texts[0]);
	index_tree(g_dir, one, 1, "", gba);
	CHECK_STR(at(g_ix.art, "Bar.gba"), "downloaded_media/gba/covers/Bar.png");
	puts_("ES-DE/gamelists/gba/gamelist.xml", "x");
	puts_("ES-DE/downloaded_media/gba/covers/foo.JPG", "p"); /* names in any case */
	pp_media_tree_find(g_dir, &t);
	snprintf(want, sizeof want, "%s/ES-DE/downloaded_media", g_dir);
	CHECK_STR(t.media, want);
	snprintf(want, sizeof want, "%s/ES-DE/gamelists", g_dir);
	CHECK_STR(t.texts, want);

	puts_("ES-DE/downloaded_media/gba/covers/Foo.jpeg", "p");
	puts_("ES-DE/downloaded_media/gba/covers/Bar.webp", "p");
	puts_("ES-DE/downloaded_media/gba/3dboxes/Foo.png", "p");
	puts_("ES-DE/downloaded_media/gba/screenshots/Foo.png", "p");
	puts_("ES-DE/downloaded_media/gba/titlescreens/Foo.png", "p");
	puts_("ES-DE/downloaded_media/gba/marquees/Foo.png", "p");
	puts_("ES-DE/downloaded_media/gba/videos/Foo.mp4", "v");
	puts_("ES-DE/downloaded_media/gba/videos/Bar.mkv", "v");
	puts_("ES-DE/downloaded_media/gba/miximages/Bar.png", "p");
	puts_("ES-DE/downloaded_media/gba/physicalmedia/Bar.png", "p");
	puts_("ES-DE/downloaded_media/gba/fanart/Bar.png", "p");
	puts_("ES-DE/downloaded_media/gba/backcovers/Bar.png", "p");
	puts_("ES-DE/downloaded_media/gba/covers/Deep.png", "p");
	puts_("ES-DE/downloaded_media/gba/covers/Hacks/Foo.png", "p");
	puts_("ES-DE/downloaded_media/gba/videos/Hacks/Deep.mp4", "v");
	pp_media_tree_find(g_dir, &t);
	const unsigned all = MD_T_COVERS | MD_T_3DBOXES | MD_T_SHOTS | MD_T_TITLES | MD_T_MARQUEES | MD_T_VIDEOS;
	CHECK_EQ(pp_media_tree_dirs(&t, "gba/Hacks", 3, out, sizeof out), all);
	CHECK_EQ(pp_media_tree_dirs(&t, "snes", 4, out, sizeof out), 0);
	unsigned kinds = 0;
	for (int k = 0; k < PM_KINDS; k++) kinds |= pp_media_kind_dirs(k);
	CHECK_EQ(kinds & all, all);
	index_tree(g_dir, one, 1, "", gba);
	CHECK_STR(at(g_ix.art, "Foo.gba"), "ES-DE/downloaded_media/gba/covers/foo.JPG");
	CHECK_STR(at(g_ix.box3d, "Foo.gba"), "ES-DE/downloaded_media/gba/3dboxes/Foo.png");
	CHECK_STR(at(g_ix.shot, "Foo.gba"), "ES-DE/downloaded_media/gba/screenshots/Foo.png");
	CHECK_STR(at(g_ix.title, "Foo.gba"), "ES-DE/downloaded_media/gba/titlescreens/Foo.png");
	CHECK_STR(at(g_ix.logo, "Foo.gba"), "ES-DE/downloaded_media/gba/marquees/Foo.png");
	CHECK_STR(at(g_ix.video, "Foo.gba"), "ES-DE/downloaded_media/gba/videos/Foo.mp4");
	CHECK_STR(at(g_ix.label, "Foo.gba"), "");
	CHECK(ix_none(item_named(&g_l, "Bar.gba")));

	/* A folder below: the same one in each kind's, not those above it. */
	index_tree(g_dir, one, 1, "Hacks", gba);
	CHECK_STR(at(g_ix.art, "Foo.gba"), "ES-DE/downloaded_media/gba/covers/Hacks/Foo.png");
	CHECK_STR(at(g_ix.art, "Deep.gba"), "");
	CHECK_STR(at(g_ix.video, "Deep.gba"), "ES-DE/downloaded_media/gba/videos/Hacks/Deep.mp4");

	/* Several folders of one system: each under its own name. */
	puts_("ES-DE/downloaded_media/Game Boy Advance (GBA)/covers/Other.png", "p");
	index_tree(g_dir, two, 2, "", gba);
	CHECK_STR(at(g_ix.art, "Other.gba"), "ES-DE/downloaded_media/Game Boy Advance (GBA)/covers/Other.png");
	CHECK_EQ(g_ix.n_art, 2); /* the other Foo has none */

	/* What is beside the game wins, kind by kind. */
	puts_("Roms/gba/images/Foo-thumb.png", "p");
	puts_("Roms/gba/video/Foo.mp4", "v");
	index_tree(g_dir, one, 1, "", gba);
	CHECK_STR(at(g_ix.art, "Foo.gba"), "Roms/gba/images/Foo-thumb.png");
	CHECK_STR(at(g_ix.video, "Foo.gba"), "Roms/gba/video/Foo.mp4");
	CHECK_STR(at(g_ix.shot, "Foo.gba"), "ES-DE/downloaded_media/gba/screenshots/Foo.png");

	/* Its folders' names hide nothing under Roms, and none of them is ours. */
	CHECK(pp_name_visible("covers", 1, gba) && pp_name_visible("marquees", 1, gba) && pp_name_visible("3dboxes", 1, gba));
	for (const struct pp_media_place *p = pp_media_tree_places; p->folder; p++) CHECK(!p->ours && !p->top);

	/* Where a change is one of the tree's. */
	CHECK(pp_media_tree_has("/c", NULL, 0, "/c/es-de") && pp_media_tree_has("/c", NULL, 0, "/c/downloaded_media/gba/covers/A.png"));
	CHECK(pp_media_tree_has("/c", "gba", 3, "/c/ES-DE/gamelists") && pp_media_tree_has("/c", "gba", 3, "/c/ES-DE/Gamelists/GBA/gamelist.xml"));
	CHECK(!pp_media_tree_has("/c", "gba", 3, "/c/ES-DE/gamelists/gbc") && !pp_media_tree_has("/c", "gb", 2, "/c/downloaded_media/gba"));
	CHECK(!pp_media_tree_has("/c", NULL, 0, "/c/Roms/gba") && !pp_media_tree_has("/c", NULL, 0, "/c/ES-DE/themes"));

	pp_media_index_free(&g_ix);
	pp_listing_free(&g_l);
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
	if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
}

/* Other systems' folders are in no list and no count, the pictures in them neither where a picture is a game. */
void test_media_hidden_folders(void)
{
	static const char *const p8[] = { "p8", "png", NULL }, *const names[] = { "images", "Videos", "Imgs", "imgs_med", "Imgs_small",
		"manuals", "magazines", "media", "medias", "downloaded_images", "downloaded_videos" };
	char dir[600], rel[100], cmd[300];
	unsigned games = 0, folders = 0;
	snprintf(g_dir, sizeof g_dir, "/tmp/pp-unit-media-%d", (int)getpid());
	mkdir(g_dir, 0755);
	snprintf(dir, sizeof dir, "%s/Roms/pico8", g_dir);
	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
		CHECK(!pp_name_visible(names[i], 1, p8));
		snprintf(rel, sizeof rel, "Roms/pico8/%s/Celeste.p8.png", names[i]);
		puts_(rel, "x");
	}
	CHECK_EQ(pp_dir_has_visible(dir, p8), 0);
	puts_("Roms/pico8/Celeste.p8.png", "x");
	puts_("Roms/pico8/Carts/Two.p8", "x");
	puts_("Roms/pico8/Carts/images/Two-image.png", "x");
	CHECK_EQ(pp_list_dir(dir, p8, &g_l, NULL, NULL), 0);
	CHECK_EQ(g_l.count, 2);
	CHECK(item_named(&g_l, "Celeste.p8.png") >= 0 && item_named(&g_l, "Carts") >= 0);
	CHECK_EQ(g_l.media_dirs, MD_ES_IMAGES | MD_ES_VIDEOS | MD_IMGS); /* the rest are not read */
	pp_listing_free(&g_l);
	CHECK_EQ(pp_count_games(dir, p8, 0, NULL, &games, &folders), 0);
	CHECK_EQ(games, 2);
	CHECK_EQ(folders, 2);
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
	if (system(cmd) != 0) fprintf(stderr, "cleanup failed\n");
}
