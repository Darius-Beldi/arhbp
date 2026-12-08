// SPDX-License-Identifier: GPL-2.0
/*
 * arhbp: an example character device, /dev/arhbp.
 *
 *   write()  prints what was written to the kernel log (see it with dmesg)
 *   ioctl()  ARHBP_IOC_SET_LEVEL picks the function that prints it:
 *            pr_info(), pr_warn(), pr_err() or pr_debug()
 *
 * The interface is in uapi/arhbp_ioctl.h. Replace all of this with your own
 * driver.
 */

/* Start every message with the module's name: "arhbp: ..." */
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#include "arhbp_ioctl.h"

/*
 * ---- The device number: a workaround for OrbStack ----
 *
 * OrbStack machines may only open a fixed list of device numbers. Opening
 * any other device fails with EPERM, even for root. The whole of major 180
 * (USB) is on the list, and the USB core only uses its minors 0-255, so this
 * driver takes the fixed number 180:256, just above them.
 *
 * Generally on Linux, a driver should not pick a device number by hand.
 * Instead, it should ask the kernel for a free one:
 *
 *   - alloc_chrdev_region(&devt, 0, 1, "arhbp") instead of
 *     register_chrdev_region().
 *
 * This doesn't work for OrbStack: the number the kernel picks is not on the
 * list.
 */
#define ARHBP_DEVT MKDEV(180, 256)

/* Everything the driver knows about its device */
struct arhbp_dev {
	struct cdev cdev;
	struct mutex lock; /* protects level */
	u32 level; /* ARHBP_LEVEL_* */
};

/* Global device */
static struct arhbp_dev arhbp = {
	.level = ARHBP_LEVEL_INFO,
};

/*
 * open(): the inode of /dev/arhbp points at our struct cdev. container_of()
 * goes from that member back to the structure around it. Keep it in
 * file->private_data, where the other calls find it.
 */
static int arhbp_open(struct inode *inode, struct file *file)
{
	struct cdev *cdev = inode->i_cdev;

	/*
	 * We know that this cdev is embedded in a arhbp_dev, so we can use
	 * container_of()
	 */
	struct arhbp_dev *kd = container_of(cdev, struct arhbp_dev, cdev);

	/* Set this structure as the private data of the file */
	file->private_data = kd;
	return 0;
}

static ssize_t arhbp_write(struct file *file, const char __user *ubuf,
			  size_t count, loff_t *ppos)
{
	struct arhbp_dev *dev = file->private_data;
	size_t len = min_t(size_t, count, ARHBP_MAX_WRITE);
	char *buf;
	u32 level;

	if (len == 0)
		return 0;

	/* Copy from user space into a new kernel buffer, plus a final '\0'. */
	buf = kmalloc(len + 1, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	if (copy_from_user(buf, ubuf, len)) {
		kfree(buf);
		return -EFAULT;
	}
	buf[len] = '\0';

	/* The message gets its own '\n' below. */
	if (buf[len - 1] == '\n')
		buf[len - 1] = '\0';

	mutex_lock(&dev->lock);
	level = dev->level;
	mutex_unlock(&dev->lock);

	switch (level) {
	case ARHBP_LEVEL_WARN:
		pr_warn("%s\n", buf);
		break;
	case ARHBP_LEVEL_ERR:
		pr_err("%s\n", buf);
		break;
	case ARHBP_LEVEL_DEBUG:
		pr_debug("%s\n", buf);
		break;
	default:
		pr_info("%s\n", buf);
		break;
	}

	kfree(buf);
	return len;
}

static long arhbp_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct arhbp_dev *dev = file->private_data;
	u32 __user *udata = (u32 __user *)arg;
	u32 level;

	switch (cmd) {
	case ARHBP_IOC_SET_LEVEL:
		if (copy_from_user(&level, udata, sizeof level))
			return -EFAULT;
		if (level > ARHBP_LEVEL_DEBUG)
			return -EINVAL;
		mutex_lock(&dev->lock);
		dev->level = level;
		mutex_unlock(&dev->lock);
		return 0;
	default:
		/* Not an ioctl we understand: the standard answer is ENOTTY. */
		return -ENOTTY;
	}
}

static const struct file_operations arhbp_fops = {
	.owner = THIS_MODULE,
	.open = arhbp_open,
	.write = arhbp_write,
	.unlocked_ioctl = arhbp_ioctl,
	/* 32-bit programs on a 64-bit kernel: same ioctls, pointer converted */
	.compat_ioctl = compat_ptr_ioctl,
};

/*
 * Mode of the device under /dev. Returning NULL keeps the device's own name
 * (/dev/arhbp); a different name would be returned as a kmalloc()ed string.
 */
static char *arhbp_devnode(const struct device *dev, umode_t *mode)
{
	if (mode)
		*mode = 0666;

	return NULL;
}

/* /sys/class/arhbp/ */
static const struct class arhbp_class = {
	.name = "arhbp",
	.devnode = arhbp_devnode,
};

static int __init arhbp_init(void)
{
	struct device *d;
	int ret;

	/* Before cdev_add(): from then on, open() and ioctl() may use it. */
	mutex_init(&arhbp.lock);

	/* 1. Reserve the device number. */
	ret = register_chrdev_region(ARHBP_DEVT, 1, "arhbp");
	if (ret) {
		pr_err("cannot get %d:%d: %d\n", MAJOR(ARHBP_DEVT),
		       MINOR(ARHBP_DEVT), ret);
		goto err_mutex;
	}

	/* 2. Connect the number to our file operations. */
	cdev_init(&arhbp.cdev, &arhbp_fops);
	arhbp.cdev.owner = THIS_MODULE;
	ret = cdev_add(&arhbp.cdev, ARHBP_DEVT, 1);
	if (ret)
		goto err_region;

	/* 3. Create the device of our class */
	ret = class_register(&arhbp_class);
	if (ret)
		goto err_cdev;
	d = device_create(&arhbp_class, NULL, ARHBP_DEVT, NULL, "arhbp");
	if (IS_ERR(d)) {
		ret = PTR_ERR(d);
		goto err_class;
	}

	pr_info("loaded, %d:%d\n", MAJOR(ARHBP_DEVT), MINOR(ARHBP_DEVT));
	return 0;

	/* Undo what succeeded, in reverse order. */
err_class:
	class_unregister(&arhbp_class);
err_cdev:
	cdev_del(&arhbp.cdev);
err_region:
	unregister_chrdev_region(ARHBP_DEVT, 1);
err_mutex:
	mutex_destroy(&arhbp.lock);
	return ret;
}

static void __exit arhbp_exit(void)
{
	device_destroy(&arhbp_class, ARHBP_DEVT);
	class_unregister(&arhbp_class);
	cdev_del(&arhbp.cdev);
	unregister_chrdev_region(ARHBP_DEVT, 1);
	/* No one can reach the device any more: the lock is unused. */
	mutex_destroy(&arhbp.lock);
	pr_info("unloaded\n");
}

module_init(arhbp_init);
module_exit(arhbp_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("OS Lab");
MODULE_DESCRIPTION("Example character device: writes go to the kernel log");
