/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: which game in a folder has box art, a clip, a label scan or a screenshot. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "media_index.h"
#include "port_art.h"

#define MAX_MEDIA 200000u
#define MORE_RANK 1024 /* past every place's rank in one table */

struct cand {
	const char *base; /* the game's name, in the pool: set once the pool no longer moves */
	uint32_t name;    /* the file's, offset in the pool */
	uint32_t base_len;
	int rank;         /* lower wins */
	unsigned src;     /* the listing's folder it is for */
};

struct buf {
	char *p;
	size_t used, cap;
};

/* a/c, or a alone when c is NULL. */
static long buf_add(struct buf *b, const char *a, const char *c)
{
	size_t la = strlen(a), lc = c ? strlen(c) : 0, need = la + (c ? 1 + lc : 0) + 1;
	if (b->used + need > b->cap) {
		size_t cap = b->cap ? b->cap : 4096;
		while (b->used + need > cap) cap *= 2;
		char *n = realloc(b->p, cap);
		if (!n) return -1;
		b->p = n;
		b->cap = cap;
	}
	long at = (long)b->used;
	memcpy(b->p + b->used, a, la);
	if (c) {
		b->p[b->used + la] = '/';
		memcpy(b->p + b->used + la + 1, c, lc + 1);
	} else {
		b->p[b->used + la] = 0;
	}
	b->used += need;
	return at;
}

/* Case-insensitive, then rank: equal names sort together, the winner first. */
static int key_cmp(const char *a, size_t la, const char *b, size_t lb)
{
	size_t n = la < lb ? la : lb;
	int r = strncasecmp(a, b, n);
	if (r) return r;
	return la < lb ? -1 : la > lb ? 1 : 0;
}

static int cand_cmp(const void *pa, const void *pb)
{
	const struct cand *a = pa, *b = pb;
	int r = key_cmp(a->base, a->base_len, b->base, b->base_len);
	if (!r) r = (int)a->src - (int)b->src;
	return r ? r : a->rank - b->rank;
}

struct list {
	struct cand *c;
	size_t n, cap;
};

static int add_cand(struct list *l, struct cand c)
{
	if (l->n == l->cap) {
		size_t cap = l->cap ? l->cap * 2 : 256;
		struct cand *n = realloc(l->c, cap * sizeof *n);
		if (!n) return -1;
		l->c = n;
		l->cap = cap;
	}
	l->c[l->n++] = c;
	return 0;
}

static int find_cmp(const struct cand *c, const char *key, size_t len, unsigned src)
{
	const int r = key_cmp(c->base, c->base_len, key, len);
	return r ? r : (int)c->src - (int)src;
}

/* The lowest-ranked candidate of that folder whose name is key, or NULL. */
static const struct cand *find(const struct list *l, const char *key, size_t len, unsigned src)
{
	size_t lo = 0, hi = l->n;
	while (lo < hi) {
		size_t mid = (lo + hi) / 2;
		if (find_cmp(&l->c[mid], key, len, src) < 0) lo = mid + 1;
		else hi = mid;
	}
	if (lo < l->n && !find_cmp(&l->c[lo], key, len, src)) return &l->c[lo];
	return NULL;
}

struct build {
	struct buf pool;
	struct pp_media_index *ix;
	struct list lists[PM_KINDS];
	size_t files;
};

/* The folder dir, or name in dir: the names added to the pool from now on are of files in it. Its path's offset, or -1. */
static long add_folder(struct build *b, const char *dir, const char *name)
{
	uint32_t *f = realloc(b->ix->folders, (b->ix->n_folders + 1) * sizeof *f);
	if (!f) return -1;
	b->ix->folders = f;
	const long at = buf_add(&b->pool, dir, name);
	if (at >= 0) f[b->ix->n_folders++] = (uint32_t)at;
	return at;
}

/* The files in m's media folder p, for each place it is (p is the first), are candidates. 0, or -1: no memory. */
static int read_folder(struct build *b, const struct pp_media_more *m, const struct pp_media_place *p, int rank)
{
	char in[4096];
	if (snprintf(in, sizeof in, "%s%s%s", p->folder, m->sub[0] ? "/" : "", m->sub) >= (int)sizeof in) return 0;
	const long path = add_folder(b, m->dir, in);
	if (path < 0) return -1;
	DIR *d = opendir(b->pool.p + path);
	struct dirent *e;
	int rc = 0;
	while (d && !rc && b->files < MAX_MEDIA && (e = readdir(d))) {
		long name = -1;
		if (e->d_type == DT_DIR) continue;
		for (const struct pp_media_place *q = p; !rc && q->dir == p->dir; q++) {
			int ext;
			const size_t n = pp_media_stem(q, e->d_name, &ext);
			if (!n) continue;
			if (name < 0) name = buf_add(&b->pool, e->d_name, NULL);
			const struct cand c = { NULL, (uint32_t)name, (uint32_t)n, rank + (int)(q - m->places) * 4 + ext, (unsigned)m->src };
			rc = name < 0 ? -1 : add_cand(&b->lists[q->kind], c);
		}
		b->files += name >= 0;
	}
	if (d) closedir(d);
	return rc;
}

