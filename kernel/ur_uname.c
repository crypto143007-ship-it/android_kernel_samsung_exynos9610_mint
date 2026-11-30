// SPDX-License-Identifier: GPL-2.0
/*
 * Ultimate Kernel: report "4.19" in uname() to Android's BPF network stack only.
 *
 * Android 15+ netd refuses to run on kernels older than 4.19, and netbpfload
 * picks which BPF programs to load from the same version. This kernel carries
 * the 4.19-level cgroup BPF features those programs need (multi-prog, query,
 * sock_addr hooks, recvmsg hooks, skb_load_bytes_relative), so for the
 * processes listed below the release string "4.14.x" is shown as "4.19.x".
 * Every other process sees the real version.
 *
 * Runtime control (comma-separated process names, empty = off):
 *   /sys/module/ur_uname/parameters/comms
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/sched.h>
#include <linux/string.h>
#include <linux/utsname.h>

static char comms[128] = "netd,netbpfload";
module_param_string(comms, comms, sizeof(comms), 0644);
MODULE_PARM_DESC(comms, "processes that see the kernel as 4.19");

static bool ur_uname_match(void)
{
	char name[TASK_COMM_LEN];
	const char *p = comms;
	size_t n;

	/* match the process (thread group leader), not a renamed worker thread */
	get_task_comm(name, current->group_leader);
	n = strlen(name);
	while (*p) {
		const char *e = strchrnul(p, ',');

		if ((size_t)(e - p) == n && !strncmp(p, name, n))
			return true;
		p = *e ? e + 1 : e;
	}
	return false;
}

void ur_uname_fixup(char *release)
{
	if (!strncmp(release, "4.14.", 5) && ur_uname_match())
		release[3] = '9';	/* "4.14.x" -> "4.19.x", same length */
}
