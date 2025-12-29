/* Drm.c: Garmin DRM Driver
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Marco Liu (marco.liu@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/ctype.h>
#include <linux/cpufreq.h>
#include <linux/clk.h>
#include <linux/switch.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/kthread.h>
#include <linux/interrupt.h>
#include <linux/mfd/compass_pmic.h>
#include "../../arch/arm/mach-tcc92x/tcc_adc.h"

#if defined(CONFIG_ARCH_TCC92X)
#include <mach/TCC92x_Structures.h>
#include <mach/TCC92x_Physical.h>
#include <mach/tca_ckc.h>
#include <mach/globals.h>
#include <mach/board-tccleo.h>
#endif

#define LEO_DEBUG 0
#if LEO_DEBUG
#define dbg(format, arg...) printk("DRM Driver (%s:%d): " format "\n", __FUNCTION__, __LINE__, ## arg)
#else
#define dbg(format, arg...)
#endif

#define TCC_ENABLE_BIT(X) (1 << (X))
#define IRQ_DRM     INT_EI5
#define SWTICH_DRIVER_NAME             "drm"
#define ADC_VREF                3300
#define ADC_CHANNEL_EXT_ID      0
#define ADC_CHANNEL_RECORD_ID   3

struct switch_dev drm_sdev;
static struct platform_device *Drm_device;
struct compass_pmic_device *dr_power_pmic;
static void drm_detect_work_proc(struct work_struct *work);

static DECLARE_DELAYED_WORK(drm_detect_work,
                drm_detect_work_proc);

static struct device_driver Drm_drv = {
        .bus = &platform_bus_type,
        .name = "Drm",
        .owner = THIS_MODULE,
};

static void enable_drm_interrupt(void)
{
        int ret;

        ret = gpio_request(GPIO_DRM_ID, "DRM Detect");
        if (ret) {
                printk(KERN_ALERT "Failed to request drm detect\n");
        }

        ret = gpio_direction_input(GPIO_DRM_ID);
        if (ret) {
                printk(KERN_ALERT "Failed to set direction of drm detect\n");
        }

        BITCLR(HwGPIOF->GPEN, Hw8);                      //set GPIOA2 as input mode
        BITCSET(HwGPIOF->GPPD0, 0x30000, 0x10);          //0xF0401000 , set GPIOA2 pull-high (01)
        BITCSET(HwEINTSEL->EINTSEL1, HwEINTSEL1_EINT5_MASK, HwEINTSEL1_EINT5(SEL_GPIOF8)); //select EI10 as GPIOA2
        BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_EI5));    //0xF0401000 , set enable EI10 interrupt
        BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(IRQ_EI5));    //0xF0401018 , set EI10 as a nIRQ (0=FIQ)
        BITSET(HwPIC->POL0, TCC_ENABLE_BIT(IRQ_EI5));    //0xF0401038 , set EI10 as 0=low-active
        BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(IRQ_EI5));   //0xF0401060 , set EI10 act as 0=edge-triggered (1=level-triggered)
        BITCLR(HwPIC->MODEA0, TCC_ENABLE_BIT(IRQ_EI5));  //0xF0401078 , set EI10 act as 0=single-edge-triggered (1=both-edge)
        BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(IRQ_EI5)); //0xF0401100 , set EI10 passes interrupt to IRQ or FIQ
}

static irqreturn_t drm_interrupt(int irq, void *dev_id)
{
        if (!delayed_work_pending(&drm_detect_work)) {
                schedule_delayed_work(&drm_detect_work, msecs_to_jiffies(50));
        }
        return IRQ_HANDLED;
}

static int compass_pmic_match_adc_callback(struct device *_dev, void *pdata)
{
        struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
        return !strncmp(dev->name, "compass-adc", 11);
}

static int compass_pmic_match_power_callback(struct device *_dev, void *pdata)
{
        struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
        return !strncmp(dev->name, "compass-power", 13);
}
static void drm_select(unsigned int selected)
{
    /* dummy */
}

static void drm_conv(unsigned d0, unsigned d1)
{
    /* dummy */
}

