/* SPDX-License-Identifier: GPL-3.0-or-later */
/* PaperPlane menu: the A133P's own code (kernel_a133p_mainline.h): the CPU's clock and night mode's
 * colours. The rest of what it does is the
 * H700's (kernel_h700_mainline.c). */
#include "kernel_a133p_mainline.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "chip.h"
#include "platform.h"
#include "pp.h"

static int cpufreq_write(const char *name, const char *text)
{
	char path[300];
	snprintf(path, sizeof path, "%s/" PP_A133P_CPUFREQ "/%s", pp_env("PP_SYSFS", "/sys"), name);
	const int fd = open(path, O_WRONLY | O_CLOEXEC);
	const int rc = fd < 0 || write(fd, text, strlen(text)) < 0 ? -errno : 0;
	if (fd >= 0) close(fd);
	return rc;
}

void pp_a133p_performance_on(void)
{
	static int done; /* at the menu's start and at each launch: once is enough */
	char khz[16];
	if (done) return;
	done = 1;
	snprintf(khz, sizeof khz, "%d\n", PP_A133P_CPU_MIN_KHZ);
	const int min = cpufreq_write("scaling_min_freq", khz), gov = cpufreq_write("scaling_governor", "schedutil\n");
	pp_log_event("cpu_clock", "governor=schedutil rc=%d min_khz=%d rc=%d", gov, PP_A133P_CPU_MIN_KHZ, min);
}

void pp_a133p_cpu_game_top(int on)
{
	static int held;
	if (!on == !held) return;
	const int rc = cpufreq_write("scaling_governor", on ? "performance\n" : "schedutil\n");
	held = on && !rc;
	pp_log_event("cpu_game_top", "on=%d rc=%d", on, rc);
}

void pp_a133p_night_gains(int warmth, int gain[3])
{
	/* Light 1 - 0.045 w for green, 1 - 0.088 w for blue; the values sent are its 1/2.2nd power, in 1/256. */
	static const short green[] = { 256, 251, 245, 240, 234, 228, 222, 216, 209, 202, 195 };
	static const short blue[] = { 256, 246, 234, 223, 210, 197, 182, 166, 147, 125, 98 };
	if (warmth < 0) warmth = 0;
	if (warmth > 10) warmth = 10;
	gain[0] = 256;
	gain[1] = green[warmth];
	gain[2] = blue[warmth];
}

int pp_a133p_dim(int level)
{
	static const short dim[] = { 64, 100, 160 };
	return level < 1 ? dim[0] : level <= 3 ? dim[level - 1] : 256;
}

/* Both are kept: a change of one is written with the other's last. The keys' thread and the menu's come here. */
static void gains_set(int warmth, int level)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	static int warm, light = 10, was[3] = { -1, -1, -1 };
	int gain[3], rc = 0;
	char text[32];
	pthread_mutex_lock(&lock);
	if (warmth >= 0) warm = warmth;
	if (level >= 0) light = level;
	pp_a133p_night_gains(warm, gain);
	for (int i = 0; i < 3; i++) gain[i] = gain[i] * pp_a133p_dim(light) / 256;
	if (memcmp(gain, was, sizeof gain)) {
		const int n = snprintf(text, sizeof text, "%d %d %d\n", gain[0], gain[1], gain[2]);
#ifndef PP_HOST
		const int fd = open(PP_A133P_GAMMA_GAIN, O_WRONLY | O_CLOEXEC);
		if (fd < 0 || write(fd, text, (size_t)n) != n) rc = -errno;
		if (fd >= 0) close(fd);
#endif
		if (!rc) memcpy(was, gain, sizeof gain);
		pp_log_event("gains", "warmth=%d level=%d gains='%.*s' rc=%d", warm, light, n - 1, text, rc);
	}
	pthread_mutex_unlock(&lock);
}

void pp_a133p_night_set(int warmth) { gains_set(warmth < 0 ? 0 : warmth, -1); }
void pp_a133p_light_set(int level) { gains_set(-1, level < 0 ? 0 : level); }
