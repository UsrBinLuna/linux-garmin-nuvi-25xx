/*
 * include/linux/garmin_info.h: Support for Garmin Device Information
 *
 * Copyright 2007-2009 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Ross Stutterheim (ross.stutterheim@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#ifndef __GARMIN_INFO_H
#define __GARMIN_INFO_H

#include <linux/types.h>
#include <linux/device.h>

#define BT_ADDR_SIZE 0x6
#define GPS_INFO_SIZE  0x20
#define BOM_PN_SIZE  0xD
#define BOM_REV_SIZE 0x3

enum garmin_info_type {
	INFO_ESN,
	INFO_BT_ADDR,
	INFO_BOARD_REV,
	INFO_PROD_ID,
	INFO_LIMITED_POWER,
	INFO_GPS_TYPE,
	INFO_PART_NUM,
	INFO_BOM_PN,
	INFO_BOM_REV,

	INFO_NMBR	/* Always last */
};

/* GPS chipsets */
#define GPS_TYPE_SIRF            0
#define GPS_TYPE_BRAVO3          1
#define GPS_TYPE_MTK             2
#define GPS_TYPE_MT3328          3
#define GPS_TYPE_CARTESIO_PLUS   4

struct garmin_prod_specific_info {
	int (*get_esn)(unsigned int *esn);
	int (*set_esn)(unsigned int esn);
	int (*get_bt_addr)(unsigned char *bt_addr, int count);
	int (*set_bt_addr)(unsigned char const *bt_addr, int count);
	int (*get_board_rev)(unsigned char *board_rev);
	int (*set_board_rev)(unsigned char board_rev);
	int (*get_prod_id)(const char **prod_id);
	const char * (*set_prod_id)(const char *prod_id);
	int (*get_part_num)(const char **part_num);
	int (*get_bom_pn)(char *bom_pn, int count);
	int (*set_bom_pn)(char *bom_pn, int count);
	int (*get_bom_rev)(char *bom_rev, int count);
	int (*set_bom_rev)(char *bom_rev, int count);
	int (*platform_init)(void);
	int (*platform_create_sysfs)(struct device *dev);
	void (*platform_remove_sysfs)(struct device *dev);
};

/*
 * Helper utility functions for board specific code
 */
int garmin_info_file_read(const char *file_name, loff_t field_offset,
		size_t field_size, void *buf, size_t buf_size);
int garmin_info_file_write(const char *file_name, loff_t field_offset,
		size_t field_size, void const *buf, size_t buf_size);

/*
 * To be called by other kernel modules
 */
int garmin_device_set_esn(u32 esn);
int garmin_device_get_esn(u32 *esn);
int garmin_device_set_bt_addr(const u8 *bt_addr, size_t bytes);
int garmin_device_get_bt_addr(u8 *bt_addr, size_t *bytes);
int garmin_device_set_board_rev(u8 board_rev);
int garmin_device_get_board_rev(u8 *board_rev);
int garmin_device_set_prod_id(const char *prod_id);
int garmin_device_get_prod_id(const char **prod_id);
int garmin_device_get_sw_pn(char *pn, size_t *bytes);
int garmin_device_set_limited_power(int limited);
int garmin_device_get_limited_power(u8 *limited);
int garmin_device_set_bom_pn(char *bom_pn, size_t bytes);
int garmin_device_get_bom_pn(char *bom_pn, size_t *bytes);
int garmin_device_set_bom_rev(char *bom_rev, size_t bytes);
int garmin_device_get_bom_rev(char *bom_rev, size_t *bytes);
int garmin_device_set_gps_type(u8 gps_type);
int garmin_device_get_gps_type(u8 *gps_type);
int garmin_device_get_gps_info(const char *gps_info);
int garmin_device_set_gps_info(const char *gps_info);

int garmin_device_register_product(struct garmin_prod_specific_info *spec_info);

int garmin_device_add_set_callback(enum garmin_info_type info_type,
		int (*info_clbk)(const void *info));
int garmin_device_remove_set_callback(enum garmin_info_type info_type,
		int (*info_clbk)(const void *info));
extern int leo_board_rev(void);
#endif /* __GARMIN_INFO_H */

