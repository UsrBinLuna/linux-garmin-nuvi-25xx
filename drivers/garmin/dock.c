/* Dock.c: Garmin Dock Driver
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
#define dbg(format, arg...) printk("Dock Driver (%s:%d): " format "\n", __FUNCTION__, __LINE__, ## arg)
#else
#define dbg(format, arg...)
#endif

#define TCC_ENABLE_BIT(X) (1 << (X))
#define IRQ_DOCK     INT_EI7
#define SWTICH_DRIVER_NAME             "dock"
struct switch_dev dock_sdev;
static struct platform_device *Dock_device;

static void dock_detect_work_proc(struct work_struct *work);

static DECLARE_DELAYED_WORK(dock_detect_work,
                dock_detect_work_proc);


static struct device_driver Dock_drv = {
        .bus = &platform_bus_type,
        .name = "Dock",
        .owner = THIS_MODULE,
};
static void enable_dock_interrupt(void)
{
        gpio_direction_input(GPIO_MOUNT_ID);                               // Port as Input
        //select GPIOE25 as EI7
        BITCSET(HwEINTSEL->EINTSEL1, HwEINTSEL1_EINT7_MASK, HwEINTSEL1_EINT7(SEL_GPIOE25)); //select EI7 as GPIOE25
        //Enable EI7
        BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_DOCK));      //0xF0401000 , set enable EI7 interrupt
        BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(IRQ_DOCK));      //0xF0401018 , set EI7 as a nIRQ (0=FIQ)
        BITSET(HwPIC->POL0, TCC_ENABLE_BIT(IRQ_DOCK));    //0xF0401038 , set EI7 as 0=low-active
        BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(IRQ_DOCK));    //0xF0401060 , set EI7 act as 0=edge-triggered (1=level-triggered)
        BITCLR(HwPIC->MODEA0, TCC_ENABLE_BIT(IRQ_DOCK));    //0xF0401078 , set EI7 act as 0=single-edge-triggered (1=both-edge)
        BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(IRQ_DOCK));   //0xF0401100 , set EI7 passes interrupt to IRQ or FIQ
}

static irqreturn_t dock_interrupt(int irq, void *dev_id)
{
	BITCLR(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_DOCK));      //0xF0401000 ,  disable EI7 interrupt

        if (!delayed_work_pending(&dock_detect_work)) {
                schedule_delayed_work(&dock_detect_work,
                        msecs_to_jiffies(100));
        }
	return IRQ_HANDLED;
}

static void dock_detect_work_proc(struct work_struct *work)
{

        /*
        * Process Dock detect in the following order:
        * 1. Enable IRQ
        * 2. Read state
        * 3. Send switch state
        */

        BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_DOCK));      //0xF0401000 , set enable EI7 interrupt
	int status = 0;
	status = gpio_get_value(GPIO_MOUNT_ID);
        if(status)
        switch_set_state(&dock_sdev,0);
        else
        switch_set_state(&dock_sdev,2);
}

static ssize_t print_switch_name(struct switch_dev *sdev, char *buf)
{
        return sprintf(buf, "%s\n", SWTICH_DRIVER_NAME);
}

static ssize_t print_switch_state(struct switch_dev *sdev, char *buf)
{
	int status = 0;
	status = gpio_get_value(GPIO_MOUNT_ID);
	if(status)
        return sprintf(buf, "%d\n",0);
	else
        return sprintf(buf, "%d\n",2);
}

static int __init Dock_init(void)
{
        int err;
        int rc = 0;
	int status=0;
        Dock_device = platform_device_register_simple("Dock",
                                                 0, 0, 0);
        err = driver_register(&Dock_drv);
	enable_dock_interrupt();
	status = gpio_get_value(GPIO_MOUNT_ID);
	dock_sdev.name = SWTICH_DRIVER_NAME;
	dock_sdev.print_name = print_switch_name;
	dock_sdev.print_state = print_switch_state;
	rc = switch_dev_register(&dock_sdev);

	request_irq(IRQ_DOCK, dock_interrupt,
		IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
		"Dock", NULL);
        return err;
}

static void __exit Dock_exit(void)
{
        return;
}

late_initcall(Dock_init);
module_exit(Dock_exit);

MODULE_DESCRIPTION("Garmin DOCK Driver");
MODULE_LICENSE("GPL");

