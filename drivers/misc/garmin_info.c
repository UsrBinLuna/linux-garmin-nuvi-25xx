/*
 * drivers/misc/garmin_info.c: Support for Garmin Device Information
 *
 * Copyright 2007-2009 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Ross Stutterheim (ross.stutterheim@garmin.com)
 * Author: Warren Burnett (warren.burnett@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/platform_device.h>
#include <linux/slab.h>
#include <linux/stat.h>
#include <linux/freezer.h>
#include <linux/garmin_info.h>
#include <linux/ctype.h>

#define SET_BITFIELD_SIZE \
	((INFO_NMBR + BITS_PER_LONG - 1) / BITS_PER_LONG)
#define TEST_INFO_SET(bitfield, idx) test_bit(idx, bitfield)
#define INFO_SET(bitfield, idx) set_bit(idx, bitfield)

struct garmin_prod_specific_info *platform_info;

struct unit_info_type {
	u32		esn;
	u8		bt_addr[BT_ADDR_SIZE];
	u8		board_rev;
	const char	*prod_id;
	const char      gps_info[GPS_INFO_SIZE];
	u8		limited_power;
	u8		gps_type;
	unsigned long	set[SET_BITFIELD_SIZE];
	const char	*part_num;
	char		bom_pn[BOM_PN_SIZE];
	char		bom_rev[BOM_REV_SIZE];
};


static struct unit_info_type unit_info = {
	.prod_id = "unknown",
};

struct info_ready_t {
	int (*info_clbk)(const void *info);
	struct list_head list;
	enum garmin_info_type info_type;
};

static struct info_ready_t info_ready_list = {
	.info_clbk = NULL,
	.list = LIST_HEAD_INIT(info_ready_list.list),
};

static DEFINE_MUTEX(clbk_list_mutex);

/*
 * Sysfs functions
 */
static ssize_t show_esn(struct device *dev, struct device_attribute *attr,
		char *buf)
{
	int ret;
	u32 esn;

	ret = garmin_device_get_esn(&esn);
	if (ret)
		return ret;

	return snprintf(buf, PAGE_SIZE, "%u\n", esn);
}

static ssize_t store_esn(struct device *dev, struct device_attribute *attr,
		const char *buf, size_t count)
{
	u32 val;
	int ret;

	if (!platform_info || !platform_info->set_esn)
		return -ENODEV;

	ret = strict_strtoul(buf, 0, (unsigned long *)(&val));
	if (ret != 0) {
		return ret;
	}

	if (!TEST_INFO_SET(unit_info.set, INFO_ESN) || val != unit_info.esn) {
		ret = platform_info->set_esn(val);
		if (!ret)
			ret = garmin_device_set_esn(val);
		if (ret)
			return ret;
	}

	return count;
}
static DEVICE_ATTR(esn, S_IRUGO | S_IWUSR, show_esn, store_esn);

static ssize_t show_bt_addr(struct device *dev, struct device_attribute *attr,
		char *buf)
{
	int ret;
	u8 bt_addr[BT_ADDR_SIZE];
	int i, count = 0, size = BT_ADDR_SIZE;

	ret = garmin_device_get_bt_addr(bt_addr, &size);
	if (ret || (size != BT_ADDR_SIZE))
		return ret;

	for (i = 0; i < BT_ADDR_SIZE; i++)
		count += snprintf(buf + count, PAGE_SIZE - count, "%02X",
				bt_addr[i]);
	count += snprintf(buf + count, PAGE_SIZE - count, "\n");

	return count;
}

