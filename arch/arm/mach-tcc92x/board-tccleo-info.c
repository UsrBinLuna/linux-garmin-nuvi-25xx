/*
 *
 *  Support for Garmin Leo Device Information
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 *  Copyright 2007-2008 by Garmin Ltd. or its subsidiaries
 */

#include <linux/compile.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/module.h>
#ifdef CONFIG_GARMIN_DEVICE_INFO
#include <linux/garmin_info.h>
#endif

#include "tcc_adc.h"

#define NUVI_INFO_END_ADDR	(255 * 512)
#define UNIT_ID_SIZE		0x4
#define UNIT_INFO_DATA_SIZE	(UNIT_ID_SIZE + BT_ADDR_SIZE)
#define SYSTEM_INFO_OFFSET	(NUVI_INFO_END_ADDR - UNIT_INFO_DATA_SIZE)

#define UNIT_ID_BYTE_OFFSET	0x0
#define BT_ADDR_BYTE_OFFSET	(UNIT_ID_BYTE_OFFSET + UNIT_ID_SIZE)
#define SETTINGS_OFFSET		0x0
#define METADATASIG_SIZE	0x10
#define METADATASIG_OFFSET	0x0
#define CHECKSUM_SIZE		32
#define CHECKSUM_OFFSET		(METADATASIG_OFFSET + METADATASIG_SIZE)
#define CHECKSUM_COMP_SIZE	(sizeof(u32))
#define IMAGESIZE_SIZE		(sizeof(u64))
#define IMAGESIZE_OFFSET	(CHECKSUM_OFFSET + CHECKSUM_SIZE \
					+ CHECKSUM_COMP_SIZE)
#define BOM_PN_OFFSET		(IMAGESIZE_OFFSET + IMAGESIZE_SIZE)
#define BOM_REV_OFFSET		(BOM_PN_OFFSET + BOM_PN_SIZE)
#define MAX(a, b)		((a > b)?(a):(b))
#define MIN(a, b)		((a < b)?(a):(b))
#define ADC_VREF                3300
#define ADC_CHANNEL_BOARD	2
#define ADC_CHANNEL_COUNTRY	4

#define INTERNAL_GARMIN_INFO_DEV_FILE "/dev/block/mmcblk0p9"
#define EXTERNAL_GARMIN_INFO_DEV_FILE "/dev/block/mmcblk1p9"

int set_leo_esn(unsigned int esn);
static int board_version = 0;
static int country_code = 0;
static char garmin_info_dev_file[] = INTERNAL_GARMIN_INFO_DEV_FILE;
extern int bootdev;

static int get_adc_value(struct tcc_adc_client *client, unsigned int channel)
{
	int ret = 0;
	int count = 0;

	/* Read 3 times to make sure the adc value */
	for (count=0;count<3;count++) {
		int value = tcc_adc_start(client, channel, 0);
		if ( value > ret )
			ret = value; /* Always take the largest value */
	}
	return (ret * ADC_VREF)/1024;
}

/**
 * get_leo_esn - Get the electronic serial number (Unit ID) of the unit
 * @esn - Storage to read esn into
 */
int leo_display_id(void)
{
	return 0;
}

int get_leo_esn(unsigned int *esn)
{
        return garmin_info_file_read(garmin_info_dev_file,
                        SYSTEM_INFO_OFFSET + UNIT_ID_BYTE_OFFSET, UNIT_ID_SIZE,
                        esn, sizeof(*esn));
}

/**
 * set_leo_esn - Set the electronic serial number (Unit ID) of the unit
 * 	by writing it in flash
 * @esn - Unit ID to write
 */
int set_leo_esn(unsigned int esn)
{
        return garmin_info_file_write(garmin_info_dev_file,
                        SYSTEM_INFO_OFFSET + UNIT_ID_BYTE_OFFSET, UNIT_ID_SIZE,
                        &esn, sizeof(esn));
}

/**
 * get_leo_bt_addr - Get the bluetooth address of the unit
 * 	from flash
 * @bt_addr - pointer to a buffer for the address bytes
 * @count - size of the buffer in bytes (should be 6).
 */

