/*
 * compass_adc.c: Texas Instruments Compass PMIC ADC Driver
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

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/mfd/compass_pmic.h>
#include <linux/adc.h>

#define COMPASS_ADC_DEFAULT_KISET 750

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

/*
 * ADC full scale input voltage in millivolts
 */
static const u16 compass_adc_vref[] =
{		/* ADC Channel                                   */
	3000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN1          */
	3000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN2          */
	3000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN3          */
	3000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN4          */
	2250,	/* COMPASS_ADCONFIG_INPUT_SELECT_TS_PIN          */
	2250,	/* COMPASS_ADCONFIG_INPUT_SELECT_BATTERY_CURRENT */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AC_PIN          */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_USB_PIN         */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_CHARGER_INPUT   */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_BAT_SENSE       */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN5          */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN6          */
	6000,	/* COMPASS_ADCONFIG_INPUT_SELECT_AD_IN7          */
	0,	/* COMPASS_ADCONFIG_INPUT_SELECT_INVALID         */
	3000,	/* COMPASS_ADCONFIG_INPUT_SELECT_TSC             */
};

static inline int compass_adc_input_valid(int input)
{
	return (input != COMPASS_ADCONFIG_INPUT_SELECT_INVALID
		&& input <= COMPASS_ADCONFIG_INPUT_SELECT_MAX_VALUE
		&& input >= 0);
}

static inline int compass_adc_custom_chnl(int chnl)
{
	return (chnl >= COMPASS_ADC_CHNL_CUSTOM_START);
}

static int compass_adc_chnl_to_input(struct compass_pmic_device *dev, int chnl)
{
	struct compass_adc_device_data *data = dev->data;
	int input;

	if (compass_adc_custom_chnl(chnl)) {
		if (data && data->mux_custom)
			input = data->mux_custom(chnl);
		else
			input = COMPASS_ADCONFIG_INPUT_SELECT_INVALID;
	} else {
		input = chnl;
	}
	return input;
}

static int compass_adc_convert_value(struct compass_pmic_device *dev, int chnl,
		int *value)
{
	struct compass_adc_device_data *data = dev->data;
	unsigned int adc_value;
	unsigned int vref;
	int input;

	if (*value < 0)
		return -EINVAL;

	if (compass_adc_custom_chnl(chnl))
		if (data && data->convert_value)
			return data->convert_value(chnl, value);

	input = compass_adc_chnl_to_input(dev, chnl);
	if (!compass_adc_input_valid(input))
		return -EINVAL;

	adc_value = *value;
	vref = compass_adc_vref[input];
	if (chnl == COMPASS_ADC_CHNL_BAT_CURRENT) {
		if (data->r_iset == 0)
			return -EINVAL;
		*value = (adc_value * data->k_iset) / data->r_iset;
	} else {
		*value = (adc_value * vref) / COMPASS_ADC_RESOLUTION;
	}
	return 0;
}

static int compass_adc_read(struct compass_pmic_device *dev, int chnl)
{
	int ret = 0;
	int tries = 5;
	int input = compass_adc_chnl_to_input(dev, chnl);
	u16 adc_result = 0;
	u8 reg;

	if (!compass_adc_input_valid(input))
		return -EINVAL;

	/* Enable the ADC */
	ret = dev->bus->write(dev, COMPASS_REG_ADCONFIG,
		COMPASS_ADCONFIG_AD_ENABLE |
		COMPASS_ADCONFIG_CONVERSION_START |
		input);
	if (ret)
		return ret;

	do {
		udelay(1);
		ret = dev->bus->read(dev, COMPASS_REG_ADCONFIG, &reg);
		if (ret)
			goto ERROR;
	} while (tries-- && (reg & COMPASS_ADCONFIG_END_OF_CONVERSION) == 0);

	if (tries) {
		ret = dev->bus->read16(dev, COMPASS_REG_ADRESULT_1,
			&adc_result);
	} else {
		printk(KERN_ERR "compass: ADC read timeout\n");
		ret = -EIO;
	}

ERROR:
	/* Disable the ADC */
	dev->bus->write(dev, COMPASS_REG_ADCONFIG, 0);
	if (!ret)
		ret = adc_result;
	return ret;
}

int compass_adc_read_channel(struct compass_pmic_device *dev, int chnl,
		int *value)
{
	int ret;

	dev->bus->claim(dev);
	ret = compass_adc_read(dev, chnl);
	dev->bus->release(dev);
	if (ret >= 0) {
		*value = ret;
		ret = compass_adc_convert_value(dev, chnl, value);
	}

	return ret;
}
EXPORT_SYMBOL(compass_adc_read_channel);

static int compass_adc_class_read_channel(struct adc_device *adev,
		struct adc_channel *chnl, int *value)
{
	struct compass_pmic_device *dev = adc_device_get_data(adev);
	int ret;

	dev->bus->claim(dev);
	ret = compass_adc_read(dev, chnl->id);
	dev->bus->release(dev);
	if (ret >= 0) {
		*value = ret;
		ret = 0;
	}

	return ret;
}

static int compass_adc_class_convert_value(struct adc_device *adev,
		struct adc_channel *chnl, int *value)
{
	struct compass_pmic_device *dev = adc_device_get_data(adev);

	return compass_adc_convert_value(dev, chnl->id, value);
}

