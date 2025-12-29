/*
 * gtm.c: Driver to send uevent of GTM
 *
 * Copyright 2011 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Tim Lin (tim.lin@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/ctype.h>
#include <linux/switch.h>
#include <linux/delay.h>
#include <linux/platform_device.h>
#include "../../arch/arm/mach-tcc92x/tcc_adc.h"

#define SWTICH_DRIVER_NAME	"gtm"

#define GTM35_CONNECTED		1
#define GTM35_DISCONNECTED	0

#ifdef  CONFIG_GARMIN_GTM_DEBUG
        #define gtm_dbg(format, arg...) printk( "[DBG]GTM:"format"\n", ##arg)
#else
        #define gtm_dbg(format, arg...) do {} while(0)
#endif

struct switch_dev gtm_sdev;
static struct platform_device *gtm_device;
static int gtm_status = GTM35_DISCONNECTED;

static struct device_driver gtm_drv = {
	.bus = &platform_bus_type,
	.name = "gtm",
	.owner = THIS_MODULE,
};

static void null_select(unsigned int selected)
{
	/* dummy */
}

static void null_conv(unsigned d0, unsigned d1)
{
	/* dummy */
}

void gtm_change_status(void)
{
	int count;
	int ext_id;
	struct tcc_adc_client *client;

	mdelay(10);
	client = tcc_adc_register(&gtm_device, null_select, null_select, 0);
	ext_id = tcc_adc_start(client, 0, 0)   * 3300 / 1024;
	for ( count = 0; count<3; count++ ) {
		int next_ext_id;
		client = tcc_adc_register(&gtm_device, null_select, null_select, 0);
		next_ext_id = tcc_adc_start(client, 0, 0)   * 3300 / 1024;
		if ( next_ext_id < ext_id )
			ext_id = next_ext_id; /* Use the minimal value */
	}
	/* Send switch state: state = 1: GTM insert, state = 0: GTM remove */
	if ( (2300 < ext_id) && (ext_id < 2500) ) {
		if (gtm_status == GTM35_DISCONNECTED) {
			gtm_dbg("GTM35 Conneted (ext_id=%d)",ext_id);
			gtm_status = GTM35_CONNECTED;
			/* GTM35 is presented, send event */
			switch_set_state(&gtm_sdev, GTM35_CONNECTED);
		}
	} else {
		if (gtm_status == GTM35_CONNECTED) {
			gtm_dbg("GTM35 Disconnected (ext_id=%d)",ext_id);
			gtm_status = GTM35_DISCONNECTED;
			switch_set_state(&gtm_sdev,GTM35_DISCONNECTED);
		}
	}
}
EXPORT_SYMBOL_GPL(gtm_change_status);

static ssize_t print_switch_name(struct switch_dev *sdev, char *buf)
{
	return sprintf(buf, "%s\n", SWTICH_DRIVER_NAME);
}

static ssize_t print_switch_state(struct switch_dev *sdev, char *buf)
{
	if (gtm_status)
		return sprintf(buf, "%d\n",GTM35_CONNECTED);
	else
		return sprintf(buf, "%d\n",GTM35_DISCONNECTED);
}

static int __init gtm_init(void)
{
	int ret = 0;
	gtm_device = platform_device_register_simple("gtm", 0, 0, 0);
	driver_register(&gtm_drv);

	gtm_sdev.name = SWTICH_DRIVER_NAME;
	gtm_sdev.print_name = print_switch_name;
	gtm_sdev.print_state = print_switch_state;

	ret = switch_dev_register(&gtm_sdev);

	/* Get the value in startup to update the state */
	gtm_change_status();

	return ret;
}

static void __exit gtm_exit(void)
{
	return;
}

module_init(gtm_init);
module_exit(gtm_exit);

MODULE_DESCRIPTION("Garmin GTM Driver");
MODULE_LICENSE("GPL");
