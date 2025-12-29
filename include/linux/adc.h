/*
 * adc.h: Analog-to-Digital Converter Class Driver
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Jay Schroeder (jay.schroeder@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#ifndef _ADC_H_
#define _ADC_H_

#include <linux/device.h>

struct adc_channel {
	const char *name;	/* name of the channel */
	const char *units;	/* i.e., mV, mA, coordinate */
	int min;		/* optional minimum value */
	int max;		/* optional maximum value */
	int id;			/* optional driver specific ID or pin */

	struct adc_device *adev;	/* initialized by register */
	struct device dev;		/* initialized by register */

	/* private to ADC class */
	struct list_head list;
};
#define to_adc_channel(x) container_of((x), struct adc_channel, dev)

struct adc_device {
	const char *name;	/* name of the device */
	/*
	 * Callback for reading the ADC device's raw data. Return 0 on
	 * success, otherwise a negative error value. The raw data is returned
	 * in value to the caller.
	 */
	int (*read_channel)(struct adc_device *adev,
		struct adc_channel *chnl, int *value);
	/*
	 * Callback for converting the raw ADC data to a meaningful
	 * value (i.e., volts, amps, coordinates). Return 0 on success,
	 * otherwise a negative error value. The value to be converted is
	 * passed in through value and is returned in value to the caller.
	 */
	int (*convert_value)(struct adc_device *adev,
		struct adc_channel *chnl, int *value);

	struct device dev; /* initialized by register */

	/* private to ADC class */
	struct list_head channel_head;
};
#define to_adc_device(x) container_of((x), struct adc_device, dev)

int adc_channel_register(struct adc_device *adev, struct adc_channel *chnl,
	int device_chnl);
int adc_channel_unregister(struct adc_channel *chnl);

int adc_device_register(struct adc_device *adev, struct device *dev);
void adc_device_unregister(struct adc_device *adev);

static inline void *
adc_device_get_data(struct adc_device *adev)
{
	return dev_get_drvdata(&adev->dev);
}

static inline void
adc_device_set_data(struct adc_device *adev, void *data)
{
	dev_set_drvdata(&adev->dev, data);
}

static inline struct device *
adc_device_get_device(struct adc_device *adev)
{
	return adev->dev.parent;
}

#endif /* _ADC_H_ */

