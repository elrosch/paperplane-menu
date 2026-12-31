/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: reading and sorting a folder. No display, no threads. */
#ifndef PP_LISTING_H
#define PP_LISTING_H

#include <stdatomic.h>
#include "pp.h"

#define PP_LIST_DIRS 16 /* folders in one list at most */
#define PP_TREE_PATH 700
struct pp_item {
	uint32_t off;      /* the file's name, in pool */
	uint32_t is_dir:1;
	uint32_t src:4;    /* which of the folders listed together it is in (pp_list_dirs) */
	uint32_t set:1;    /* an arcade set (PP_EXT_SETS): its game's name is behind the file's in pool */
	uint32_t first:1;  /* before every other entry, folders too (PP_EXT_SPLORE) */
	uint32_t stem:25;  /* its bytes without the extension: what its pictures and saves are named after */
	uint32_t name;     /* the name to show, in pool, and its bytes: the scraped one (names.h), else the stem, or an arcade set's
	                      (PP_EXT_SETS) */
	uint32_t shown;
	uint32_t place;    /* an arcade set's place among all sets by name, from 1; else 0, and in a list with scraped names */
};

/* Media folders seen while listing a folder. They are never listed. MD_PORT_DIRS: a Ports listing (PP_EXT_NO_DIRS) saw a
 * port's own folder, which may hold the port's pictures (port_art.h). */
enum pp_media_dir { MD_BOXART = 1, MD_VIDEO = 2, MD_MEDIA = 4, MD_VIDEOS = 8, MD_PORT_DIRS = 16, MD_LABELS = 32, MD_SHOTS = 64,
                    MD_BOX3D = 128, MD_TITLES = 256, MD_LOGOS = 512, MD_ES_IMAGES = 1024, MD_ES_VIDEOS = 2048, MD_IMGS = 4096,
                    /* in a media tree (pp_media_tree) */
                    MD_T_COVERS = 1 << 13, MD_T_3DBOXES = 1 << 14, MD_T_SHOTS = 1 << 15, MD_T_TITLES = 1 << 16,
                    MD_T_MARQUEES = 1 << 17, MD_T_VIDEOS = 1 << 18 };

/* What a game can have, in the scraper's order (ss_game.h enum ss_kind). */
enum pp_media_kind { PM_BOX, PM_BOX3D, PM_SHOT, PM_TITLE, PM_LOGO, PM_LABEL, PM_VIDEO, PM_KINDS };

/* A place a game's media can be in: <folder>/<the game's file name without its extension><suffix>.<ext>. */
struct pp_media_place {
	unsigned dir;            /* the folder's enum pp_media_dir */
	const char *folder;
	const char *suffix;
	const char *const *exts; /* in order: the first a game has wins */
	unsigned char kind;      /* enum pp_media_kind */
	unsigned char ours;      /* the scraper's; any other place is only ever read */
	unsigned char top;       /* the one in the system's folder is also for the games in the folders below it */
};
/* In order: the first with a game's file of a kind wins. The places of one folder follow each other; folder is NULL at the
 * end. */
extern const struct pp_media_place pp_media_places[];
/* The length of the game's name in the name of a file in p's folder, and its extension's index in p->exts (ext may be
 * NULL); 0 when it is no file of p's. */
size_t pp_media_stem(const struct pp_media_place *p, const char *name, int *ext);
/* The folders (enum pp_media_dir bits) with files of a kind, a media tree's too; those with a top place. */
unsigned pp_media_kind_dirs(int kind);
unsigned pp_media_top_dirs(void);
/* The folder of ours for a kind. */
const char *pp_media_own_folder(int kind);
/* A media folder of another system's, read or not: nothing in it is ever changed. */
int pp_media_foreign(const char *name);
/* The folders of places (a table as pp_media_places) that are in dir: one read of it. */
unsigned pp_media_dirs_in(const char *dir, const struct pp_media_place *places);

/* What another system keeps apart from the games, at the top of their card, under the names of the folders in Roms. Only
 * ever read. */
struct pp_media_tree {
	char media[PP_TREE_PATH]; /* <media>/<folder>/<a place's folder>/<the game's folders below its system's>/<file>; "" none */
	char texts[PP_TREE_PATH]; /* <texts>/<folder>/gamelist.xml; "" none */
};
/* The places in <media>/<folder>. Their folders' names say nothing about the folders under Roms. */
extern const struct pp_media_place pp_media_tree_places[];
/* Looks for the tree at the card's top. */
void pp_media_tree_find(const char *top, struct pp_media_tree *t);
/* <media>/<folder> into out, folder being the n bytes at name; which of the places' folders are there. */
unsigned pp_media_tree_dirs(const struct pp_media_tree *t, const char *name, size_t n, char *out, size_t len);
/* path (any case) is where a tree at top is or could be, in it or over it; with name (n bytes, else NULL) that folder's
 * part alone. */
