/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: reading and sorting a folder.
 *
 * vfat gives the type in d_type without a stat (fs/fat/dir.c), so a listing of thousands
 * of files is one getdents stream with no per-file reads. */
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "listing.h"
#include "setnames.h"

#define MAX_ITEMS 200000u

static const char *ext_of(const char *name)
{
	const char *dot = strrchr(name, '.');
	return (dot && dot != name && dot[1]) ? dot + 1 : NULL;
}

size_t pp_name_shown(const char *name)
{
	const char *ext = ext_of(name);
	return ext ? (size_t)(ext - 1 - name) : strlen(name);
}

static const char *const g_pics[] = { "png", "jpg", "jpeg", NULL }, *const g_png[] = { "png", NULL }, *const g_mp4[] = { "mp4", NULL };

const struct pp_media_place pp_media_places[] = {
	{ MD_BOXART, "boxart", "", g_pics, PM_BOX, 1, 0 },
	{ MD_BOX3D, "box3d", "", g_pics, PM_BOX3D, 1, 0 },
	{ MD_SHOTS, "screenshots", "", g_pics, PM_SHOT, 1, 0 },
	{ MD_TITLES, "titles", "", g_pics, PM_TITLE, 1, 0 },
	{ MD_LOGOS, "logos", "", g_pics, PM_LOGO, 1, 0 },
	{ MD_LABELS, "labels", "", g_pics, PM_LABEL, 1, 0 },
	{ MD_VIDEO, "video", "", g_mp4, PM_VIDEO, 1, 0 },
	/* NextUI */
	{ MD_MEDIA, ".media", "", g_png, PM_BOX, 0, 0 },
	{ MD_VIDEOS, ".videos", "", g_mp4, PM_VIDEO, 0, 0 },
	/* EmulationStation: knulli, ROCKNIX, ArkOS */
	{ MD_ES_IMAGES, "images", "-thumb", g_pics, PM_BOX, 0, 1 },
	{ MD_ES_IMAGES, "images", "-image", g_pics, PM_SHOT, 0, 1 },
	{ MD_ES_IMAGES, "images", "-titleshot", g_pics, PM_TITLE, 0, 1 },
	{ MD_ES_IMAGES, "images", "-marquee", g_pics, PM_LOGO, 0, 1 },
	{ MD_ES_VIDEOS, "videos", "-video", g_mp4, PM_VIDEO, 0, 1 },
	{ MD_ES_VIDEOS, "videos", "", g_mp4, PM_VIDEO, 0, 1 },
	/* spruceOS, Onion, Anbernic */
	{ MD_IMGS, "Imgs", "", g_pics, PM_BOX, 0, 1 },
	{ 0 },
};

/* ES-DE */
const struct pp_media_place pp_media_tree_places[] = {
	{ MD_T_COVERS, "covers", "", g_pics, PM_BOX, 0, 0 },
	{ MD_T_3DBOXES, "3dboxes", "", g_pics, PM_BOX3D, 0, 0 },
	{ MD_T_SHOTS, "screenshots", "", g_pics, PM_SHOT, 0, 0 },
	{ MD_T_TITLES, "titlescreens", "", g_pics, PM_TITLE, 0, 0 },
	{ MD_T_MARQUEES, "marquees", "", g_pics, PM_LOGO, 0, 0 },
	{ MD_T_VIDEOS, "videos", "", g_mp4, PM_VIDEO, 0, 0 },
	{ 0 },
};
static const char *const g_tree_media[] = { "ES-DE/downloaded_media", "downloaded_media" }; /* the first there */
static const char g_tree_texts[] = "ES-DE/gamelists";

static unsigned dir_kind(const struct pp_media_place *p, const char *name)
{
	for (; p->folder; p++)
		if (!strcasecmp(name, p->folder)) return p->dir;
	return 0;
}

unsigned pp_media_dir_kind(const char *name) { return dir_kind(pp_media_places, name); }

unsigned pp_media_dirs_in(const char *dir, const struct pp_media_place *places)
{
	unsigned dirs = 0;
	DIR *d = opendir(dir);
	struct dirent *e;
	while (d && (e = readdir(d)))
		if (e->d_type != DT_REG) dirs |= dir_kind(places, e->d_name);
	if (d) closedir(d);
	return dirs;
}