static int enable_power(struct compass_pmic_device *pmic_dev)
{
        struct compass_pmic_device *pmic_power, *pmic_adc;
        struct device *parent_dev, *power_dev, *adc_dev;
        int    ac_source = 0 ,ext_id = 0 , drm_id = 0 ,i = 0, enable_power = 0;
        struct tcc_adc_client *client;

        parent_dev = pmic_dev->dev.parent;
        power_dev = device_find_child(parent_dev, NULL, compass_pmic_match_power_callback);
        adc_dev = device_find_child(parent_dev, NULL, compass_pmic_match_adc_callback);
        pmic_power = to_compass_pmic_device(power_dev);
        pmic_adc = to_compass_pmic_device(adc_dev);

        /* Check power source */
        ac_source = compass_power_ac_valid(pmic_power);
        client = tcc_adc_register(&Drm_device, drm_select, drm_conv, 0);
	ext_id = tcc_adc_start(client, ADC_CHANNEL_EXT_ID, 0)   * ADC_VREF / 1024;
	drm_id = tcc_adc_start(client, ADC_CHANNEL_RECORD_ID, 0)   * ADC_VREF / 1024;
	for(i=0;i<6;i++)
	{
		if(ac_source && ((2000 < ext_id) &&(ext_id <2700)) && ((2100 < drm_id)&&(drm_id < 2300)))
			enable_power = 1 ;
			dbg("enable_power =%d",enable_power);
	}
	return enable_power;
}
static void drm_detect_work_proc(struct work_struct *work)
{
        /*
        * Process Drm detect in the following order:
        * 1. Enable IRQ
        * 2. Read status
	* 3. Check AC source
	* 4. Check EXT_ID
	* 5. Check Driver Record ID
        * 6. Send switch state
        */
        int status = 0, dr_power = 0;
	msleep(2);
        status = gpio_get_value(GPIO_DRM_ID);
        if (status)
	{
		dr_power = enable_power(dr_power_pmic);
		dbg("dr_power =%d",dr_power);
		if(dr_power)
			switch_set_state(&drm_sdev,1);
	}
        else
	{
		switch_set_state(&drm_sdev,0);
		gpio_set_value(GPIO_AMUTE, 0);
	}
}

static ssize_t print_switch_name(struct switch_dev *sdev, char *buf)
{
        return sprintf(buf, "%s\n", SWTICH_DRIVER_NAME);
}

static ssize_t print_switch_state(struct switch_dev *sdev, char *buf)
{
        int status = 0;

        status = gpio_get_value(GPIO_DRM_ID);
        if (status)
                return sprintf(buf, "%d\n",1);
        else
                return sprintf(buf, "%d\n",0);
}

static int __devinit compass_dr_power_probe(struct compass_pmic_device *dev)
{
	dr_power_pmic = dev;
        dbg("compass_dr_power initialed!\n");
        return 0;
}

static int __devexit compass_dr_power_remove(struct compass_pmic_device *dev)
{
        dbg("compass_dr_power : remove!\n");
        return 0;
}

static struct compass_pmic_driver compass_dr_power_driver = {
        .probe          = compass_dr_power_probe,
        .remove         = __devexit_p(compass_dr_power_remove),
        .driver         = {
                .name   = "compass-dr-power",
                .owner  = THIS_MODULE,
        },
};

static int __init Drm_init(void)
{
        int err;
        int rc = 0;
        int status=0;
        int dr_power=0;
        Drm_device = platform_device_register_simple("Drm", 0, 0, 0);
        err = driver_register(&Drm_drv);
	compass_pmic_driver_register(&compass_dr_power_driver);
        enable_drm_interrupt();
        drm_sdev.name = SWTICH_DRIVER_NAME;
        drm_sdev.print_name = print_switch_name;
        drm_sdev.print_state = print_switch_state;
        rc = switch_dev_register(&drm_sdev);

        status = gpio_get_value(GPIO_DRM_ID);
        if (status)
        {
                dr_power = enable_power(dr_power_pmic);
                if(dr_power)
                        gpio_set_value(GPIO_AMUTE, 1);
                switch_set_state(&drm_sdev,1);
        }
        else
        {
		switch_set_state(&drm_sdev,0);
		gpio_set_value(GPIO_AMUTE, 0);
        }

        request_irq(IRQ_DRM, drm_interrupt,
                        IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                        "Drm", NULL);
        return err;
}

static void __exit Drm_exit(void)
{
        return;
}

late_initcall(Drm_init);
module_exit(Drm_exit);

MODULE_DESCRIPTION("Garmin DRM Driver");
MODULE_LICENSE("GPL");