int get_leo_bt_addr(unsigned char *bt_addr, int count)
{
        return garmin_info_file_read(garmin_info_dev_file,
                        SYSTEM_INFO_OFFSET + BT_ADDR_BYTE_OFFSET, BT_ADDR_SIZE,
                        bt_addr, count);
}

/**
 * set_leo_bt_addr - Set the bluetooth address of the unit
 * 	by writing it in flash
 * @bt_addr - pointer to a buffer containing the address bytes
 * @count - size of the buffer in bytes (should be 6).
 */
int set_leo_bt_addr(unsigned char const *bt_addr, int count)
{
        return garmin_info_file_write(garmin_info_dev_file,
                        SYSTEM_INFO_OFFSET + BT_ADDR_BYTE_OFFSET, BT_ADDR_SIZE,
                        bt_addr, count);
}
/**
 * get_jumper_config - Get jumper configuration value
 * @return - Jumper configuration value
 */
static u16 get_jumper_config(void)
{
}

static void leo_select(unsigned int selected)
{
    /* dummy */
}

static void leo_conv(unsigned d0, unsigned d1)
{
    /* dummy */
}
int leo_board_rev(void)
{
	int board_rev;
	if (0 <= board_version && board_version < 25)
		board_rev = 1;
	else if (255 <= board_version && board_version < 340)
		board_rev = 2;
	else if (545 <= board_version && board_version < 645)
		board_rev = 3;
	else if (815 <= board_version && board_version < 930)
		board_rev = 4;
	else if (990 <= board_version && board_version < 1115)
		board_rev = 5;
	else if (1270 <= board_version && board_version < 1400)
		board_rev = 6;
	else if (1580 <= board_version && board_version < 1715)
		board_rev = 7;
	else if (3270 <= board_version && board_version < 3325)
		board_rev = 8;
	else if (1950 <= board_version && board_version < 2105) /* Note that the version after ver.8 is restore to 2.0V */
		board_rev = 9;
	return board_rev ;
}

EXPORT_SYMBOL(leo_board_rev);
/**
 * get_leo_board_rev - Get the board revision of the unit
 * 	from flash
 * @board_rev - Storage for board revision number
 */
int get_leo_board_rev(unsigned char *board_rev)
{
	*board_rev= (unsigned char)leo_board_rev();

	return 0;
}

static const char *leo_prod_ids[] = {
	"nuvi development",
	"nuvi 2585 TWN",
	"nuvi 2585 JPN",
	"nuvi 2585 CHN",
	"nuvi 2595 TWN",
	"nuvi 2585 EU"
};
#define NUM_PROD_IDS ARRAY_SIZE(leo_prod_ids)

static inline const char *get_prod_id_str(u8 prod_id)
{
	if (prod_id >= NUM_PROD_IDS)
		prod_id = 0;
	return leo_prod_ids[prod_id];
}

static int  get_prod_num(void)
{
	int country = 0;

	if (0 <= country_code && country_code < 25)
		country  = 1;
	else if (275 <= country_code && country_code < 325)
		country  = 2;
	else if (1625 <= country_code && country_code < 1675)
		country  = 3;
	else if (2975 <= country_code && country_code < 3025)
		country  = 4;
	else if (3275 <= country_code && country_code < 3325)
		country  = 5;
	return country;
}

/**
 * get_leo_prod_id - Get the product ID of the unit
 * 	from NOR
 * @prod_id - Storage for product id
 */
int get_leo_prod_id(const char **prod_id)
{
	u8 prod_num;

	prod_num = get_prod_num();
	printk("prod_num =%d\n",prod_num);
	*prod_id = get_prod_id_str(prod_num);

	return 0;
}

/* get_leo_bom_pn - Get the BOM part number of the unit from storage
 *
 * @bom_pn - Storage for bom part number
 * @count - size of the buffer in bytes (should be BOM_PN_SIZE).
 */

static int
get_leo_bom_pn(char *bom_pn, int count)
{
        return garmin_info_file_read(garmin_info_dev_file,
                        SETTINGS_OFFSET + BOM_PN_OFFSET, BOM_PN_SIZE,
                        bom_pn, count);
}


