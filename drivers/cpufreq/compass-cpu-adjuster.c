/*
 * compass-cpu-adjuster.c: Texas Instruments Compass PMIC CPU Frequency Adjuster Driver
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Herman Mao (herman.mao@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/kernel.h>
#include <linux/err.h>
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/ctype.h>
#include <linux/cpufreq.h>
#include <linux/mfd/compass_pmic.h>

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

typedef enum
{
	POWER_NORMAL_USB = 0,
	POWER_BATTERY = 1,
	POWER_FAST_CHARGER = 2,
	POWER_AC = 3,
}tPS;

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

static int compass_cpu_adjuster_set_frequency(unsigned int target_freq)
{
	struct cpufreq_policy   *policy;
	int ret;

	policy = cpufreq_cpu_get(0);
	if (policy != NULL)
	{
		ret = cpufreq_driver_target(policy, target_freq, CPUFREQ_RELATION_H);
	}

	return ret;
}

static tPS compass_cpu_adjuster_examine_power_source(struct compass_pmic_device *pmic_dev)
{
	struct compass_pmic_device *pmic_power, *pmic_adc;
	struct device *parent_dev, *power_dev, *adc_dev;
	int     usb_source = 0, ac_source = 0, fast_charger = 0, usb_id = 0;
	int ret;
	tPS value = POWER_BATTERY;

	dbg("compass_cpu_adjuster_examine_power_source : enter\n");

	parent_dev = pmic_dev->dev.parent;

	power_dev = device_find_child(parent_dev, NULL, compass_pmic_match_power_callback);
	adc_dev = device_find_child(parent_dev, NULL, compass_pmic_match_adc_callback);

	pmic_power = to_compass_pmic_device(power_dev);
	pmic_adc = to_compass_pmic_device(adc_dev);

	/* Check power source */
	ac_source = compass_power_ac_valid(pmic_power);
	usb_source = compass_power_usb_valid(pmic_power);

	if (ac_source == 1)
	{
		/* Set AC input current to 2500mA */
		ret = compass_power_set_ac_cur_max(pmic_power, 2500);
	}

	if (usb_source == 1)
	{
		/* Delay some time to get resistor */
		msleep(200);
		ret = compass_adc_read_channel(pmic_adc, COMPASS_ADC_CHNL_AD_IN5, &usb_id);
		if ((usb_id <= 1532) && (usb_id >= 1232))
		{
			/* Use USB faster charger, set current to 1300mA */
			fast_charger = 1;
			ret = compass_power_set_usb_cur_max(pmic_power, 1300);
		}
		else
		{
			/* Use normal USB charger, set current to 500mA */
			fast_charger = 0;
			ret = compass_power_set_usb_cur_max(pmic_power, 500);
		}
	}

	if (ac_source == 1)
	{
		value = POWER_AC;
	}
	else if ((usb_source == 1) && (fast_charger == 1) )
	{
		value = POWER_FAST_CHARGER;
	}
	else if ((usb_source == 1)  && (fast_charger == 0))
	{
		value = POWER_NORMAL_USB;
	}
	else
	{
		value = POWER_BATTERY;
	}

	dbg("Power type is %d\n", value);
	return value;
}

static int compass_cpu_adjuster_start_change_frequency(struct compass_pmic_device *pmic_dev)
{
	struct compass_pmic_device *pmic_power;
	struct device *parent_dev, *power_dev;
	unsigned int target_freq, vdcdc3_value, current_freq;
	struct cpufreq_policy   *policy;
	int ret;
	tPS source;

	/* Get current CPU frequency */
	policy = cpufreq_cpu_get(0);
	current_freq = policy->cur;

	parent_dev = pmic_dev->dev.parent;

	power_dev = device_find_child(parent_dev, NULL, compass_pmic_match_power_callback);
	pmic_power = to_compass_pmic_device(power_dev);

	pmic_dev->irq_mask = pmic_power->irq_mask;
	source = compass_cpu_adjuster_examine_power_source(pmic_dev);

	if (source >= POWER_FAST_CHARGER)
	{
		/* USE fast charger or AC power, set 720MHz, VDCDC3 1.425V */
		target_freq = 720000;
		vdcdc3_value = 1425;
	}
	else if (source == POWER_BATTERY || source == POWER_NORMAL_USB)
	{
		/* Usb battery, clock 600MHz, VDCDC3 1.325V */
		target_freq = 600000;
		vdcdc3_value = 1325;
	}
	else
	{
		printk("Error power condition!\n");
	}

	/* Change VDCDC3_High value and CPU clock */
	ret = compass_power_set_dcdc3_high(pmic_power, vdcdc3_value);
	msleep(1);
	/* Changed VDCDC3 start */
	ret = compass_power_set_slew_go(pmic_power);
	msleep(5);
	if (current_freq != target_freq)
	{
		ret = compass_cpu_adjuster_set_frequency(target_freq);
		if (ret)
			printk("CPU clock adjust failed!\n");
	}

	return ret;
}

static void compass_cpu_adjuster_irq_handler(struct compass_pmic_device *dev, u8 data)
{
	int	value, ret;
	dbg("compass-cpu-adjuster : irq 0x%02X\n", data);

	value = data & 0x07;

	if (value)
	{
		/* Start to change CPU frequency */
		ret = compass_cpu_adjuster_start_change_frequency(dev);
	}
}

static int __devinit compass_cpu_adjuster_probe(struct compass_pmic_device *dev)
{
	int ret = 0;
	tPS source;

	/* Start to change CPU clock */
	ret = compass_cpu_adjuster_start_change_frequency(dev);
	if (ret)
	{
		printk("Change CPU clock failed!\n");
		return ret;
	}

	dev->irq_handler = compass_cpu_adjuster_irq_handler;

	printk("compass_cpu_adjuster initialed!\n");
	return ret;
}

static int __devexit compass_cpu_adjuster_remove(struct compass_pmic_device *dev)
{
	dbg("compass_cpu_adjuster : remove!\n");
	return 0;
}

static struct compass_pmic_driver compass_cpu_adjuster_driver = {
	.probe		= compass_cpu_adjuster_probe,
	.remove		= __devexit_p(compass_cpu_adjuster_remove),
	.driver		= {
		.name	= "compass-cpu-adj",
		.owner	= THIS_MODULE,
	},
};

static int __init compass_cpu_adjuster_init(void)
{

	return compass_pmic_driver_register(&compass_cpu_adjuster_driver);
}

static void __exit compass_cpu_adjuster_exit(void)
{
	compass_pmic_driver_unregister(&compass_cpu_adjuster_driver);
}

module_init(compass_cpu_adjuster_init);
module_exit(compass_cpu_adjuster_exit);

MODULE_DESCRIPTION("Compass PMIC CPU Frequency Adjuster Driver");
MODULE_LICENSE("GPL");