static ssize_t store_bt_addr(struct device *dev, struct device_attribute *attr,
		const char *buf, size_t count)
{
	int res;
	char addr[13];
	unsigned long val;

	if (!platform_info || !platform_info->set_bt_addr)
		return -ENODEV;

	/* Check for 12 characters, 13 if null or new-line terminated */
	if (!((count == 12 && buf[11]) ||
	    (count == 13 && (!buf[12] || buf[12] == '\n'))))
		return -EINVAL;

	memcpy(addr, buf, 12);
	addr[12] = 0;

	res = strict_strtoul(&addr[4], 16, &val);
	if (res != 0) {
		return res;
	}
	val = cpu_to_be32(val);
	memcpy(&addr[8], &val, 4);
	addr[4] = 0;

	res = strict_strtoul(&addr[0], 16, &val);
	if (res != 0) {
		return res;
	}
	val = cpu_to_be32(val);
	memcpy(&addr[6], (char *)&val + 2, 2);

	if (!TEST_INFO_SET(unit_info.set, INFO_BT_ADDR) ||
	    (memcmp(unit_info.bt_addr, &addr[6], BT_ADDR_SIZE) != 0)) {
		res = platform_info->set_bt_addr(&addr[6], BT_ADDR_SIZE);
		if (!res)
			res = garmin_device_set_bt_addr(&addr[6], BT_ADDR_SIZE);
		if (res)
			return res;
	}

	return count;
}
static DEVICE_ATTR(bluetooth_addr, S_IRUGO | S_IWUSR, show_bt_addr,
		store_bt_addr);

static ssize_t show_board_rev(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int ret;
	u8 rev;

	ret = garmin_device_get_board_rev(&rev);
	if (ret)
		return ret;

	return snprintf(buf, PAGE_SIZE, "%i\n", (int)rev);
}

static ssize_t store_board_rev(struct device *dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	int res;
	unsigned char val;
	unsigned long int ulval;

	if (!platform_info || !platform_info->set_board_rev)
		return -ENODEV;

	res = strict_strtoul(buf, 0, &ulval);
	if (res != 0) {
		return res;
	}
	if (ulval > 0x00FF) {
		return -EINVAL;
	}
	val = (unsigned char)ulval;

	if (!TEST_INFO_SET(unit_info.set, INFO_BOARD_REV) ||
	    val != unit_info.board_rev) {
		res = platform_info->set_board_rev(val);
		if (!res)
			res = garmin_device_set_board_rev(val);
		if (res)
			return res;
	}

	return count;
}
static DEVICE_ATTR(board_rev, S_IRUGO | S_IWUSR, show_board_rev,
		store_board_rev);

static ssize_t show_prod_id(struct device *dev, struct device_attribute *attr,
		char *buf)
{
	int ret;
	const char *prod_str;

	ret = garmin_device_get_prod_id(&prod_str);
	if (ret)
		return ret;

	return snprintf(buf, PAGE_SIZE, "%s\n", prod_str);
}

static ssize_t store_prod_id(struct device *dev, struct device_attribute *attr,
		const char *buf, size_t count)
{
	int res;
	const char *prod_id;

	if (!platform_info || !platform_info->set_prod_id)
		return -ENODEV;

	if (!TEST_INFO_SET(unit_info.set, INFO_PROD_ID) ||
	    (strnlen(unit_info.prod_id, 1) < 1) ||
	    strncmp(buf, unit_info.prod_id, strlen(unit_info.prod_id))) {
		prod_id = platform_info->set_prod_id(buf);
		if (prod_id == NULL) {
			printk(KERN_ERR "Problems setting Garmin product id\n");
			return -EINVAL;
		}

		res = garmin_device_set_prod_id(prod_id);
		if (res)
			return res;
	}

	return count;
}
static DEVICE_ATTR(prod_id, S_IRUGO | S_IWUSR, show_prod_id, store_prod_id);

static ssize_t show_limited_power(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	return snprintf(buf, PAGE_SIZE,
			unit_info.limited_power ? "YES\n" : "NO\n");
}
static DEVICE_ATTR(limited_power, S_IRUGO, show_limited_power, NULL);

static DECLARE_WAIT_QUEUE_HEAD(pwr_waitqueue);

/**
 * This function will block the calling thread until there is a change in the
 * power source (from limited to not limited or vice versa).
 *
 * Typical usage is that a user space application reads from the sysfs file.
 * The thread will be blocked until a change occurs.  The values printed
 * into the buffer will be "YES" or "NO" depending on whether the power
 * supply that caused the transition is limited or not.
 */
static ssize_t show_limited_power_int(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	DEFINE_WAIT(pwr_wait);

	prepare_to_wait(&pwr_waitqueue, &pwr_wait, TASK_INTERRUPTIBLE);

	if (signal_pending(current))
		return -EINTR;

	schedule();

	finish_wait(&pwr_waitqueue, &pwr_wait);
	try_to_freeze();
	if (signal_pending(current))
		return -EINTR;

	return snprintf(buf, PAGE_SIZE,
			unit_info.limited_power ? "YES" : "NO");
}
static DEVICE_ATTR(limited_power_i, S_IRUGO, show_limited_power_int, NULL);