/* set_leo_bom_pn - Set the bom part number of the unit by writing it in
 * flash
 *
 * @bom_pn - pointer to a buffer containing the bom_pn
 * @count - size of the buffer in bytes (should be BOM_PN_SIZE).
 */
static int
set_leo_bom_pn(char *bom_pn, int count)
{
        return garmin_info_file_write(garmin_info_dev_file,
                        SETTINGS_OFFSET + BOM_PN_OFFSET, BOM_PN_SIZE,
                        bom_pn, count);
}


/* get_leo_bom_rev - Get the BOM revision of the unit from storage
 *
 * @bom_pn - Storage for bom revision
 * @count - size of the buffer in bytes (should be BOM_REV_SIZE).
 */

static int
get_leo_bom_rev(char *bom_rev, int count)
{
        return garmin_info_file_read(garmin_info_dev_file,
                        SETTINGS_OFFSET + BOM_REV_OFFSET, BOM_REV_SIZE,
                        bom_rev, count);
}

/* set_leo_bom_rev - Set the bom revision of the unit by writing it in
 * flash
 *
 * @bom_rev - pointer to a buffer containing the bom_revision
 * @count - size of the buffer in bytes (should be BOM_REV_SIZE).
 */
static int
set_leo_bom_rev(char *bom_rev, int count)
{
        return garmin_info_file_write(garmin_info_dev_file,
                        SETTINGS_OFFSET + BOM_REV_OFFSET, BOM_REV_SIZE,
                        bom_rev, count);
}


static const char *leo_sw_pns[] = {
	GARMIN_PART_NUMBER
};

/**
 * get_leo_sw_pn - Get the software part number
 * @prod_id - Storage for product id
 */
int get_leo_sw_pn(const char **part_num)
{
	*part_num = leo_sw_pns[0];

	return 0;
}

/* set_leo_checksum - Get the checksum of the image
 *
 * @checksum - storage to write checksum into
 */

static int
set_leo_checksum(char *checksum)
{

    return garmin_info_file_write(garmin_info_dev_file,
                        SETTINGS_OFFSET + CHECKSUM_OFFSET, CHECKSUM_SIZE,
                        checksum, CHECKSUM_SIZE);
}

/* get_leo_imagesize - Get the total size of the image
 *
 * @imagesize - Storage to read imagesize into
 */
static int
get_leo_imagesize(u64 *image_size)
{
        int ret;
        __le64 image_size_le64;

        ret = garmin_info_file_read(garmin_info_dev_file,
                        SETTINGS_OFFSET + IMAGESIZE_OFFSET, IMAGESIZE_SIZE,
                        &image_size_le64, sizeof(image_size_le64));

        *image_size = le64_to_cpu(image_size_le64);

        return ret;
}

/* get_leo_metadatasig - Get the METADATA signature
 *
 * @metadatasig - Storage to read METADATA signature into
* @count - size of the buffer in bytes (should be 13).
 */
static int
get_leo_metadatasig(char *metadatasig, int count)
{
        return garmin_info_file_read(garmin_info_dev_file,
                        SETTINGS_OFFSET + METADATASIG_OFFSET, METADATASIG_SIZE,
                        metadatasig, count);
}


static ssize_t
show_imagesize(struct device *dev, struct device_attribute *attr, char *buf)
{
        int ret;
        u64 imagesize;

        ret = get_leo_imagesize(&imagesize);
        if (ret)
                return ret;

        return snprintf(buf, PAGE_SIZE, "0x%llX\n", imagesize);
}


static DEVICE_ATTR(imagesize, S_IRUGO, show_imagesize, NULL);

