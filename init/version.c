/*
 *  linux/init/version.c
 *
 *  Copyright (C) 1992  Theodore Ts'o
 *
 *  May be freely distributed as part of Linux.
 */

#include <generated/compile.h>
#include <linux/build-salt.h>
#include <linux/export.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/uts.h>
#include <linux/utsname.h>
#include <generated/utsrelease.h>
#include <linux/version.h>
#include <linux/proc_ns.h>

#ifndef CONFIG_KALLSYMS
#define version(a) Version_ ## a
#define version_string(a) version(a)

extern int version_string(LINUX_VERSION_CODE);
int version_string(LINUX_VERSION_CODE);
#endif

struct uts_namespace init_uts_ns = {
	.kref = KREF_INIT(2),
	.name = {
		.sysname	= UTS_SYSNAME,
		.nodename	= UTS_NODENAME,
		.release	= UTS_RELEASE,
		.version	= UTS_VERSION,
		.machine	= UTS_MACHINE,
		.domainname	= UTS_DOMAINNAME,
	},
	.user_ns = &init_user_ns,
	.ns.inum = PROC_UTS_INIT_INO,
#ifdef CONFIG_UTS_NS
	.ns.ops = &utsns_operations,
#endif
};
EXPORT_SYMBOL_GPL(init_uts_ns);

/* FIXED STRINGS! Don't touch! */
const char linux_banner[] =
	"Linux version " UTS_RELEASE " (" LINUX_COMPILE_BY "@"
	LINUX_COMPILE_HOST ") (" LINUX_COMPILER ") " UTS_VERSION "\n";
EXPORT_SYMBOL_GPL(linux_banner);

const char *linux_banner_ptr = linux_banner;
EXPORT_SYMBOL_GPL(linux_banner_ptr);

const char linux_proc_banner[] =
	"%s version %s"
	" (" LINUX_COMPILE_BY "@" LINUX_COMPILE_HOST ")"
	" (" LINUX_COMPILER ") %s\n";

BUILD_SALT;

/*
 * scripts/setlocalversion tags a working tree with uncommitted changes as
 * "-redbullNEXT" (originally "-dirty"). Hiding that suffix from uname() only
 * for uid >= 10000, as redbull_duck_hide.kpm's after_uname hook does, leaves
 * a gap: zygote calls uname() to seed System.getProperty("os.version") while
 * it is still uid 0, before it specializes into any app's uid, so that cached
 * value is never covered by a ">= 10000" check. Every forked app process then
 * disagrees with itself: the Java-level os.version (zygote's pre-fork read,
 * suffixed) versus a live uname() syscall (app uid, stripped by the KPM) -
 * exactly the signal a "kernel identity changed after boot" detector looks
 * for. The only way to close that gap is to never let the suffix exist for
 * ANY caller, from the first userspace process onward, which this does by
 * rewriting the one shared struct new_utsname before any process can read it.
 * This also fixes /proc/sys/kernel/osrelease for free, since it reads the
 * same struct. linux_banner above is intentionally untouched: it is a
 * separate compile-time string burned into dmesg's boot banner, still useful
 * for identifying the exact build from a root shell.
 */
static int __init strip_local_dirty_suffix(void)
{
	static const char * const suffixes[] = { "-redbullNEXT", "-dirty" };
	char *release = init_uts_ns.name.release;
	int i;

	for (i = 0; i < ARRAY_SIZE(suffixes); i++) {
		char *p = strstr(release, suffixes[i]);

		if (p) {
			*p = '\0';
			break;
		}
	}
	return 0;
}
core_initcall(strip_local_dirty_suffix);