static ssize_t show_part_number(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int ret, count = PAGE_SIZE;

	ret = garmin_device_get_sw_pn(buf, &count);
	if (ret)
		return ret;

	return count;
}
static DEVICE_ATTR(sw_pn, S_IRUGO, show_part_number, NULL);

static const char *gps_types[] = {
	[GPS_TYPE_SIRF] = "SiRF",
	[GPS_TYPE_BRAVO3] = "Bravo3",
	[GPS_TYPE_MTK] = "MTK",
	[GPS_TYPE_MT3328] = "MT3328",
	[GPS_TYPE_CARTESIO_PLUS] = "Cartesio Plus",
};

static ssize_t show_gps_type(struct device *dev, struct device_attribute *attr,
		char *buf)
{
	int ret;
	u8 gps_type;

	ret = garmin_device_get_gps_type(&gps_type);
	if (ret)
		return ret;
	else if (gps_type >= ARRAY_SIZE(gps_types))
		return -EIO;

	return snprintf(buf, PAGE_SIZE, "%s\n", gps_types[gps_type]);
}
static DEVICE_ATTR(gps_type, S_IRUGO, show_gps_type, NULL);

static ssize_t show_gps_info(struct device *dev, struct device_attribute *attr,
                char *buf)
{
       int count = garmin_device_get_gps_info(buf);
       buf[count++] = '\0';
       return count;
}

static ssize_t store_gps_info(struct device *dev, struct device_attribute *attr,
                const char *buf, size_t count)
{
       return garmin_device_set_gps_info(buf);
}
static DEVICE_ATTR(gps_info, S_IRUGO | S_IWUGO, show_gps_info, store_gps_info);


static ssize_t
show_bom_pn(struct device *dev, struct device_attribute *attr, char *buf)
{
	int ret;
	char bom_pn[BOM_PN_SIZE];
	int size = BOM_PN_SIZE;

	ret = garmin_device_get_bom_pn(bom_pn, &size);
	if (ret == 0) {
		ret = snprintf(buf, PAGE_SIZE, "%s\n", bom_pn);
	}
	return ret;
}

static ssize_t
store_bom_pn(struct device *dev, struct device_attribute *attr,
		const char *buf, size_t count)
{
	int ret;
	char bom_pn[BOM_PN_SIZE];
	int x;

	if (!platform_info || !platform_info->set_bom_pn) {
		return -ENODEV;
	}

	/* The bom_pn attribute is always stored as a BOM_PN_SIZE-1 length
	 * string followed by a NULL for a total of BOM_PN_SIZE bytes.  This
	 * function can accept a bom_pn in buf consisting of either
	 * BOM_PN_SIZE-1 bytes followed by a '\n' or a NULL.  If the former is
	 * found, the '\n' will be replaced with a NULL.  All bytes except for
	 * the final byte must be alpha-numberic or '-'.
	 */
	if ((count != BOM_PN_SIZE && count != (BOM_PN_SIZE - 1))
			|| (count == BOM_PN_SIZE
				&& buf[BOM_PN_SIZE - 1] != '\n'
				&& buf[BOM_PN_SIZE - 1] != '\0')) {
		return -EINVAL;
	}
	for (x = 0; x < (BOM_PN_SIZE - 1); x++) {
		if (!isalnum(buf[x]) && buf[x] != '-') {
			return -EINVAL;
		}
	}

	memcpy(bom_pn, buf, BOM_PN_SIZE - 1);

	/* ensure that the string ends with a NULL */
	bom_pn[BOM_PN_SIZE - 1] = '\0';

	if (!TEST_INFO_SET(unit_info.set, INFO_BOM_PN) ||
	    (memcmp(bom_pn, unit_info.bom_pn, BOM_PN_SIZE) != 0)) {
		ret = platform_info->set_bom_pn(bom_pn, BOM_PN_SIZE);
		if (ret == 0) {
			ret = garmin_device_set_bom_pn(bom_pn, BOM_PN_SIZE);
			if (ret == 0) {
				ret = count;
			}
		}
	} else {
		ret = count;
	}

	return ret;
}
static DEVICE_ATTR(bom_pn, S_IRUGO | S_IWUSR, show_bom_pn, store_bom_pn);

