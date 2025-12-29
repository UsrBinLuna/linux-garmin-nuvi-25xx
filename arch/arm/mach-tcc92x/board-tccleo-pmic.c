/*
 * board-leo-pmic.c: Garmin Leo PMIC Support
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Kelvin Cheng (kelvin.cheng@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/mfd/compass_pmic.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <asm/io.h>
#include <mach/hardware.h>
#include <mach/bsp.h>
#include <mach/board-tccleo.h>

#define COMPASS_INIT_BRIGHTNESS 30
#define TCC_ENABLE_BIT(X) (1 << (X))
#define COMPASS_IRQ_NO INT_EI10

#ifdef CONFIG_ADC_COMPASS
static struct compass_adc_device_data compass_adc_device_data = {
	.r_iset		= 1430, /* R432 = 1.43K resistor */
};

static struct compass_pmic_device compass_adc_device = {
	.name	= "compass-adc",
	.id		= -1,
	.data	= &compass_adc_device_data,
};
#endif

#ifdef CONFIG_BACKLIGHT_COMPASS
static struct compass_bl_device_data compass_bl_device_data = {
	.freq		= COMPASS_BL_FREQ_200HZ,
	.cur_level	= COMPASS_BL_CUR_LEVEL_HI,
	.enable		= 1,
	.brightness	= COMPASS_INIT_BRIGHTNESS,
};

static struct compass_pmic_device compass_bl_device = {
	.name	= "compass-bl",
	.id		= -1,
	.data	= &compass_bl_device_data,
};
#endif

#ifdef CONFIG_TOUCHSCREEN_COMPASS
static struct compass_ts_device_data compass_ts_device_data = {
	.use_interrupt	= 1,
#if (CONFIG_HZ == 1000)
	.normal_rate	= 600,
	.fast_rate	= 30,
#else
	.normal_rate	= 60,
	.fast_rate	= 3,
#endif
	.min_pressure	= 80,
#ifdef CONFIG_PM
	.interrupts_in_suspend	= 0,
#endif
};

static struct compass_pmic_device compass_ts_device = {
	.name	= "compass-ts",
	.id		= -1,
	.data	= &compass_ts_device_data,
};
#endif

#ifdef CONFIG_COMPASS_POWER
static struct compass_power_device_data leo_compass_power_dev_data;

static struct compass_pmic_device compass_power_device = {
	.name	= "compass-power",
	.id		= -1,
	.data	= &leo_compass_power_dev_data,
};
#endif

#ifdef CONFIG_COMPASS_CPU_ADJUSTER
static struct compass_pmic_device compass_cpu_adjuster_device = {
	.name	= "compass-cpu-adj",
	.id		= -1,
};
#endif

static struct compass_pmic_device compass_dr_power_device = {
        .name   = "compass-dr-power",
        .id             = -1,
};

static struct compass_pmic_device compass_usb_switcher_device = {
        .name   = "compass-usb-switcher",
        .id             = -1,
};

static irqreturn_t pmic_irq_handler(int irq, void *dev_id)
{
	struct compass_pmic_bus *bus = dev_id;

	bus->notify_irq(bus);
	return IRQ_HANDLED;
}