int pp_media_tree_has(const char *top, const char *name, size_t n, const char *path);

struct pp_listing {
	struct pp_item *items;
	size_t count;
	char *pool;
	unsigned media_dirs; /* enum pp_media_dir bits, of all the folders */
	unsigned src_media[PP_LIST_DIRS]; /* ... of each, those in it only */
	unsigned gamelist;   /* a bit for each folder with a gamelist.xml (any case), or one in a media tree: ratings and
	                        synopses (ppinfo.h) */
};

/* Which media folder a folder name is (any case, as FAT ignores it), or 0. */
unsigned pp_media_dir_kind(const char *name);

/* A list of extensions, lower case, no dot, NULL at the end. Media folders (any case, those of other systems that are not
 * read too) are never visible: they hold the art and clips for the games beside them. A list whose first item is
 * PP_EXT_NO_DIRS shows no folder at all (Ports: the scripts only); no extension has a '/'. */
#define PP_EXT_NO_DIRS "/"
/* In a list of extensions, after the others: the files are arcade sets (setnames.h), listed and sorted by their games'
 * names, without those the core doesn't know. */
#define PP_EXT_SETS "/sets"
int pp_exts_sets(const char *const *exts);
/* Likewise (PICO-8's): the file PP_SPLORE_FILE, which opens Splore (pico8.h), is the list's first entry. */
#define PP_EXT_SPLORE "/splore"
#define PP_SPLORE_FILE "Splore.p8"
int pp_name_visible(const char *name, int is_dir, const char *const *exts);
/* A libretro core's own name, any case: RetroArch can keep saves in a folder of that name beside the games. Such a
 * folder is in no list while it holds no game. */
int pp_core_folder(const char *name);
/* The files the .m3u at path names, as they are from its folder: strings one after another, *len bytes in all. Freed by the
 * caller; NULL for no .m3u. */
char *pp_playlist_names(const char *path, size_t *len);
/* Where exts has m3u: the files an .m3u beside them names, its game's disks, are left out, and a folder that holds nothing
 * else. */
/* Reads path. progress may be NULL. pause_check, if set, runs between entries and may block.
 * Returns 0, or -1 with errno set and nothing kept. */
int pp_list_dir(const char *path, const char *const *exts, struct pp_listing *out,
                atomic_uint *progress, void (*pause_check)(void));
/* Several folders as one list. -1 when none of them can be read. */
int pp_list_dirs(const char *const *paths, int n, const char *const *exts, struct pp_listing *out,
                 atomic_uint *progress, void (*pause_check)(void));
/* Stops at the first thing worth showing (any arcade set: the start doesn't read setnames.h's file). 1 if there is one,
 * 0 if not, -1 with errno set if the folder cannot be opened. */
int pp_dir_has_visible(const char *path, const char *const *exts);
/* The Art Book Next carousel's game count: the files the game list would show in path
 * and, folder by folder, in every visible folder under it (pp_list_dir's rules; folders themselves
 * are not counted), added to *games; *folders gets one per folder read. depth: path's depth below the
 * system's folder (1 for a folder in it); folders deeper than PP_COUNT_DEPTH_MAX are left out. stop,
 * if set, runs between entries: when it says 1 the count ends at once. Returns 0 (counted), 1
 * (stopped: the sums are partial) or -1 with errno set (path cannot be opened). A folder below path
 * that cannot be opened adds nothing, as its list would show nothing. */
#define PP_COUNT_DEPTH_MAX 16
int pp_count_games(const char *path, const char *const *exts, int depth, int (*stop)(void),
                   unsigned *games, unsigned *folders);
void pp_listing_free(struct pp_listing *l);
/* Folders first, then by the name shown, then by the file's. Any thread. */
void pp_listing_sort(struct pp_listing *l);
/* An item's name without a scraped one, *len bytes in pool from the offset returned: its file's without the extension, or
 * its arcade set's. */
uint32_t pp_item_own_name(const char *pool, const struct pp_item *it, uint32_t *len);
/* Case-insensitive, numbers in order: "Game 2" before "Game 10". */
int pp_name_cmp(const char *a, const char *b);
/* Bytes of a file's name without its extension. */
size_t pp_name_shown(const char *name);

#endif