static struct adc_channel compass_adc_chnl[] = {
	{
		.name = "ad_in1",
		.units = "mV",
		.max = 3000,
		.id = COMPASS_ADC_CHNL_AD_IN1,
	},
	{
		.name = "ad_in2",
		.units = "mV",
		.max = 3000,
		.id = COMPASS_ADC_CHNL_AD_IN2,
	},
	{
		.name = "ad_in3",
		.units = "mV",
		.max = 3000,
		.id = COMPASS_ADC_CHNL_AD_IN3,
	},
	{
		.name = "ad_in4",
		.units = "mV",
		.max = 3000,
		.id = COMPASS_ADC_CHNL_AD_IN4,
	},
	{
		.name = "ts",
		.units = "mV",
		.max = 2250,
		.id = COMPASS_ADC_CHNL_TS,
	},
	{
		.name = "battery_current",
		.units = "mA",
		.id = COMPASS_ADC_CHNL_BAT_CURRENT,
	},
	{
		.name = "ac",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_AC,
	},
	{
		.name = "usb",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_USB,
	},
	{
		.name = "charger",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_CHARGER,
	},
	{
		.name = "battery",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_BAT_SENSE,
	},
	{
		.name = "ad_in5",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_AD_IN5,
	},
	{
		.name = "ad_in6",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_AD_IN6,
	},
	{
		.name = "ad_in7",
		.units = "mV",
		.max = 6000,
		.id = COMPASS_ADC_CHNL_AD_IN7,
	},
	{
		.name = "touch_screen",
		.units = "mV",
		.max = 3000,
		.id = COMPASS_ADC_CHNL_TOUCH_SCREEN,
	},
};

static int __devinit compass_adc_probe(struct compass_pmic_device *dev)
{
	struct compass_adc_device_data *data = dev->data;
	struct adc_device *adev;
	int ret;
	int i, j;

	dbg("compass-adc: ADC probe\n");
	if (!data) {
		printk(KERN_ERR "compass-adc: missing device data\n");
		return -EINVAL;
	}

	if (data->num_custom_channels && !data->custom_channels) {
		printk(KERN_ERR "compass-adc: missing custom channel array\n");
		return -EINVAL;
	}

	if (!data->r_iset) {
		printk(KERN_ERR "compass-adc: r_iset is invalid\n");
		return -EINVAL;
	}

	if (!data->k_iset)
		data->k_iset = COMPASS_ADC_DEFAULT_KISET;

	adev = kzalloc(sizeof(struct adc_device), GFP_KERNEL);
	if (!adev)
		return -ENOMEM;

	dev->private = adev;
	adev->name = dev_name(&dev->dev);
	adev->read_channel = compass_adc_class_read_channel;
	adev->convert_value = compass_adc_class_convert_value;
	adc_device_set_data(adev, dev);
	ret = adc_device_register(adev, &dev->dev);
	if (ret)
		goto ERROR0;

	for (i = 0; i < ARRAY_SIZE(compass_adc_chnl); i++) {
		dbg("compass-adc: attempting to register %s\n",
			compass_adc_chnl[i].name);
		ret = adc_channel_register(adev, &compass_adc_chnl[i], 1);
		if (ret) {
			printk(KERN_ERR "compass-adc: failed to register "
				"ADC channel %s\n",
				compass_adc_chnl[i].name);
			goto ERROR1;
		}
	}

	for (j = 0; j < data->num_custom_channels; j++) {
		dbg("compass-adc: attempting to register %s\n",
			data->custom_channels[j].name);
		ret = adc_channel_register(adev, &data->custom_channels[j], 0);
		if (ret) {
			printk(KERN_ERR "compass-adc: failed to register "
				"ADC channel %s\n",
				data->custom_channels[j].name);
			goto ERROR2;
		}
	}

	printk(KERN_INFO "compass-adc: ADC initialized\n");
	return 0;

ERROR2:
	while (--j >= 0)
		adc_channel_unregister(&data->custom_channels[j]);
ERROR1:
	while (--i >= 0)
		adc_channel_unregister(&compass_adc_chnl[i]);

	adc_device_unregister(adev);
ERROR0:
	kfree(adev);

	return ret;
}

static int __devexit compass_adc_remove(struct compass_pmic_device *dev)
{
	struct compass_adc_device_data *data = dev->data;
	struct adc_device *adev = dev->private;
	size_t i;

	for (i = 0; i < data->num_custom_channels; i++)
		adc_channel_unregister(&data->custom_channels[i]);
	for (i = 0; i < ARRAY_SIZE(compass_adc_chnl); i++)
		adc_channel_unregister(&compass_adc_chnl[i]);

	adc_device_unregister(adev);
	kfree(adev);

	return 0;
}

static struct compass_pmic_driver compass_adc_driver = {
	.probe	= compass_adc_probe,
	.remove	= __devexit_p(compass_adc_remove),
	.driver		= {
		.name	= "compass-adc",
		.owner	= THIS_MODULE,
	},
};

static int __init compass_adc_init(void)
{
	return compass_pmic_driver_register(&compass_adc_driver);
}

static void __exit compass_adc_exit(void)
{
	compass_pmic_driver_unregister(&compass_adc_driver);
}

module_init(compass_adc_init);
module_exit(compass_adc_exit);

MODULE_AUTHOR("Kelvin Cheng");
MODULE_DESCRIPTION("Compass PMIC ADC Driver");
MODULE_LICENSE("GPL");