static ssize_t
show_bom_rev(struct device *dev, struct device_attribute *attr, char *buf)
{
	int ret;
	char bom_rev[BOM_REV_SIZE];
	int size = BOM_REV_SIZE;

	ret = garmin_device_get_bom_rev(bom_rev, &size);
	if (ret == 0) {
		ret = snprintf(buf, PAGE_SIZE, "%s\n", bom_rev);
	}
	return ret;
}


static ssize_t
store_bom_rev(struct device *dev, struct device_attribute *attr,
		const char *buf, size_t count)
{
	int ret;
	char bom_rev[BOM_REV_SIZE];
	int x;

	if (!platform_info || !platform_info->set_bom_rev) {
		return -ENODEV;
	}

	/* The bom_rev attribute is always stored as a BOM_REV_SIZE-1 length
	 * string followed by a NULL for a total of BOM_REV_SIZE bytes.  This
	 * function can accept a bom_rev in buf consisting of either
	 * BOM_REV_SIZE-1 bytes followed by a '\n' or a NULL.  If the former is
	 * found, the '\n' will be replaced with a NULL.  All bytes except for
	 * the final byte must be alpha-numeric.
	 */
	if ((count != BOM_REV_SIZE && count != (BOM_REV_SIZE - 1))
			|| (count == BOM_REV_SIZE
				&& buf[BOM_REV_SIZE - 1] != '\n'
				&& buf[BOM_REV_SIZE - 1] != '\0')) {
		return -EINVAL;
	}
	for (x = 0; x < (BOM_REV_SIZE - 1); x++) {
		if (!isalnum(buf[x])) {
			return -EINVAL;
		}
	}

	memcpy(bom_rev, buf, BOM_REV_SIZE - 1);

	/* ensure that the string ends with a NULL */
	bom_rev[BOM_REV_SIZE - 1] = '\0';

	if (!TEST_INFO_SET(unit_info.set, INFO_BOM_PN) ||
	    (memcmp(bom_rev, unit_info.bom_rev, BOM_REV_SIZE) != 0)) {
		ret = platform_info->set_bom_rev(bom_rev, BOM_REV_SIZE);
		if (ret == 0) {
			ret = garmin_device_set_bom_rev(bom_rev, BOM_REV_SIZE);
			if (ret == 0) {
				ret = count;
			}
		}
	} else {
		ret = count;
	}

	return ret;
}
static DEVICE_ATTR(bom_rev, S_IRUGO | S_IWUSR, show_bom_rev, store_bom_rev);

static int notify_callback(struct info_ready_t *info)
{
	int ret = 1;

	switch (info->info_type) {
	case INFO_ESN:
		ret = info->info_clbk(&unit_info.esn);
		break;

	case INFO_BT_ADDR:
		ret = info->info_clbk(unit_info.bt_addr);
		break;

	case INFO_BOARD_REV:
		ret = info->info_clbk(&unit_info.board_rev);
		break;

	case INFO_PROD_ID:
		ret = info->info_clbk(unit_info.prod_id);
		break;

	case INFO_LIMITED_POWER:
		ret = info->info_clbk(&unit_info.limited_power);
		break;

	case INFO_GPS_TYPE:
		ret = info->info_clbk(&unit_info.gps_type);
		break;

	case INFO_BOM_PN:
		ret = info->info_clbk(unit_info.bom_pn);
		break;

	case INFO_BOM_REV:
		ret = info->info_clbk(unit_info.bom_rev);
		break;

	default:
		break;
	}

	return ret;
}

static void check_callbacks(enum garmin_info_type info_type)
{
	struct list_head *p;
	struct info_ready_t *info;
	int ret;

	if (mutex_lock_interruptible(&clbk_list_mutex)) {
		/* We've received a signal */
		printk(KERN_DEBUG "%s received signal: %i\n", __func__,
			__LINE__);
		return;
	}

	if (list_empty(&info_ready_list.list))
		goto out_free;


	p = info_ready_list.list.next;

	while (p != &info_ready_list.list) {
		info = list_entry(p, struct info_ready_t, list);
		p = info->list.next;

		if ((info->info_type == info_type) &&
		    TEST_INFO_SET(unit_info.set, info->info_type)) {
			/*
			 * A callback has been found for a type that has the
			 * data set.  Let's call it with the appropriate data.
			 */
			ret = notify_callback(info);

			if (ret) {
				/*
				 * Function wants removed from callback list
				 */
				list_del(&info->list);
				kfree(info);
			}
		}
	}

out_free:
	mutex_unlock(&clbk_list_mutex);
}