static int tree_folder(const char *top, const char *rel, char out[PP_TREE_PATH])
{
	struct stat st;
	if (snprintf(out, PP_TREE_PATH, "%s/%s", top, rel) < PP_TREE_PATH && stat(out, &st) == 0 && S_ISDIR(st.st_mode)) return 1;
	out[0] = 0;
	return 0;
}

void pp_media_tree_find(const char *top, struct pp_media_tree *t)
{
	if (!tree_folder(top, g_tree_media[0], t->media)) tree_folder(top, g_tree_media[1], t->media);
	tree_folder(top, g_tree_texts, t->texts);
}

unsigned pp_media_tree_dirs(const struct pp_media_tree *t, const char *name, size_t n, char *out, size_t len)
{
	if (!t->media[0] || snprintf(out, len, "%s/%.*s", t->media, (int)n, name) >= (int)len) return 0;
	return pp_media_dirs_in(out, pp_media_tree_places);
}

int pp_media_tree_has(const char *top, const char *name, size_t n, const char *path)
{
	const char *const at[] = { g_tree_media[0], g_tree_media[1], g_tree_texts };
	const size_t k = strlen(path);
	char own[PP_TREE_PATH];
	for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) {
		const int o = snprintf(own, sizeof own, "%s/%s%s%.*s", top, at[i], name ? "/" : "", name ? (int)n : 0, name ? name : "");
		if (o >= (int)sizeof own) continue;
		const size_t both = k < (size_t)o ? k : (size_t)o;
		if (!strncasecmp(path, own, both) && (path[both] == 0 || path[both] == '/') && (own[both] == 0 || own[both] == '/')) return 1;
	}
	return 0;
}

/* Media folders of other systems that are not read. */
static int unread_media(const char *name)
{
	static const char *const names[] = { "manuals", "magazines", "media", "medias", "downloaded_images", "downloaded_videos", "Imgs_med",
	                                     "Imgs_small" };
	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
		if (!strcasecmp(name, names[i])) return 1;
	return 0;
}

int pp_media_foreign(const char *name)
{
	for (const struct pp_media_place *p = pp_media_places; p->folder; p++)
		if (!strcasecmp(name, p->folder)) return !p->ours;
	return unread_media(name);
}

size_t pp_media_stem(const struct pp_media_place *p, const char *name, int *ext)
{
	const char *e = name[0] == '.' ? NULL : ext_of(name); /* macOS "._x" too */
	const size_t cut = strlen(p->suffix);
	int x = 0;
	if (!e) return 0;
	while (p->exts[x] && strcasecmp(e, p->exts[x])) x++;
	const size_t n = (size_t)(e - 1 - name);
	if (!p->exts[x] || n <= cut || strncasecmp(name + n - cut, p->suffix, cut)) return 0;
	if (ext) *ext = x;
	return n - cut;
}

static unsigned kind_dirs(const struct pp_media_place *p, int kind)
{
	unsigned dirs = 0;
	for (; p->folder; p++)
		if (p->kind == kind) dirs |= p->dir;
	return dirs;
}

unsigned pp_media_kind_dirs(int kind) { return kind_dirs(pp_media_places, kind) | kind_dirs(pp_media_tree_places, kind); }

unsigned pp_media_top_dirs(void)
{
	unsigned dirs = 0;
	for (const struct pp_media_place *p = pp_media_places; p->folder; p++)
		if (p->top) dirs |= p->dir;
	return dirs;
}

const char *pp_media_own_folder(int kind)
{
	const struct pp_media_place *p = pp_media_places;
	while (p->folder && !(p->ours && p->kind == kind)) p++;
	return p->folder;
}

