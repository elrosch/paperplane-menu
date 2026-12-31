/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: which settings files RetroArch reads, and what its log says about them.
 * Pure: no I/O.
 *
 * RetroArch always starts with --config set to the root's retroarch.cfg. Its --appendconfig
 * list, read after it in order: the settings saved from RetroArch's own menu and the protected
 * settings (both only once a saved file exists), the menu's runtime file, the user's own
 * retroarch-append.cfg. Before them all a Game Boy system's frame, on a device that has one (frontend/a133p/bezels),
 * so that everything saved from RetroArch's menu is read after it. A save of the root's file goes to the saved file (patch in
 * PaperPlane's packages/retroarch/patches). */
#ifndef PP_RA_CONFIG_H
#define PP_RA_CONFIG_H

#include <stddef.h>

/* The '|'-separated list for --appendconfig. runtime_cfg may be NULL. Returns the length, or
 * -1 if it does not fit (out is then empty). */
int pp_ra_append_chain(char *out, size_t len, int saved, const char *saved_cfg, const char *protected_cfg,
                       const char *runtime_cfg, const char *user_append);

/* An on or off setting in the text of a settings file: 1 on, 0 off, -1 not in it. The last line with it counts. */
int pp_ra_cfg_bool(const char *text, const char *key);

/* One line of RetroArch's log: 1 if it is the patch's "PP_CONFIG_SAVED <path>" for this path. */
int pp_ra_saved_line(const char *line, const char *path);

#endif