int garmin_device_set_esn(u32 esn)
{
	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_ESN) && (esn == unit_info.esn))
		return 0;

	unit_info.esn = esn;
	INFO_SET(unit_info.set, INFO_ESN);

	check_callbacks(INFO_ESN);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_esn);

int garmin_device_get_esn(u32 *esn)
{
	int ret = -ENODEV;

	if (!platform_info || !platform_info->get_esn)
		return -ENODEV;

	if (!TEST_INFO_SET(unit_info.set, INFO_ESN)) {
		ret = platform_info->get_esn(&unit_info.esn);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_ESN);
	}
	*esn = unit_info.esn;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_esn);

/*
 * Called upon startup by platform code to set initial value.  This function
 * will not call back into platform code to actually set the value.
 */
int garmin_device_set_bt_addr(const u8 *bt_addr, size_t bytes)
{
	if (bytes != BT_ADDR_SIZE) {
		printk(KERN_ERR "Attempt to set invalid bluetooth address\n");
		return -EINVAL;
	}

	/* Do not update unles value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_BT_ADDR) &&
			!memcmp(unit_info.bt_addr, bt_addr, BT_ADDR_SIZE))
		return 0;

	memcpy(unit_info.bt_addr, bt_addr, bytes);
	INFO_SET(unit_info.set, INFO_BT_ADDR);

	check_callbacks(INFO_BT_ADDR);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_bt_addr);

int garmin_device_get_bt_addr(u8 *bt_addr, size_t *bytes)
{
	int ret;

	if (!platform_info || !platform_info->get_bt_addr)
		return -ENODEV;

	if (*bytes < BT_ADDR_SIZE)
		return -EINVAL;

	if (!TEST_INFO_SET(unit_info.set, INFO_BT_ADDR)) {
		ret = platform_info->get_bt_addr(unit_info.bt_addr, *bytes);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_BT_ADDR);
	}
	memcpy(bt_addr, unit_info.bt_addr, BT_ADDR_SIZE);
	*bytes = BT_ADDR_SIZE;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_bt_addr);

/*
 * Called upon startup by platform code to set initial value.  This function
 * will not call back into platform code to actually set the value.
 */
int garmin_device_set_board_rev(u8 board_rev)
{
	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_BOARD_REV) &&
	    board_rev == unit_info.board_rev)
		return 0;

	unit_info.board_rev = board_rev;
	INFO_SET(unit_info.set, INFO_BOARD_REV);

	check_callbacks(INFO_BOARD_REV);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_board_rev);

int garmin_device_get_board_rev(u8 *board_rev)
{
	int ret;

	if (!platform_info || !platform_info->get_board_rev)
		return -ENODEV;

	if (!TEST_INFO_SET(unit_info.set, INFO_BOARD_REV)) {
		ret = platform_info->get_board_rev(&unit_info.board_rev);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_BOARD_REV);
	}
	*board_rev = unit_info.board_rev;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_board_rev);

/*
 * Called upon startup by platform code to set initial value.  This function
 * will not call back into platform code to actually set the value.
 */
int garmin_device_set_prod_id(const char *prod_id)
{
	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_PROD_ID) &&
			!strcmp(unit_info.prod_id, prod_id))
		return 0;

	unit_info.prod_id = prod_id;
	INFO_SET(unit_info.set, INFO_PROD_ID);

	check_callbacks(INFO_PROD_ID);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_prod_id);

/*
 * Sets prod_id to point to the product description string
 */
int garmin_device_get_prod_id(const char **prod_id)
{
	int ret;

	if (!platform_info || !platform_info->get_prod_id)
		return -ENODEV;

	if (!TEST_INFO_SET(unit_info.set, INFO_PROD_ID)) {
		ret = platform_info->get_prod_id(&unit_info.prod_id);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_PROD_ID);
	}

	*prod_id = unit_info.prod_id;

	return 0;
}
EXPORT_SYMBOL(garmin_device_get_prod_id);