int pp_name_visible(const char *name, int is_dir, const char *const *exts)
{
	if (name[0] == '.' || name[0] == 0) return 0; /* ".", "..", hidden, and macOS "._x" */
	if (is_dir) {
		if (exts && exts[0] && !strcmp(exts[0], PP_EXT_NO_DIRS)) return 0; /* a list of files only (Ports) */
		/* What a Mac or a PC leaves on a card, and media folders */
		return strcmp(name, "System Volume Information") && strcmp(name, "__MACOSX") && !pp_media_dir_kind(name) && !unread_media(name);
	}
	if (!exts) return 1;
	if (exts[0] && !strcmp(exts[0], PP_EXT_NO_DIRS)) exts++; /* folders were answered above: none */
	const char *e = ext_of(name);
	if (!e) return 0;
	for (; *exts; exts++) {
		if (!strcasecmp(e, *exts)) return 1;
	}
	return 0;
}

int pp_core_folder(const char *name)
{
	static const char *const names[] = {
		"armGBA", "arqGBA", "arqM68K", "arqNDS", "arqSNES", "Beetle GBA", "Beetle Lynx", "Beetle NeoPop", "Beetle PCE", "Beetle PCE Fast", "Beetle PSX", "Beetle PSX HW",
		"Beetle Supafaust", "Beetle SuperGrafx", "Beetle WonderSwan", "DeSmuME", "DeSmuME 2015", "DSperate", "fake-08", "FCEUmm", "FinalBurn Neo", "Flycast", "Gambatte",
		"Gearsystem", "Genesis Plus GX", "gpSP", "Handy", "melonDS", "melonDS DS", "mGBA", "Mupen64Plus-Next", "Nestopia", "ParaLLEl N64", "PCSX-ReARMed",
		"PicoDrive", "PokeMini", "Potator", "PPSSPP", "PUAE", "PUAE 2021", "QuickNES", "RACE", "SameBoy", "SMS Plus GX", "Snes9x", "Snes9x 2002",
		"Snes9x 2005", "Snes9x 2005 Plus", "Snes9x 2010", "Stella", "Stella 2014", "SwanStation", "VBA Next", "VBA-M",
	};
	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
		if (!strcasecmp(name, names[i])) return 1;
	return 0;
}

int pp_name_cmp(const char *a, const char *b)
{
	const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
	for (;;) {
		if (isdigit(*x) && isdigit(*y)) {
			const unsigned char *xs = x, *ys = y;
			while (*xs == '0') xs++;
			while (*ys == '0') ys++;
			const unsigned char *xe = xs, *ye = ys;
			while (isdigit(*xe)) xe++;
			while (isdigit(*ye)) ye++;
			if (xe - xs != ye - ys) return (xe - xs) < (ye - ys) ? -1 : 1;
			for (; xs < xe; xs++, ys++) {
				if (*xs != *ys) return *xs < *ys ? -1 : 1;
			}
			x = xe;
			y = ye;
			continue;
		}
		int cx = tolower(*x), cy = tolower(*y);
		if (cx != cy) return cx < cy ? -1 : 1;
		if (!*x) return 0;
		x++;
		y++;
	}
}

static int exts_have(const char *const *exts, const char *what)
{
	for (; exts && *exts; exts++)
		if (!strcmp(*exts, what)) return 1;
	return 0;
}

int pp_exts_sets(const char *const *exts) { return exts_have(exts, PP_EXT_SETS); }

/* qsort takes no context argument, and qsort_r is not in every libc the menu is built with. */
static _Thread_local const char *t_pool;

static int item_cmp(const void *pa, const void *pb)
{
	const struct pp_item *a = pa, *b = pb;
	if (a->first != b->first) return a->first ? -1 : 1;
	if (a->is_dir != b->is_dir) return a->is_dir ? -1 : 1;
	if (a->place != b->place) return a->place < b->place ? -1 : 1;
	int c = a->name == a->off && b->name == b->off ? 0 : pp_name_cmp(t_pool + a->name, t_pool + b->name);
	if (!c) c = pp_name_cmp(t_pool + a->off, t_pool + b->off);
	return c ? c : (int)a->src - (int)b->src;
}

void pp_listing_sort(struct pp_listing *l)
{
	t_pool = l->pool;
	if (l->count) qsort(l->items, l->count, sizeof *l->items, item_cmp);
}

