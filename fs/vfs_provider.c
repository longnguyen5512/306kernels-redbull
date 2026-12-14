// SPDX-License-Identifier: GPL-2.0-only
/*
 * Per-boot selection between the built-in VFS path redirection drivers.
 *
 * NoMount and Hybrid Mount VFS must not run side by side: both hijack inode
 * operations, and the Hybrid Mount userspace refuses to start when it can see
 * NoMount. So neither registers its key type at boot. The first root add_key()
 * naming one of them registers it, and only if the matching KernelSU module is
 * installed. That choice holds until reboot. With neither module installed both
 * stay unregistered, and add_key() fails with -ENODEV exactly as it does on a
 * kernel without them.
 *
 * Deciding on first use, rather than at a fixed boot stage, also covers a fresh
 * install, where the module's customize.sh probes the driver before reboot.
 */

#define pr_fmt(fmt) "vfs_provider: " fmt

#include <linux/capability.h>
#include <linux/kernel.h>
#include <linux/mutex.h>
#include <linux/namei.h>
#include <linux/path.h>
#include <linux/string.h>
#include <linux/user_namespace.h>
#include <linux/vfs_provider.h>

struct vfs_provider {
	const char *key_type;
	const char *module_id;
	int (*activate)(void);
};

static const struct vfs_provider vfs_providers[] = {
#if IS_BUILTIN(CONFIG_NOMOUNT)
	{ "nomount", "nomount", nomount_activate },
#endif
#if IS_BUILTIN(CONFIG_HYBRIDMOUNT)
	{ "hybridmount", "hybrid_mount", hybridmount_activate },
#endif
};

static DEFINE_MUTEX(vfs_provider_lock);
static const struct vfs_provider *vfs_provider_active;

static bool vfs_adb_exists(const char *dir, const char *id, const char *file)
{
	char name[128];
	struct path path;

	snprintf(name, sizeof(name), "/data/adb/%s/%s%s", dir, id, file);
	if (kern_path(name, LOOKUP_FOLLOW, &path))
		return false;
	path_put(&path);
	return true;
}

static bool vfs_module_installed(const char *id)
{
	/* A pending install or update: ksud runs customize.sh from here. */
	if (vfs_adb_exists("modules_update", id, ""))
		return true;

	return vfs_adb_exists("modules", id, "/module.prop") &&
	       !vfs_adb_exists("modules", id, "/disable") &&
	       !vfs_adb_exists("modules", id, "/remove");
}

/* ksud allows a single metamodule and links it at /data/adb/metamodule. */
static bool vfs_is_linked_metamodule(const char *id)
{
	char name[128];
	struct path link, dir;
	bool same = false;

	if (kern_path("/data/adb/metamodule", LOOKUP_FOLLOW, &link))
		return false;

	snprintf(name, sizeof(name), "/data/adb/modules/%s", id);
	if (!kern_path(name, LOOKUP_FOLLOW, &dir)) {
		same = link.dentry == dir.dentry;
		path_put(&dir);
	}
	path_put(&link);
	return same;
}

static bool vfs_provider_wanted(const struct vfs_provider *provider)
{
	int i;

	if (!vfs_module_installed(provider->module_id))
		return false;

	/* Should both ever be present, only the linked metamodule counts. */
	for (i = 0; i < ARRAY_SIZE(vfs_providers); i++) {
		if (&vfs_providers[i] != provider &&
		    vfs_module_installed(vfs_providers[i].module_id))
			return vfs_is_linked_metamodule(provider->module_id);
	}
	return true;
}

/*
 * Called by add_key() before it looks up @key_type.
 *
 * noinline keeps the symbol in kallsyms under LTO: redbull_duck_hide.kpm looks
 * it up to tell that this kernel needs no fallback driver.
 */
noinline void vfs_provider_prepare(const char *key_type)
{
	const struct vfs_provider *provider = NULL;
	int i, err;

	for (i = 0; i < ARRAY_SIZE(vfs_providers); i++) {
		if (!strcmp(key_type, vfs_providers[i].key_type)) {
			provider = &vfs_providers[i];
			break;
		}
	}
	if (!provider || READ_ONCE(vfs_provider_active))
		return;

	/* Unprivileged probes must neither select a driver nor leave audit logs. */
	if (!ns_capable_noaudit(&init_user_ns, CAP_SYS_ADMIN))
		return;

	mutex_lock(&vfs_provider_lock);
	if (!vfs_provider_active && vfs_provider_wanted(provider)) {
		err = provider->activate();
		if (err) {
			pr_err("failed to activate %s: %d\n",
			       provider->key_type, err);
		} else {
			WRITE_ONCE(vfs_provider_active, provider);
			pr_info("%s selected until reboot\n", provider->key_type);
		}
	}
	mutex_unlock(&vfs_provider_lock);
}