static ssize_t
show_checksum(struct device *dev, struct device_attribute *attr, char *buf)
{
        int ret;
        char checksum[CHECKSUM_SIZE];
	garmin_info_file_read(garmin_info_dev_file,
                        SETTINGS_OFFSET + CHECKSUM_OFFSET, CHECKSUM_SIZE,
                        &checksum[0], CHECKSUM_SIZE);
	memcpy(buf, checksum, CHECKSUM_SIZE);
	return CHECKSUM_SIZE;
}
static ssize_t
store_checksum(struct device *dev, struct device_attribute *attr,
                const char *buf, size_t count)
{
	char checksum[CHECKSUM_SIZE+1];

	memcpy(checksum, buf, CHECKSUM_SIZE);
	checksum[CHECKSUM_SIZE] = '\0';
	printk("checksume=%s\n",checksum);
	set_leo_checksum(&checksum[0]);

        return count;

}
static DEVICE_ATTR(checksum, S_IRUGO | S_IWUSR, show_checksum, store_checksum);

static ssize_t
show_metadatasig(struct device *dev, struct device_attribute *attr, char *buf)
{
        int ret;
        char metadatasig[METADATASIG_SIZE];

        ret = get_leo_metadatasig(metadatasig, sizeof(metadatasig));
        if (ret)
                return ret;

        return snprintf(buf, PAGE_SIZE, "%s\n", metadatasig);
}


static DEVICE_ATTR(metadatasig, S_IRUGO, show_metadatasig, NULL);
/**
 * leo_platform_init - Platform level initialization for Garmin info device
 *
 * This is called during the Garmin Info Driver's probe function
 *
 * Returns 0 if all is successful.
 */
int leo_platform_init(void)
{
#ifdef CONFIG_GARMIN_DEVICE_INFO
	garmin_device_set_gps_type(GPS_TYPE_MTK);
#endif
	return 0;
}
static void
leo_remove_sysfs_files(struct device *dev)
{
        device_remove_file(dev, &dev_attr_imagesize);
        device_remove_file(dev, &dev_attr_checksum);
        device_remove_file(dev, &dev_attr_metadatasig);
}

static int
leo_create_sysfs_files(struct device *dev)
{
        int err = 0;

        err = device_create_file(dev, &dev_attr_metadatasig);
        if (err)
                goto out_err;

        err = device_create_file(dev, &dev_attr_checksum);
        if (err)
                goto out_err;

        err = device_create_file(dev, &dev_attr_imagesize);
        if (err)
                goto out_err;

        return err;

out_err:
        leo_remove_sysfs_files(dev);
        return err;
}

#ifdef CONFIG_GARMIN_DEVICE_INFO
struct garmin_prod_specific_info leo_info = {
	.get_esn = get_leo_esn,
	.set_esn = set_leo_esn,
	.get_bt_addr = get_leo_bt_addr,
	.set_bt_addr = set_leo_bt_addr,
	.get_board_rev = get_leo_board_rev,
	.get_prod_id = get_leo_prod_id,
	.get_part_num = get_leo_sw_pn,
	.get_bom_pn = get_leo_bom_pn,
	.set_bom_pn = set_leo_bom_pn,
	.get_bom_rev = get_leo_bom_rev,
	.set_bom_rev = set_leo_bom_rev,
	.platform_init = leo_platform_init,
	.platform_create_sysfs = leo_create_sysfs_files,
	.platform_remove_sysfs = leo_remove_sysfs_files,
};

static struct platform_device leo_info_device = {
	.name = "garmin_device",
	.id   = 0,
	.dev  = {
		.platform_data = &leo_info,
	},
};
#endif

void __init leo_info_init(void)
{
#ifdef CONFIG_GARMIN_DEVICE_INFO
	struct tcc_adc_client *client;
	client = tcc_adc_register(&leo_info_device, leo_select, leo_conv, 0);
	board_version = get_adc_value(client, ADC_CHANNEL_BOARD);
	country_code = get_adc_value(client, ADC_CHANNEL_COUNTRY);
	printk("Board Version: V.%d, Product Name: %s\n",leo_board_rev(), leo_prod_ids[get_prod_num()]);
	if(platform_device_register(&leo_info_device))
		printk(KERN_ERR "Error registering leo info device\n");
	if (bootdev == 1)
		strncpy(garmin_info_dev_file, EXTERNAL_GARMIN_INFO_DEV_FILE, sizeof(garmin_info_dev_file));
#endif
}
subsys_initcall(leo_info_init);

