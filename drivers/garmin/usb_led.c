/* usb_led.c: USB LED Driver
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
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/kthread.h>

#if defined(CONFIG_ARCH_TCC92X)
#include <mach/TCC92x_Structures.h>
#include <mach/TCC92x_Physical.h>
#include <mach/tca_ckc.h>
#include <mach/globals.h>
#include <mach/board-tccleo.h>
#endif

int enable=0;
int speed=0;
static struct task_struct *usbled_task;
static struct platform_device *usb_led_device;

static struct device_driver usb_led_drv = {
	.bus = &platform_bus_type,
	.name = "usb_led",
	.owner = THIS_MODULE,
};

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif
int set_usb_id(int gpio)
{
	#if defined(CONFIG_ARCH_TCC92X)
	dbg("Telechip 92xx GPIO setting\n");
	//*********************************
	//              GPIO_A12 for ID pin
	//*********************************
	// Port Configuration : GPIO_A12 -> GPIO
	BITCSET(HwGPIO->GPAFN1, (0xF/*mask*/)<<16, (0/*GPIO*/)<<16);
	// Direction : output mode
	BITSET(HwGPIO->GPAEN ,Hw12);
	#endif
	return 0;
}
int free_usb_id(int gpio)
{
	#if defined(CONFIG_ARCH_TCC92X)
	dbg("Telechip 92xx GPIO setting (free)\n");
	//*********************************
	//              GPIO_A12 for ID pin
	//*********************************
	// Direction : input mode
	BITCLR(HwGPIO->GPAEN ,Hw12);
	// GPIO_A12: set as Input floating
	BITCLR(HwGPIOC->GPPD0, Hw24|Hw25);
	#endif
	return 0;
}
static int led_thread(void *__unused)
{

	while(enable!=0)
	{
		switch (enable)
		{
			case 1:
				gpio_set_value(GPIO_USBID,0);
				msleep(500);
				gpio_set_value(GPIO_USBID,1);
				msleep(500);
				break;
			case 2:
				gpio_set_value(GPIO_USBID,0);
				msleep(66);
				gpio_set_value(GPIO_USBID,1);
				msleep(66);
				break;
		}
	}
	return 0;

}
static ssize_t show_usb_led(struct device *dev, struct device_attribute *attr,
			char *buf)
{
	dbg("show_usb_led\n");

}

static ssize_t store_usb_led(struct device *dev, struct device_attribute *attr,
			const char *buf, size_t count)
{
	sscanf(buf,"%d",&speed);
	if(speed == enable)
	{
		//do nothing, just return
	}
	else
	{
		if(speed==1 || speed==2)
		{
			enable =0; //let thread exit first.
			msleep(1000);
			enable=speed;
		}
		else
			enable=0;

		switch(enable)
		{
			case 1:
			case 2:
				set_usb_id(GPIO_USBID);
				usbled_task = kthread_run(led_thread, NULL, "usbledd");
				if (!IS_ERR(usbled_task))
					return 0;
				break;
			case 0:
			default:
				free_usb_id(GPIO_USBID);
				break;
		}
	}
}
static DEVICE_ATTR(usb_led_switch, S_IRUGO | S_IWUSR, show_usb_led, store_usb_led);

static int __init usb_led_init(void)
{
	int err;

	usb_led_device = platform_device_register_simple("usb_led",
						 0, 0, 0);
	err = driver_register(&usb_led_drv);
	err=device_create_file(&usb_led_device->dev, &dev_attr_usb_led_switch);
	return err;
}

static void __exit usb_led_exit(void)
{
	return;
}

late_initcall(usb_led_init);
module_exit(usb_led_exit);

MODULE_DESCRIPTION("Garmin USB Driver");
MODULE_LICENSE("GPL");