/*
 * Called upon startup by platform code to set initial value.  This function
 * will not call back into platform code to actually set the value.
 */
int garmin_device_set_bom_pn(char *bom_pn, size_t bytes)
{
	if (bytes != BOM_PN_SIZE) {
		printk(KERN_ERR "Attempt to set invalid bom part number\n");
		return -EINVAL;
	}

	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_BOM_PN) &&
			!memcmp(unit_info.bom_pn, bom_pn, BOM_PN_SIZE))
		return 0;

	memcpy(unit_info.bom_pn, bom_pn, bytes);
	INFO_SET(unit_info.set, INFO_BOM_PN);

	check_callbacks(INFO_BOM_PN);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_bom_pn);

int garmin_device_get_bom_pn(char *bom_pn, size_t *bytes)
{
	int ret;

	if (!platform_info || !platform_info->get_bom_pn)
		return -ENODEV;

	if (*bytes < BOM_PN_SIZE)
		return -EINVAL;

	if (!TEST_INFO_SET(unit_info.set, INFO_BOM_PN)) {
		ret = platform_info->get_bom_pn(unit_info.bom_pn, *bytes);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_BOM_PN);
	}

	memcpy(bom_pn, unit_info.bom_pn, BOM_PN_SIZE);
	*bytes = BOM_PN_SIZE;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_bom_pn);

/*
 * Called upon startup by platform code to set initial value.  This function
 * will not call back into platform code to actually set the value.
 */
int garmin_device_set_bom_rev(char *bom_rev, size_t bytes)
{
	if (bytes != BOM_REV_SIZE) {
		printk(KERN_ERR "Attempt to set invalid bom revision\n");
		return -EINVAL;
	}

	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_BOM_REV) &&
			!memcmp(unit_info.bom_rev, bom_rev, BOM_REV_SIZE))
		return 0;

	memcpy(unit_info.bom_rev, bom_rev, bytes);
	INFO_SET(unit_info.set, INFO_BOM_REV);

	check_callbacks(INFO_BOM_REV);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_bom_rev);

int garmin_device_get_bom_rev(char *bom_rev, size_t *bytes)
{
	int ret;

	if (!platform_info || !platform_info->get_bom_rev)
		return -ENODEV;

	if (*bytes < BOM_REV_SIZE)
		return -EINVAL;

	if (!TEST_INFO_SET(unit_info.set, INFO_BOM_REV)) {
		ret = platform_info->get_bom_rev(unit_info.bom_rev, *bytes);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_BOM_REV);
	}

	memcpy(bom_rev, unit_info.bom_rev, BOM_REV_SIZE);
	*bytes = BOM_REV_SIZE;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_bom_rev);

/*
 * Called by platform code throughout the life of the device.
 */
int garmin_device_set_limited_power(int limited)
{
	u8 old_limit;

	old_limit = unit_info.limited_power;
	unit_info.limited_power = limited;

	INFO_SET(unit_info.set, INFO_LIMITED_POWER);

	check_callbacks(INFO_LIMITED_POWER);

	if (old_limit != unit_info.limited_power)
		wake_up_interruptible(&pwr_waitqueue);

	return 0;
}
EXPORT_SYMBOL(garmin_device_set_limited_power);

/*
 * This function is called if the command line (built in or passed from
 * the boot loader) contains "limited_power=%i".  %i should be set to 0 or 1.
 * This is necessary to set the initial condition because some Garmin units
 * require certain drivers to be powered up before being able to check if
 * power consumption should be limited; however, the boot loader should
 * already know this to get things set properly from the beginning of boot.
 */
static int __init limited_power_setup(char *str)
{
	int ret;
	unsigned long int val;

	ret = strict_strtol(str, 0, &val);
	if (ret != 0) {
		return ret;
	}

	if (val != 0) {
		unit_info.limited_power = 1;
	} else {
		unit_info.limited_power = 0;
	}

	return 1;
}

__setup("limited_power=", limited_power_setup);

/*
 * Returns zero on success.  The location pointed to by limited will be
 * set to non-zero if device is running on limited power.
 */
int garmin_device_get_limited_power(u8 *limited)
{
	if (!TEST_INFO_SET(unit_info.set, INFO_LIMITED_POWER))
		return -ENODEV;

	*limited = unit_info.limited_power;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_limited_power);

