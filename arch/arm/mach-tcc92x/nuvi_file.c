/* *arch/asm/mach-tcc92x/nuvi_file.c
 *
 * Author:   Zhikai Cheng
 * Company: Garmin International, Inc
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 *
 *  Copyright 2008 by Garmin Ltd. or its subsidiaries
 *
 */

#include <linux/file.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/syscalls.h>
#include <mach/nuvi_file.h>
#include <asm/uaccess.h>

/**
 * @file_name - name of the file to open for reading
 * @buf - destination buffer for data read from file
 * @count - number of bytes to copy into buffer
 * @ppos - offset into NOR at which to begin reading
 *
 */
ssize_t read_nuvi_file(const char *file_name,
			char *buf,
			size_t count,
			loff_t *ppos)
{
	struct file *filp = 0;
	int fd = 0;
	int nread;
	loff_t size;
	mm_segment_t old_fs = get_fs();

	if (!count)
		return 0;

	if (!file_name || !buf) {
		printk(KERN_ERR " Invalid parameters \n");
		return -EINVAL;
	}

	set_fs(get_ds());

	fd = sys_open(file_name, O_RDONLY, 0);
	if (fd > 0) {

		filp = fget(fd);
		if (filp) {
			size = i_size_read(
			filp->f_path.dentry->d_inode->i_mapping->host);
			if (*ppos >= size) {
				fput(filp);
				sys_close(fd);
				set_fs(old_fs);
				return -EINVAL;
			}
			if (*ppos + count > size)
				count = size - *ppos;

			nread = vfs_read(filp, (char __user *)buf, count, ppos);

			if (nread < 0)
				printk(KERN_ERR "error in file read: %d\n",
						(int) nread);
			else if (nread < count) {
				printk(KERN_ERR "partial file read: %d/%u\n",
					(int) nread, count);
			}
			fput(filp);
		} else {
			printk(KERN_ERR "unable to open block device file (filp): %s\n",
				 file_name);
			sys_close(fd);
			set_fs(old_fs);
			return -EBADF;
		}
		sys_close(fd);
	} else {
		printk(KERN_ERR "unable to open block device file (fd) : %s\n",
				 file_name);
		set_fs(old_fs);
		return -EBADF;
	}

	set_fs(old_fs);

	return nread;
}
EXPORT_SYMBOL(read_nuvi_file);

/**
 * write_nuvi_nor_flash - Write to flash
 * @file_name - file to open for writing
 * @buf - buffer containing to be written
 * @count - number of bytes to write from buffer
 * @ppos - offset into flash at which to write
 * Return - number of bytes written
 *
 */
ssize_t write_nuvi_file(const char *file_name,
			const char *buf,
			size_t count,
			loff_t *ppos)
{
	int fd = 0;
	ssize_t nwritten = 0;
	loff_t size;
	mm_segment_t old_fs = get_fs();

	struct file *filp;

	if (!count)
		return 0;

	if (!file_name || !buf) {
		printk(KERN_ERR " Invalid parameters \n");
		return -EINVAL;
	}

	set_fs(get_ds());

	fd = sys_open(file_name, O_WRONLY, 0);
	if (fd > 0) {
		filp = fget(fd);
		if (filp) {
			size = i_size_read(
			filp->f_path.dentry->d_inode->i_mapping->host);
			if (*ppos >= size) {
				fput(filp);
				sys_close(fd);
				set_fs(old_fs);
				return -EINVAL;
			}
			if (*ppos + count > size)
				count = size - *ppos;

			nwritten = vfs_write(filp, (char __user *)buf,
				count, ppos);

			fput(filp);

		} else {
			printk(KERN_ERR " filp is NULL \n");
			sys_close(fd);
			set_fs(old_fs);
			return -EBADF;
		}
		sys_close(fd);
	} else {
		printk(KERN_ERR "unable to open block device file (fd): %s\n",
			 file_name);
		set_fs(old_fs);
		return -EBADF;
	}

	set_fs(old_fs);

	if (nwritten < 0) {
		printk(KERN_ERR "error in file write: %d\n",
			(int) nwritten);
		nwritten = 0;
	} else if (nwritten < count) {
		printk(KERN_INFO "partial file write: %d/%u\n",
				(int) nwritten, count);
	}

	return nwritten;
}
EXPORT_SYMBOL(write_nuvi_file);

