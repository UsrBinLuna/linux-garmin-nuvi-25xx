/*
 * Garmin ADC ID driver
 *
 * Copyright (C) 2010 Garmin, Inc.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */

#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/init.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/device.h>
#include <linux/clk.h>
#include <linux/err.h>
#include <asm/io.h>
#include <asm/irq.h>
#include <linux/platform_device.h>
#include "../../arch/arm/mach-tcc92x/tcc_adc.h"

#if defined(CONFIG_ARCH_TCC92X)
#include <mach/bsp.h>
#else
#include <asm/plat-tcc/tcc_ckc.h>
#endif

#define ADC_VREF                3300
#define ADC_CHANNEL_EXT_ID      0
#define ADC_CHANNEL_MOUNT_ID    1
#define ADC_CHANNEL_RECORD_ID   3

static int grmn_adcid_show_property(struct device *dev,
                             struct device_attribute *attr,
                             char *buf);

#define GRMN_ADCID_ATTR(_name)                                            \
{                                                                            \
     .attr = { .name = #_name, .mode = S_IRUGO, .owner = THIS_MODULE },      \
     .show = grmn_adcid_show_property,                                      \
     .store = NULL,                                                          \
}

#define SAMPLE_TIMES 3
unsigned long   gAvrVal[SAMPLE_TIMES];
unsigned long   gIndex = 0;

struct grmn_adc_val_type {
    u32 mount_id_val;
    u32 ext_id_val;
    u32 record_id_val;
};

struct grmn_adcid_info_type {
    struct tcc_adc_client *client;
    struct platform_device *pdev;
    struct clk *clk;
	struct grmn_adc_val_type adc_val;
};

struct grmn_adcid_info_type grmn_adcid_info;

static struct device_attribute grmn_adcid_attrs[] = {
     GRMN_ADCID_ATTR(ext_id),
     GRMN_ADCID_ATTR(ext_id_val),
     GRMN_ADCID_ATTR(mount_id),
     GRMN_ADCID_ATTR(mount_id_val),
     GRMN_ADCID_ATTR(record_id),
     GRMN_ADCID_ATTR(record_id_val),
};

enum {
     EXT_ID = 0,
     EXT_ID_VAL,
     MOUNT_ID,
     MOUNT_ID_VAL,
     RECORD_ID,
     RECORD_ID_VAL,
};

static int grmn_adcid_create_attrs(struct device * dev)
{
     int i, rc;
     for (i = 0; i < ARRAY_SIZE(grmn_adcid_attrs); i++) {
         rc = device_create_file(dev, &grmn_adcid_attrs[i]);
         if (rc)
                 goto grmn_attrs_failed;
     }

     return rc;

grmn_attrs_failed:
     while (i--)
        device_remove_file(dev, &grmn_adcid_attrs[i]);
	return rc;
}

static int grmn_update_adcid_info (struct grmn_adc_val_type *val)
{
	struct tcc_adc_client *client = grmn_adcid_info.client;
    if (client) {
        val->ext_id_val    = tcc_adc_start(client, ADC_CHANNEL_EXT_ID, 0)   * ADC_VREF / 1024;
        val->mount_id_val  = tcc_adc_start(client, ADC_CHANNEL_MOUNT_ID, 0) * ADC_VREF / 1024;
        val->record_id_val  = tcc_adc_start(client, ADC_CHANNEL_RECORD_ID, 0) * ADC_VREF / 1024;
	}

    return 0;
}



static int grmn_adcid_show_property(struct device *dev,
                             struct device_attribute *attr,
                             char *buf)
{
    int i = 0;
    const ptrdiff_t func = attr - grmn_adcid_attrs;

    if (grmn_update_adcid_info(&grmn_adcid_info.adc_val) < 0) {
        printk(KERN_ERR "%s: rpc failed!!!\n", __FUNCTION__);
    }

	switch (func) {
		case EXT_ID:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.ext_id_val);
            break;

			break;
		case EXT_ID_VAL:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.ext_id_val);
			break;
		case MOUNT_ID:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.mount_id_val);
			break;
		case MOUNT_ID_VAL:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.mount_id_val);
			break;
		case RECORD_ID:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.record_id_val);
			break;
		case RECORD_ID_VAL:
            i += scnprintf(buf + i, PAGE_SIZE - i, "%d\n",
                 grmn_adcid_info.adc_val.record_id_val);
			break;
		default:
			i = -EINVAL;
			break;
	}

	return i;
}


static void grmn_adcid_select(unsigned int selected)
{
    /* dummy */
}

static void grmn_adcid_conv(unsigned d0, unsigned d1)
{
    /* dummy */
}


static int grmn_adcid_probe(struct platform_device *pdev)
{
    int ret=0;
    struct tcc_adc_client *client;

//  set up AIN[0] (EXT_ID) and AIN[1] (MOUNT_ID)
    volatile PGPIO  pGPIO  = (volatile PGPIO)tcc_p2v(HwGPIO_BASE);
	printk("garmin-adc-id_probe\n");
    BITCSET(pGPIO->GPEFN3 , 0x0000000F, Hw1 );  // Function ADCIN
    BITCLR(pGPIO->GPEEN , Hw24); // Port as Input
    BITCSET(pGPIO->GPEFN3 , 0x000000F0, Hw4 );  // Function ADCIN
    BITCLR(pGPIO->GPEEN , Hw25); // Port as Input

    grmn_adcid_create_attrs(&pdev->dev);

    clk_enable(grmn_adcid_info.clk);

    /* register adc client driver */
    client = tcc_adc_register(pdev, grmn_adcid_select, grmn_adcid_conv, 0);
    if (IS_ERR(client)) {
        printk("grmn_adcid client ADC fail%p", client);
        ret = PTR_ERR(client);
        //return ret;
        goto fail;
    }

    /* init */
    grmn_adcid_info.client = client;
    grmn_adcid_info.pdev   = pdev;

    printk("grmn_mountid Driver Load\n");
    return ret;

fail:
    /* free adc client */
	printk("grmn_adcid_probe failed\n");
    tcc_adc_release(client);
    return ret;
}


static struct platform_driver grmn_adcid_driver = {
    .driver.name    = "garmin-adc-id",
    .driver.owner   = THIS_MODULE,
    .probe          = grmn_adcid_probe,
};


static int __init grmn_adcid_init(void)
{
    struct clk *clk;

    clk  = clk_get(NULL, "adc");
    if (!clk) {
        printk(KERN_ERR "can't get ADC clock\n");
        return -ENODEV;
    }
	grmn_adcid_info.clk = clk;

    return platform_driver_register(&grmn_adcid_driver);
}

static void __exit grmn_adcid_exit(void)
{
    clk_put(grmn_adcid_info.clk);

    platform_driver_unregister(&grmn_adcid_driver);
}


module_init(grmn_adcid_init);
MODULE_DESCRIPTION("Garmin ADC-ID Driver");
MODULE_AUTHOR("Garmin, Inc");
MODULE_LICENSE("GPL");