int garmin_device_get_sw_pn(char *pn, size_t *bytes)
{
	int ret;

	if (!platform_info || !platform_info->get_part_num)
		return -ENODEV;

	if (!TEST_INFO_SET(unit_info.set, INFO_PART_NUM)) {
		ret = platform_info->get_part_num(&unit_info.part_num);
		if (ret)
			return ret;
		INFO_SET(unit_info.set, INFO_PART_NUM);
	}

	if (*bytes < strlen(unit_info.part_num) + 2)
		return -EINVAL;

	*bytes = snprintf(pn, PAGE_SIZE, "%s\n", unit_info.part_num);

	return 0;
}
EXPORT_SYMBOL(garmin_device_get_sw_pn);

int garmin_device_set_gps_type(u8 gps_type)
{
	/* Do not update unless value is changing */
	if (TEST_INFO_SET(unit_info.set, INFO_GPS_TYPE) &&
			unit_info.gps_type == gps_type)
		return 0;

	unit_info.gps_type = gps_type;
	INFO_SET(unit_info.set, INFO_GPS_TYPE);

	check_callbacks(INFO_GPS_TYPE);
	return 0;
}
EXPORT_SYMBOL(garmin_device_set_gps_type);

int garmin_device_get_gps_type(u8 *gps_type)
{
	if (!TEST_INFO_SET(unit_info.set, INFO_GPS_TYPE))
		return -ENODEV;

	*gps_type = unit_info.gps_type;
	return 0;
}
EXPORT_SYMBOL(garmin_device_get_gps_type);

int garmin_device_get_gps_info(const char *gps_info)
{
       int count = 0;

       count += sprintf(gps_info, unit_info.gps_info);

       return count;
}
EXPORT_SYMBOL(garmin_device_get_gps_info);

int garmin_device_set_gps_info(const char *gps_info)
{
       int count = sprintf(unit_info.gps_info, gps_info);

       return count;
}


/**
 * garmin_device_add_set_callback - Add Garmin Device Info Callback
 *
 * @param info_type The type of information that should be provided to the
 *                  callback function
 * @param info The function to call when info info_type is set
 *
 * info should return a non-zero value to be removed from the list of
 * callbacks.  If it returns zero, it will be called the next time that
 * info_type is set.
 *
 * This function will add the info_clbk to the list to be called when info_type
 * is set. -EEXIST will be returned if the callback already exists in the list.
 *
 * NOTE: This function may be called before machine registers product info.
 */
int garmin_device_add_set_callback(enum garmin_info_type info_type,
		int (*info_clbk)(const void *info))
{
	struct info_ready_t *new_info;
	struct list_head *p;
	struct info_ready_t *check_info;
	int ret = 0;

	ret = mutex_lock_interruptible(&clbk_list_mutex);
	if (ret) {
		printk(KERN_DEBUG "%s received signal: %i\n", __func__,
			__LINE__);
		return ret;
	}

	/*
	 * Check to see if this callback is already in the list and return
	 * -EEXIST if it does.
	 */
	list_for_each(p, &info_ready_list.list) {
		check_info = list_entry(p, struct info_ready_t, list);

		if ((check_info->info_type == info_type) &&
		    (check_info->info_clbk == info_clbk)) {
			ret = -EEXIST;
			goto out_free;
		}

	}

	/*
	 * Add callback to the list
	 */
	new_info = kmalloc(sizeof(struct info_ready_t), GFP_KERNEL);

	if (new_info == NULL) {
		printk(KERN_ERR "garmin_info: Couldn't obtain memory to add "
				"callback to list\n");
		ret = -ENOMEM;
		goto out_free;
	}

	new_info->info_clbk = info_clbk;
	new_info->info_type = info_type;

	list_add(&new_info->list, &info_ready_list.list);

out_free:
	mutex_unlock(&clbk_list_mutex);
	return ret;
}
EXPORT_SYMBOL(garmin_device_add_set_callback);

/**
 * garmin_device_remove_set_callback - Remove Garmin Device Info Callback
 *
 * @param info_type The type of information that should be provided to the
 *                  callback function
 * @param info The function to be removed
 *
 * This function will remove the info_clbk from the list to be called when
 * info_type is set. -ENODEV is returned if the callback is not found in
 * the list.
 */
