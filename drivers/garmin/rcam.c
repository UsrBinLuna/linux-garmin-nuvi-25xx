/* rcam.c: Garmin Rear Cam Driver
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

#if defined(CONFIG_ARCH_TCC92X)
#include <mach/TCC92x_Structures.h>
#include <mach/TCC92x_Physical.h>
#include <mach/tca_ckc.h>
#include <mach/globals.h>
#include <mach/board-tccleo.h>
#endif

#define LEO_DEBUG 0
#if LEO_DEBUG
#define dbg(format, arg...) printk("RCAM Driver (%s:%d): " format "\n", __FUNCTION__, __LINE__, ## arg)
#else
#define dbg(format, arg...)
#endif

#define TCC_ENABLE_BIT(X) (1 << (X))
#define IRQ_RCAM     INT_EI9
#define SWTICH_DRIVER_NAME             "rcam"

struct switch_dev rcam_sdev;
static struct platform_device *Rcam_device;

static void rcam_detect_work_proc(struct work_struct *work);

static DECLARE_DELAYED_WORK(rcam_detect_work, rcam_detect_work_proc);

static struct device_driver Rcam_drv = {
        .bus = &platform_bus_type,
        .name = "Rcam",
        .owner = THIS_MODULE,
};

static void enable_rcam_interrupt(void)
{
        int ret;

	/* Set GPIOD[10] for detect */
	BITCLR(HwGPIOD->GPFN0, Hw10);
	BITCLR(HwGPIOD->GPEN, Hw10);	// input mode
	HwGPIOD->GPDAT &= ~Hw10;

	/* Set the corresponding interrupt registers of GPIOD[10] */
	/* Select EI9 as GPIOD[10] */
	BITCSET(HwEINTSEL->EINTSEL2, HwEINTSEL2_EINT9_MASK, HwEINTSEL2_EINT9(SEL_GPIOD10));
	BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_EI9));
	BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(IRQ_EI9));
	BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(IRQ_EI9));
	BITSET(HwPIC->MODEA0, TCC_ENABLE_BIT(IRQ_EI9));
	BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(IRQ_EI9));
}

static irqreturn_t rcam_interrupt(int irq, void *dev_id)
{
        if (!delayed_work_pending(&rcam_detect_work)) {
                schedule_delayed_work(&rcam_detect_work, msecs_to_jiffies(100));
        }
        return IRQ_HANDLED;
}

static void rcam_detect_work_proc(struct work_struct *work)
{
        /*
        * Process Rcam detect in the following order:
        * 1. Read state
        * 2. Send switch state
        */

        int status = 0;

        status = gpio_get_value(GPIO_VIDEO1_DET);
        if(status)
                switch_set_state(&rcam_sdev,1);
        else
                switch_set_state(&rcam_sdev,0);
}

static ssize_t print_switch_name(struct switch_dev *sdev, char *buf)
{
        return sprintf(buf, "%s\n", SWTICH_DRIVER_NAME);
}

static ssize_t print_switch_state(struct switch_dev *sdev, char *buf)
{
        int status = 0;

        status = gpio_get_value(GPIO_VIDEO1_DET);
        if(status)
                return sprintf(buf, "%d\n",1);
        else
                return sprintf(buf, "%d\n",0);
}

static int __init Rcam_init(void)
{
        int err;
        int rc = 0;
        int status=0;

        Rcam_device = platform_device_register_simple("Rcam", 0, 0, 0);
        err = driver_register(&Rcam_drv);

        enable_rcam_interrupt();

        rcam_sdev.name = SWTICH_DRIVER_NAME;
        rcam_sdev.print_name = print_switch_name;
        rcam_sdev.print_state = print_switch_state;
        rc = switch_dev_register(&rcam_sdev);

        request_irq(IRQ_RCAM, rcam_interrupt,
                        IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
                        "Rcam", NULL);
        return err;
}

static void __exit Rcam_exit(void)
{
        return;
}

late_initcall(Rcam_init);
module_exit(Rcam_exit);

MODULE_DESCRIPTION("Garmin RCAM Driver");
MODULE_LICENSE("GPL");

