/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
/*
 * The arhbp driver's interface to user space: /dev/arhbp.
 *
 * This header is the only thing the driver and user space share. The driver
 * includes it, and so does libarhbp (lib/arhbp.h), so both sides always agree
 * on the ioctl numbers. It may only use types from <linux/types.h> (__u32,
 * __u64, ...), which exist in the kernel and in user space alike.
 *
 *   write()  every write is printed as one kernel log message; at most
 *            ARHBP_MAX_WRITE bytes are taken, and write() returns how many
 *   ioctl()  ARHBP_IOC_SET_LEVEL: the level of the messages that follow
 */
#ifndef ARHBP_IOCTL_H
#define ARHBP_IOCTL_H

#include <linux/ioctl.h>
#include <linux/types.h>

#define ARHBP_DEVICE "/dev/arhbp"
#define ARHBP_MAX_WRITE 256

/* Levels: pr_info(), pr_warn(), pr_err(), pr_debug() in the driver */
#define ARHBP_LEVEL_INFO 0
#define ARHBP_LEVEL_WARN 1
#define ARHBP_LEVEL_ERR 2
#define ARHBP_LEVEL_DEBUG 3

/*
 * _IOW(type, nr, argtype)
 *      _IOW means user space writes, and the kernel driver reads
 *      other options are _IO (no argument), _IOR, _IOWR
 *
 *      type: one byte that tells this driver's ioctls apart from other drivers'
 *      (see the kernel's Documentation/userspace-api/ioctl/ioctl-number.rst)
 *
 *      nr: the number for this ioctl (1, 2, 3...)
 *
 *      argtype: the argument to ioctl is a pointer to this type
 */
#define ARHBP_IOC_MAGIC 0xB7
#define ARHBP_IOC_SET_LEVEL _IOW(ARHBP_IOC_MAGIC, 0x01, __u32)

#endif /* ARHBP_IOCTL_H */