int garmin_device_remove_set_callback(enum garmin_info_type info_type,
		int (*info_clbk)(const void *info))
{
	struct list_head *p;
	struct info_ready_t *check_info;
	int ret = -ENODEV;

	ret = mutex_lock_interruptible(&clbk_list_mutex);
	if (ret) {
		printk(KERN_DEBUG "%s received signal: %i\n", __func__,
				__LINE__);
		return ret;
	}

	/*
	 * Search through the list for the callback desired and remove it
	 * if found.
	 */
	p = info_ready_list.list.next;
	while (p != &info_ready_list.list) {
		check_info = list_entry(p, struct info_ready_t, list);

		p = check_info->list.next;

		if ((check_info->info_type == info_type) &&
		    (check_info->info_clbk == info_clbk)) {
			list_del(&check_info->list);
			kfree(check_info);
			ret = 0;
			goto out_free;
		}
	}

out_free:
	mutex_unlock(&clbk_list_mutex);
	return ret;
}
EXPORT_SYMBOL(garmin_device_remove_set_callback);

/*
 * Platform driver functions
 */

static void garmin_info_remove_sysfs_files(struct device *dev)
{
	if (platform_info->platform_remove_sysfs) {
		platform_info->platform_remove_sysfs(dev);
	}

	device_remove_file(dev, &dev_attr_esn);
	device_remove_file(dev, &dev_attr_bluetooth_addr);
	device_remove_file(dev, &dev_attr_board_rev);
	device_remove_file(dev, &dev_attr_prod_id);
	device_remove_file(dev, &dev_attr_sw_pn);
	device_remove_file(dev, &dev_attr_bom_pn);
	device_remove_file(dev, &dev_attr_bom_rev);
	device_remove_file(dev, &dev_attr_limited_power);
	device_remove_file(dev, &dev_attr_limited_power_i);
	device_remove_file(dev, &dev_attr_gps_info);
}

static int garmin_info_create_sysfs_files(struct device *dev)
{
	int err;
	struct garmin_prod_specific_info *info = dev->platform_data;

	err = device_create_file(dev, &dev_attr_esn);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_bluetooth_addr);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_board_rev);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_prod_id);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_sw_pn);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_limited_power);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_limited_power_i);
	if (err)
		goto out_err;
	err = device_create_file(dev, &dev_attr_gps_type);
	if (err)
		goto out_err;

	err = device_create_file(dev, &dev_attr_bom_pn);
	if (err)
		goto out_err;

	err = device_create_file(dev, &dev_attr_bom_rev);
	if (err)
		goto out_err;

        err = device_create_file(dev, &dev_attr_gps_info);
        if (err)
                goto out_err;
	if (info->platform_create_sysfs) {
		err = info->platform_create_sysfs(dev);
		if (err)
			goto out_err;
	}

	return 0;

out_err:
	garmin_info_remove_sysfs_files(dev);
	return err;
}

static int __init garmin_info_probe(struct platform_device *pdev)
{
	struct garmin_prod_specific_info *info = pdev->dev.platform_data;
	int err = 0;

	if (platform_info)
		return -EBUSY;
	if (!info)
		return -EINVAL;

	if (info->platform_init) {
		err = info->platform_init();
		if (err)
			goto out;
	}

	err = garmin_info_create_sysfs_files(&pdev->dev);
	if (err)
		goto out;

	platform_info = info;

out:
	return err;
}

static int __devexit garmin_info_remove(struct platform_device *pdev)
{
	garmin_info_remove_sysfs_files(&pdev->dev);
	platform_info = NULL;
	return 0;
}

static struct platform_driver garmin_info_driver = {
	.remove = __devexit_p(garmin_info_remove),
	.driver = {
		.name = "garmin_device",
		.owner = THIS_MODULE,
	},
};

static int __init garmin_info_init(void)
{
	return platform_driver_probe(&garmin_info_driver, garmin_info_probe);
}

static void __exit garmin_info_exit(void)
{
	platform_driver_unregister(&garmin_info_driver);
}

module_init(garmin_info_init);
module_exit(garmin_info_exit);

MODULE_DESCRIPTION("Garmin Device Information Driver");
MODULE_LICENSE("GPL");
