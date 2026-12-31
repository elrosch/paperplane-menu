/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Unit tests: stand-in files for the tests (unit.h). */
#include "media_index.h"
#include "settings.h"
#include "unit.h"

char g_dir[256];

void put(const char *rel, const char *text, size_t len)
{
	char path[512];
	snprintf(path, sizeof path, "%s/%s", g_dir, rel);
	for (char *p = path + strlen(g_dir) + 1; *p; p++) {
		if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
	}
	FILE *f = fopen(path, "wb");
	if (!f) { perror(path); exit(2); }
	fwrite(text, 1, len, f);
	fclose(f);
}
void puts_(const char *rel, const char *text) { put(rel, text, strlen(text)); }

void be32(const char *rel, uint32_t v)
{
	char b[4] = { (char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v };
	put(rel, b, 4);
}

const char *media_rel(const struct pp_media_index *ix, uint32_t file)
{
	static char path[1024];
	const size_t n = strlen(g_dir);
	const char *sys;
	pp_media_index_path(ix, file, path, sizeof path);
	return !strncmp(path, g_dir, n) && !strncmp(path + n, "/Roms/", 6) && (sys = strchr(path + n + 6, '/')) ? sys + 1 : path;
}

void parse(struct pp_settings *s, const char *text) { pp_settings_parse(s, text, strlen(text)); }
