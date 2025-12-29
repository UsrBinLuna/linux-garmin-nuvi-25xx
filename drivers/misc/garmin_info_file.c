/*
 * drivers/misc/garmin_info_file.c
 *
 * Copyright 2008-2009 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Jay Schroeder (jay.schroeder@garmin.com)
 * Author: Warren Burnett (warren.burnett@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/file.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/syscalls.h>
#include <linux/garmin_info.h>
#include <linux/uaccess.h>

/**
 * read_from_file - read information from a file
 * @file_name - name of the file to open for reading
 * @buf - destination buffer for data read from file
 * @count - number of bytes to copy into buffer
 * @ppos - offset into NOR at which to begin reading
 *
 */
static ssize_t
read_from_file(const char *file_name,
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

/**
 * write_to_file - write information to a file
 * @file_name - file to open for writing
 * @buf - buffer containing to be written
 * @count - number of bytes to write from buffer
 * @ppos - offset into flash at which to write
 * Return - number of bytes written
 *
 */
static ssize_t
write_to_file(const char *file_name,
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


/* read a block of data from the garmin info file
 *
 * file_name - file to read from
 * field_offset:  offset into partition from which to read
 * field_size:  size in bytes of the data field to be read
 * buf:  pointer to the buffer into which to read
 * buf_size:  size in bytes of buf
 *
 * return value:  0 if successful; -errno value otherwise
 */
int
garmin_info_file_read(const char *file_name, loff_t field_offset,
		size_t field_size, void *buf, size_t buf_size)
{
	ssize_t bytes_read;
	int ret;

	if (buf_size < field_size) {
		ret = EINVAL;
	} else {
		bytes_read = read_from_file(file_name, buf, field_size,
				&field_offset);

		if (bytes_read < 0) {
			/* error from garmin_info_read_file() */
			ret = bytes_read;
		} else if (bytes_read == field_size) {
			/* successfully read requested number of bytes */
			ret = 0;
		} else {
			/* read some bytes but not the number requested */
			ret = -EIO;
		}
	}

	return ret;
}
EXPORT_SYMBOL(garmin_info_file_read);


/* write a block of data to the garmin info file
 *
 * file_name - file to write to
 * field_offset:  offset into partition at which to write
 * field_size:  size in bytes of the data field to be written
 * buf:  pointer to the buffer from which to write
 * buf_size:  size in bytes of buf
 *
 * return value:  0 if successful; -errno value otherwise
 */
int
garmin_info_file_write(const char *file_name, loff_t field_offset,
		size_t field_size, void const *buf, size_t buf_size)
{
	ssize_t bytes_written;
	int ret;

	if (buf_size > field_size) {
		ret = EINVAL;
	} else {
		do {
			bytes_written = write_to_file(file_name, buf, buf_size,
					&field_offset);
			if (bytes_written > 0) {
				buf += bytes_written;
				buf_size -= bytes_written;
			}
		} while (bytes_written >= 0 && buf_size > 0);

		if (bytes_written < 0) {
			/* error from garmin_info_write_file() */
			ret = bytes_written;
		} else if (buf_size < 0) {
			/* somehow wrote more than requested */
			ret = -EIO;
		} else {
			/* successfully wrote requested number of bytes */
			ret = 0;
		}
	}

	return ret;
}
EXPORT_SYMBOL(garmin_info_file_write);