static int leo_pmic_bus_init(struct compass_pmic_bus *bus)
{
	int ret = 0;

	ret = gpio_request(GPIO_ntouch, "PMIC_nIRQ");
	if (ret) {
		printk(KERN_ERR "PMIC: failed to request GPIO for PMIC_nIRQ\n");
		return ret;
	}
	ret = gpio_direction_input(GPIO_ntouch);
	if (ret) {
		printk(KERN_ERR "PMIC: failed to set GPIO direction for PMIC_nIRQ\n");
		return ret;
	}

	ret = gpio_request(GPIO_PWREN_uP, "PMIC_PWREN_uP");
	if (ret) {
		printk(KERN_ERR "PMIC: failed to request GPIO for PMIC_nIRQ\n");
		return ret;
	}
	ret = gpio_direction_output(GPIO_PWREN_uP, 1);
	if (ret) {
		printk(KERN_ERR "PMIC: failed to set GPIO direction for PMIC_PWREN_uP\n");
		return ret;
	}

	//TODO: implement a gpio as interrupt setup function
	if (1) { //set up interrupt
	//set up GPIOA2
    BITSET(HwGPIOA->GPDAT, Hw2);      //0xF0401000 , set GPIOA2
	printk("HwGPIOA->GPDAT = 0x%X\n",HwGPIOA->GPDAT);

    BITCSET(HwGPIOA->GPFN0, HwPORTCFG_GPFN2_MASK ,HwPORTCFG_GPFN2(0)); //GPIOA2 in func0

	printk("HRwGPIOA->GPFN0 = 0x%X\n",HwGPIOA->GPFN0);
	BITCLR(HwGPIOA->GPEN, Hw2);              //set GPIOA2 as input mode
	printk("HRwGPIOA->GPEN = 0x%X\n",HwGPIOA->GPEN);
    BITCSET(HwGPIOA->GPPD0, 0x30, 0x10);      //0xF0401000 , set GPIOA2 pull-high (01)
    //BITCSET(HwGPIOA->GPPD0, 0x30, 0x0);      //0xF0401000 , set GPIOA2 no pull high/low (00)
    //BITCSET(HwGPIOA->GPPD0, 0x30, 0x20);      //0xF0401000 , set GPIOA2 pull low (10)
	printk("HwGPIOA->GPPD0 = 0x%X\n",HwGPIOA->GPPD0);

	//select GPIOA2 as EI10
	BITCSET(HwEINTSEL->EINTSEL2, HwEINTSEL2_EINT10_MASK, HwEINTSEL2_EINT10(SEL_GPIOA2)); //select EI10 as GPIOA2
	printk("HwEINTSEL->EINTSEL2=0x%X\n",HwEINTSEL->EINTSEL2);
    //Enable EI10
    BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));      //0xF0401000 , set enable EI10 interrupt
	printk("HwPIC->IEN0=0x%X\n",HwPIC->IEN0);
    BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));      //0xF0401018 , set EI10 as a nIRQ (0=FIQ)
	printk("HwPIC->SEL0=0x%X\n",HwPIC->SEL0);
	BITSET(HwPIC->POL0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));    //0xF0401038 , set EI10 as 0=low-active
	printk("HwPIC->POL0=0x%X\n",HwPIC->POL0);
    BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));    //0xF0401060 , set EI10 act as 0=edge-triggered (1=level-triggered)
	printk("HwPIC->MODE0=0x%X\n",HwPIC->MODE0);
    BITCLR(HwPIC->MODEA0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));    //0xF0401078 , set EI10 act as 0=single-edge-triggered (1=both-edge)
	printk("HwPIC->MODEA0=0x%X\n",HwPIC->MODEA0);
    BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(COMPASS_IRQ_NO));   //0xF0401100 , set EI10 passes interrupt to IRQ or FIQ
	printk("HwPIC->INTMSK0=0x%X\n",HwPIC->INTMSK0);
	}

	return ret;
}

static void leo_pmic_bus_ready(struct compass_pmic_bus *bus)
{
	int ret = 0;

#ifdef CONFIG_TOUCHSCREEN_COMPASS
	compass_ts_device_data.x_sample = 3;
	compass_ts_device_data.y_sample = 1;
	compass_ts_device_data.p_sample = 1;

	if (!compass_pmic_device_register(bus, &compass_ts_device)) {
		printk(KERN_INFO "compass: touchscreen registered\n");
	} else {
		printk(KERN_ERR "compass: error registering touchscreen\n");
	}
#endif
#ifdef CONFIG_BACKLIGHT_COMPASS
	if (!compass_pmic_device_register(bus, &compass_bl_device)) {
		printk(KERN_INFO "compass: backlight registered\n");
	} else {
		printk(KERN_ERR "compass: error registering backlight\n");
	}
#endif
#ifdef CONFIG_ADC_COMPASS
	if (!compass_pmic_device_register(bus, &compass_adc_device)) {
		printk(KERN_INFO "compass: ADC registered\n");
	} else {
		printk(KERN_ERR "compass: error registering ADC\n");
	}
#endif
#ifdef CONFIG_COMPASS_POWER
	if (!compass_pmic_device_register(bus, &compass_power_device)) {
		printk(KERN_INFO "compass: power registered\n");
	} else {
		printk(KERN_ERR "compass: error registering power\n");
	}
#endif
#ifdef CONFIG_COMPASS_CPU_ADJUSTER
	if (!compass_pmic_device_register(bus, &compass_cpu_adjuster_device)) {
		printk(KERN_INFO "compass: cpu adjuster registered\n");
	} else {
		printk(KERN_ERR "compass: error registering cpu adjuster\n");
	}
#endif
        if (!compass_pmic_device_register(bus, &compass_dr_power_device)) {
                printk(KERN_INFO "compass: Driver power  registered\n");
        } else {
                printk(KERN_ERR "compass: error registering Driver power\n");
        }
        if (!compass_pmic_device_register(bus, &compass_usb_switcher_device)) {
                printk(KERN_INFO "compass: usb switcher registered\n");
        } else {
                printk(KERN_ERR "compass: error registering usb switcher\n");
        }

	ret = request_irq( COMPASS_IRQ_NO , pmic_irq_handler,
		IRQF_TRIGGER_FALLING, "PMIC IRQ", bus);
	if (ret) {
		printk(KERN_ERR "PMIC: failed to request IRQ for PMIC\n");
		gpio_free(GPIO_ntouch);
	}
	else {
		printk(KERN_ERR "PMIC: request IRQ for PMIC successfully\n");
	}
}

struct compass_pmic_bus compass_pmic_bus = {
	.name		= "compass-pmic-bus",
	.id		= -1,
	.init		= leo_pmic_bus_init,
	.bus_ready	= leo_pmic_bus_ready,
	.ready      = 0,
};

static int __init leo_pmic_init(void)
{
	return compass_pmic_bus_register(&compass_pmic_bus);
}
subsys_initcall(leo_pmic_init);