static int read_folders(struct build *b, const struct pp_media_more *m, int rank)
{
	unsigned last = 0;
	for (const struct pp_media_place *p = m->places; p->folder; last = p->dir, p++)
		if (p->dir != last && p->dir & m->dirs && read_folder(b, m, p, rank) < 0) return -1;
	return 0;
}

/* port_art.h's pictures, into the pool and the art column. */
static int port_found(void *ctx, size_t item, const char *rel)
{
	struct build *b = ctx;
	long at = buf_add(&b->pool, rel, NULL);
	if (at < 0) return -1;
	b->ix->art[item] = (uint32_t)at + 1;
	b->ix->n_art++;
	return 0;
}

/* Each kind's column and count. */
struct column { uint32_t **file; unsigned *n; };

static void columns(struct pp_media_index *ix, struct column c[PM_KINDS])
{
	c[PM_BOX] = (struct column){ &ix->art, &ix->n_art };
	c[PM_BOX3D] = (struct column){ &ix->box3d, &ix->n_box3d };
	c[PM_SHOT] = (struct column){ &ix->shot, &ix->n_shot };
	c[PM_TITLE] = (struct column){ &ix->title, &ix->n_title };
	c[PM_LOGO] = (struct column){ &ix->logo, &ix->n_logo };
	c[PM_LABEL] = (struct column){ &ix->label, &ix->n_label };
	c[PM_VIDEO] = (struct column){ &ix->video, &ix->n_video };
}

int pp_media_index_build(const char *const *dirs, int n, const struct pp_media_more *more, int n_more, const struct pp_listing *l,
                         struct pp_media_index *out)
{
	struct build b = { .ix = out };
	struct column col[PM_KINDS];
	int rc = 0;
	memset(out, 0, sizeof *out);
	out->count = l->count;
	columns(out, col);
	for (int k = 0; k < PM_KINDS; k++)
		if (!(*col[k].file = calloc(l->count ? l->count : 1, sizeof **col[k].file))) rc = -1;

	for (int src = 0; !rc && src < n; src++)
		rc = read_folders(&b, &(struct pp_media_more){ pp_media_places, l->src_media[src], src, dirs[src], "" }, 0);
	for (int i = 0; !rc && i < n_more; i++) rc = read_folders(&b, &more[i], (i + 1) * MORE_RANK);

	for (int k = 0; !rc && k < PM_KINDS; k++) {
		struct list *of = &b.lists[k];
		if (!of->n) continue;
		for (size_t i = 0; i < of->n; i++) of->c[i].base = b.pool.p + of->c[i].name;
		qsort(of->c, of->n, sizeof *of->c, cand_cmp);
		for (size_t i = 0; i < l->count; i++) {
			const struct pp_item *it = &l->items[i];
			const struct cand *c = it->is_dir ? NULL : find(of, l->pool + it->off, it->stem, it->src);
			if (!c) continue;
			(*col[k].file)[i] = c->name + 1;
			++*col[k].n;
		}
	}
	for (int k = 0; k < PM_KINDS; k++) free(b.lists[k].c);
	/* Ports: the scripts without a picture of the user's get their port's own (port_art.h). The pool may move again. */
	if (!rc && l->media_dirs & MD_PORT_DIRS &&
	    (add_folder(&b, dirs[0], NULL) < 0 || pp_port_art_find(dirs[0], l, out->art, port_found, &b) < 0))
		rc = -1;
	out->pool = b.pool.p;
	if (rc) pp_media_index_free(out);
	return rc;
}

void pp_media_index_free(struct pp_media_index *ix)
{
	struct column col[PM_KINDS];
	columns(ix, col);
	for (int k = 0; k < PM_KINDS; k++) free(*col[k].file);
	free(ix->folders);
	free(ix->pool);
	memset(ix, 0, sizeof *ix);
}

void pp_media_index_path(const struct pp_media_index *ix, uint32_t file, char *out, size_t len)
{
	out[0] = 0;
	if (!file) return;
	size_t f = ix->n_folders - 1;
	while (ix->folders[f] >= file) f--;
	int n = snprintf(out, len, "%s/%s", ix->pool + ix->folders[f], ix->pool + file - 1);
	if (n < 0 || (size_t)n >= len) out[0] = 0;
}
