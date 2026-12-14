/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _LINUX_VFS_PROVIDER_H
#define _LINUX_VFS_PROVIDER_H

/* See fs/vfs_provider.c. */
#ifdef CONFIG_VFS_PROVIDER_SELECT
void vfs_provider_prepare(const char *key_type);

/* Implemented by each built-in driver; registers its key type. */
int nomount_activate(void);
int hybridmount_activate(void);
#else
static inline void vfs_provider_prepare(const char *key_type) { }
#endif

#endif /* _LINUX_VFS_PROVIDER_H */