uint32_t pp_item_own_name(const char *pool, const struct pp_item *it, uint32_t *len)
{
	*len = it->stem;
	if (!it->set) return it->off;
	const uint32_t at = it->off + (uint32_t)strlen(pool + it->off) + 1; /* add_dir */
	*len = (uint32_t)strlen(pool + at);
	return at;
}

static int entry_is_dir(DIR *d, const struct dirent *e)
{
	if (e->d_type == DT_DIR) return 1;
	if (e->d_type != DT_UNKNOWN && e->d_type != DT_LNK) return 0;
	struct stat st;
	if (fstatat(dirfd(d), e->d_name, &st, 0) < 0) return 0;
	return S_ISDIR(st.st_mode);
}

static int holds_game(const char *dir, const char *name, const char *const *exts, int depth)
{
	char path[4096];
	struct dirent *e;
	int found = 0;
	if (depth > PP_COUNT_DEPTH_MAX || snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return 0;
	DIR *d = opendir(path);
	while (d && !found && (e = readdir(d))) {
		const int is_dir = entry_is_dir(d, e);
		if (pp_name_visible(e->d_name, is_dir, exts)) found = !is_dir || holds_game(path, e->d_name, exts, depth + 1);
	}
	if (d) closedir(d);
	return found;
}

static int entry_visible(const char *dir, const char *name, int is_dir, const char *const *exts)
{
	return pp_name_visible(name, is_dir, exts) && (!is_dir || !exts || !pp_core_folder(name) || holds_game(dir, name, exts, 1));
}

/* A list as it grows. */
struct growing {
	struct pp_listing l;
	size_t item_cap, pool_cap, pool_used;
	unsigned seen;
	int (*stop)(void); /* or NULL: when it says 1 the rest of the folder is left */
};

/* ---- the disks an .m3u names ---- */

#define PLAYLIST "m3u"
#define PLAYLIST_MAX 16384 /* a longer one is cut there */

static int is_playlist(const char *name)
{
	const char *e = ext_of(name);
	return e && !strcasecmp(e, PLAYLIST);
}

/* The files a folder's playlists name, as they are from that folder. */
struct disks {
	char *text; /* the playlists one after another, each line a string */
	size_t len, cap;
	char **name;
	size_t n, n_cap;
};

static int name_cmp(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }

static int named(const struct disks *k, const char *name) { return k->n && bsearch(&name, k->name, k->n, sizeof *k->name, name_cmp) != NULL; }

static int folder_cmp(const void *key, const void *name)
{
	const char *dir = key, *s = *(char *const *)name;
	const size_t n = strlen(dir);
	const int c = strncasecmp(dir, s, n);
	return c ? c : '/' - (unsigned char)s[n];
}

/* 1 when one of them is in the folder dir. */
static int named_in(const struct disks *k, const char *dir) { return k->n && bsearch(dir, k->name, k->n, sizeof *k->name, folder_cmp) != NULL; }

/* The files that the playlist name, in the folder path (open as in), names. 0, or -1: no memory. */
static int read_playlist(struct disks *k, int in, const char *path, const char *name)
{
	if (k->cap - k->len < PLAYLIST_MAX + 1) {
		char *t = realloc(k->text, k->cap + 4 * PLAYLIST_MAX);
		if (!t) return -1;
		k->text = t;
		k->cap += 4 * PLAYLIST_MAX;
	}
	const int fd = openat(in, name, O_RDONLY | O_CLOEXEC);
	if (fd < 0) return 0;
	char *const b = k->text + k->len;
	ssize_t got;
	size_t n = 0;
	while (n < PLAYLIST_MAX && (got = read(fd, b + n, PLAYLIST_MAX - n)) > 0) n += (size_t)got;
	close(fd);
	b[n] = 0;
	const size_t top = strlen(path);
	size_t kept = 0; /* the names moved together, so that the next playlist has the room */
	for (char *line = b, *next; line < b + n; line = next) {
		size_t len = strcspn(line, "\r\n");
		next = line + len + 1;
		if (line == b && !strncmp(line, "\xef\xbb\xbf", 3)) { line += 3; len -= 3; }
		line[len] = 0;
		line[strcspn(line, "|")] = 0; /* a label for the disk */
		for (char *c = line; (c = strchr(c, '\\')); ) *c = '/';
		if (!strncmp(line, path, top) && line[top] == '/') line += top + 1;
		while (!strncmp(line, "./", 2)) line += 2;
		len = strlen(line);
		while (len && (line[len - 1] == ' ' || line[len - 1] == '\t')) line[--len] = 0;
		if (!len || *line == '#' || *line == '/' || is_playlist(line)) continue;
		memmove(b + kept, line, len + 1);
		kept += len + 1;
	}
	k->len += kept;
	return 0;
}

char *pp_playlist_names(const char *path, size_t *len)
{
	struct disks k = { 0 };
	char dir[4096];
	const char *name = strrchr(path, '/');
	*len = 0;
	if (!name || !is_playlist(name + 1) || snprintf(dir, sizeof dir, "%.*s", (int)(name - path), path) >= (int)sizeof dir) return NULL;
	if (read_playlist(&k, AT_FDCWD, dir, path) == 0) *len = k.len;
	return k.text;
}

/* The names in order, once all are read: the text no longer moves. */
static int sort_names(struct disks *k)
{
	for (size_t at = 0; at < k->len; at += strlen(k->text + at) + 1) {
		if (k->n == k->n_cap) {
			k->n_cap = k->n_cap ? k->n_cap * 2 : 64;
			char **t = realloc(k->name, k->n_cap * sizeof *t);
			if (!t) return -1;
			k->name = t;
		}
		k->name[k->n++] = k->text + at;
	}
	qsort(k->name, k->n, sizeof *k->name, name_cmp);
	return 0;
}

/* 1 when the folder rel (from path) has nothing to show but disks the playlists name. */
static int only_disks(const struct disks *k, const char *path, const char *rel, const char *const *exts, int depth)
{
	char dir[4096], in[1024];
	struct dirent *e;
	int only = 1;
	if (depth > PP_COUNT_DEPTH_MAX || snprintf(dir, sizeof dir, "%s/%s", path, rel) >= (int)sizeof dir) return 0;
	DIR *d = opendir(dir);
	if (!d) return 0;
	while (only && (e = readdir(d))) {
		const int is_dir = entry_is_dir(d, e);
		if (!entry_visible(dir, e->d_name, is_dir, exts)) continue;
		if (snprintf(in, sizeof in, "%s/%s", rel, e->d_name) >= (int)sizeof in) only = 0;
		else only = is_dir ? only_disks(k, path, in, exts, depth + 1) : named(k, in);
	}
	closedir(d);
	return only;
}

/* The items from first on, those of the folder path (open as in), without the disks its playlists name and the folders
 * that hold nothing else. With no memory for it the disks stay in the list. */
static void hide_disks(struct growing *g, size_t first, const char *path, int in, const char *const *exts, void (*pause_check)(void))
{
	struct pp_listing *l = &g->l;
	struct disks k = { 0 };
	int ok = 1;
	for (size_t i = first; ok && i < l->count; i++) {
		const char *name = l->pool + l->items[i].off;
		if (l->items[i].is_dir || !is_playlist(name)) continue;
		if (pause_check) pause_check();
		if (g->stop && g->stop()) break;
		ok = read_playlist(&k, in, path, name) == 0;
	}
	if (ok && k.len && sort_names(&k) == 0) {
		size_t kept = first;
		for (size_t i = first; i < l->count; i++) {
			const char *name = l->pool + l->items[i].off;
			if (l->items[i].is_dir ? named_in(&k, name) && only_disks(&k, path, name, exts, 1) : named(&k, name)) continue;
			l->items[kept++] = l->items[i];
		}
		l->count = kept;
	}
	free(k.name);
	free(k.text);
}

/* One folder more. 0, or -1 with errno set: ENOMEM, or why it cannot be read. */
static int add_dir(struct growing *g, const char *path, int src, const char *const *exts, atomic_uint *progress,
                   void (*pause_check)(void))
{
	struct pp_listing *l = &g->l;
	DIR *d = opendir(path);
	if (!d) return -1;
	struct dirent *e;
	int ports = exts && exts[0] && !strcmp(exts[0], PP_EXT_NO_DIRS);
	int sets = pp_exts_sets(exts) && pp_set_names(), splore = exts_have(exts, PP_EXT_SPLORE);
	const int playlists = exts_have(exts, PLAYLIST);
	const size_t first = l->count;
	size_t lists = 0;
	while ((e = readdir(d))) {
		if ((++g->seen & 0xFF) == 0 && pause_check) pause_check();
		if (g->stop && (g->seen & 0x3F) == 0 && g->stop()) break;
		int is_dir = entry_is_dir(d, e);
		if (is_dir) { /* no extra read: it is in this stream */
			l->src_media[src] |= pp_media_dir_kind(e->d_name);
			if (ports && pp_name_visible(e->d_name, 1, NULL)) l->src_media[src] |= MD_PORT_DIRS; /* a folder other lists show */
		}
		if (!is_dir && (e->d_name[0] | 0x20) == 'g' && !strcasecmp(e->d_name, "gamelist.xml")) l->gamelist |= 1u << src;
		if (!entry_visible(path, e->d_name, is_dir, exts)) continue;
		if (l->count >= MAX_ITEMS) break;
		size_t len = strlen(e->d_name), stem = is_dir ? len : pp_name_shown(e->d_name), named = 0;
		uint32_t place = 0;
		const char *name = sets && !is_dir ? pp_set_name(e->d_name, stem, &named, &place) : NULL;
		if (sets && !is_dir && !name) continue;
		if (l->count == g->item_cap) {
			g->item_cap = g->item_cap ? g->item_cap * 2 : 256;
			void *n = realloc(l->items, g->item_cap * sizeof *l->items);
			if (!n) goto oom;
			l->items = n;
		}
		const size_t need = len + 1 + (name ? named + 1 : 0);
		if (g->pool_used + need > g->pool_cap) {
			if (!g->pool_cap) g->pool_cap = 16384;
			while (g->pool_used + need > g->pool_cap) g->pool_cap *= 2;
			void *n = realloc(l->pool, g->pool_cap);
			if (!n) goto oom;
			l->pool = n;
		}
		memcpy(l->pool + g->pool_used, e->d_name, len + 1);
		struct pp_item *it = &l->items[l->count++];
		it->off = it->name = (uint32_t)g->pool_used;
		it->is_dir = (uint32_t)is_dir;
		it->src = (uint32_t)src & 15u;
		it->first = splore && !is_dir && !strcasecmp(e->d_name, PP_SPLORE_FILE);
		it->stem = (uint32_t)stem & 0x1FFFFFFu;
		it->shown = (uint32_t)stem;
		it->place = place;
		it->set = name != NULL;
		if (name) {
			it->name = (uint32_t)(g->pool_used + len + 1);
			it->shown = (uint32_t)named;
			memcpy(l->pool + it->name, name, named);
			l->pool[it->name + named] = 0;
		}
		g->pool_used += need;
		if (playlists && !is_dir && is_playlist(e->d_name)) lists++;
		if (progress && (l->count & 0xFF) == 0) atomic_store(progress, (unsigned)l->count);
	}
	if (lists && l->count - first > lists) hide_disks(g, first, path, dirfd(d), exts, pause_check);
	closedir(d);
	l->media_dirs |= l->src_media[src];
	return 0;
oom:
	closedir(d);
	errno = ENOMEM;
	return -1;
}

int pp_list_dirs(const char *const *paths, int n, const char *const *exts, struct pp_listing *out,
                 atomic_uint *progress, void (*pause_check)(void))
{
	struct growing g;
	int read = 0, err = ENOENT;
	memset(&g, 0, sizeof g);
	for (int i = 0; i < n && i < PP_LIST_DIRS; i++) {
		if (add_dir(&g, paths[i], i, exts, progress, pause_check) == 0) {
			read++;
			continue;
		}
		if (!read || errno == ENOMEM) err = errno;
		if (errno == ENOMEM) {
			read = 0;
			break;
		}
	}
	if (!read) {
		pp_listing_free(&g.l);
		errno = err;
		return -1;
	}
	pp_listing_sort(&g.l);
	if (progress) atomic_store(progress, (unsigned)g.l.count);
	*out = g.l;
	return 0;
}

int pp_list_dir(const char *path, const char *const *exts, struct pp_listing *out,
                atomic_uint *progress, void (*pause_check)(void))
{
	return pp_list_dirs(&path, 1, exts, out, progress, pause_check);
}

int pp_dir_has_visible(const char *path, const char *const *exts)
{
	DIR *d = opendir(path);
	if (!d) return -1;
	struct dirent *e;
	int found = 0;
	const int sets = pp_exts_sets(exts);
	while (!found && (e = readdir(d))) {
		if (sets && !strncmp(e->d_name, "neogeo.", 7)) continue; /* the BIOS beside no game */
		found = entry_visible(path, e->d_name, entry_is_dir(d, e), exts);
	}
	closedir(d);
	return found;
}

static int count_in(char *path, size_t len, size_t cap, const char *const *exts, int depth, int (*stop)(void),
                    unsigned *games, unsigned *folders);

/* count_in where a playlist may hide files: the folder's list first. */
static int count_listed(char *path, size_t len, size_t cap, const char *const *exts, int depth, int (*stop)(void),
                        unsigned *games, unsigned *folders)
{
	struct growing g;
	int rc = 0;
	memset(&g, 0, sizeof g);
	g.stop = stop;
	if (add_dir(&g, path, 0, exts, NULL, NULL) < 0) {
		pp_listing_free(&g.l);
		return -1;
	}
	(*folders)++;
	for (size_t i = 0; !rc && i < g.l.count; i++) {
		const char *name = g.l.pool + g.l.items[i].off;
		const size_t n = strlen(name);
		if (!g.l.items[i].is_dir) {
			(*games)++;
			continue;
		}
		if (len + 1 + n + 1 > cap) continue;
		path[len] = '/';
		memcpy(path + len + 1, name, n + 1);
		rc = count_in(path, len + 1 + n, cap, exts, depth + 1, stop, games, folders) > 0;
		path[len] = 0;
	}
	pp_listing_free(&g.l);
	return rc || (stop && stop());
}

/* pp_count_games in path[0..len), one buffer for every depth: a folder's name is added after len and
 * cut off again. */
static int count_in(char *path, size_t len, size_t cap, const char *const *exts, int depth, int (*stop)(void),
                    unsigned *games, unsigned *folders)
{
	if (depth > PP_COUNT_DEPTH_MAX) return 0;
	if (exts_have(exts, PLAYLIST)) return count_listed(path, len, cap, exts, depth, stop, games, folders);
	DIR *d = opendir(path);
	if (!d) return -1;
	(*folders)++;
	struct dirent *e;
	const int sets = pp_exts_sets(exts) && pp_set_names();
	unsigned seen = 0;
	int rc = 0;
	while ((e = readdir(d))) {
		if ((++seen & 0x3F) == 0 && stop && stop()) { rc = 1; break; }
		int is_dir = entry_is_dir(d, e);
		if (!pp_name_visible(e->d_name, is_dir, exts)) continue;
		if (!is_dir) {
			size_t shown;
			uint32_t place;
			if (!sets || pp_set_name(e->d_name, pp_name_shown(e->d_name), &shown, &place)) (*games)++;
			continue;
		}
		size_t n = strlen(e->d_name);
		if (len + 1 + n + 1 > cap) continue; /* a path longer than any list opens */
		path[len] = '/';
		memcpy(path + len + 1, e->d_name, n + 1);
		int r = count_in(path, len + 1 + n, cap, exts, depth + 1, stop, games, folders);
		path[len] = 0;
		if (r > 0 || (stop && stop())) { rc = 1; break; }
	}
	closedir(d);
	return rc;
}

int pp_count_games(const char *path, const char *const *exts, int depth, int (*stop)(void),
                   unsigned *games, unsigned *folders)
{
	char buf[4096];
	size_t len = strlen(path);
	if (len >= sizeof buf) { errno = ENAMETOOLONG; return -1; }
	memcpy(buf, path, len + 1);
	return count_in(buf, len, sizeof buf, exts, depth, stop, games, folders);
}

void pp_listing_free(struct pp_listing *l)
{
	free(l->items);
	free(l->pool);
	memset(l, 0, sizeof *l);
}
