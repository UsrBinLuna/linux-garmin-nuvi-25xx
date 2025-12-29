/*
 * adc.c: Analog-to-Digital Converter Class Driver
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

#include <linux/device.h>
#include <linux/module.h>
#include <linux/err.h>
#include <linux/adc.h>

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

static void adc_device_release(struct device *dev) { }
static struct class adc_device_class = {
	.name = "adc_device",
	.owner = THIS_MODULE,
	.dev_release = adc_device_release,
};

static ssize_t adc_channel_show_units(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct adc_channel *chnl = to_adc_channel(dev);
	return sprintf(buf, "%s\n", chnl->units);
}

static ssize_t adc_channel_show_min(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct adc_channel *chnl = to_adc_channel(dev);
	return sprintf(buf, "%d\n", chnl->min);
}

static ssize_t adc_channel_show_max(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	struct adc_channel *chnl = to_adc_channel(dev);
	return sprintf(buf, "%d\n", chnl->max);
}

static ssize_t adc_channel_show_raw_data(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int rc;
	struct adc_channel *chnl = to_adc_channel(dev);
	struct adc_device *adev = chnl->adev;
	int value;

	rc = adev->read_channel(adev, chnl, &value);
	if (rc)
		return rc;

	return sprintf(buf, "%d\n", value);
}

static ssize_t adc_channel_show_value(struct device *dev,
		struct device_attribute *attr, char *buf)
{
	int rc;
	struct adc_channel *chnl = to_adc_channel(dev);
	struct adc_device *adev = chnl->adev;
	int value;

	rc = adev->read_channel(adev, chnl, &value);
	if (!rc && adev->convert_value)
		rc = adev->convert_value(adev, chnl, &value);
	if (rc)
		return rc;

	return sprintf(buf, "%d\n", value);
}

static struct device_attribute adc_channel_attrs[] = {
	__ATTR(units, S_IRUGO, adc_channel_show_units, NULL),
	__ATTR(min, S_IRUGO, adc_channel_show_min, NULL),
	__ATTR(max, S_IRUGO, adc_channel_show_max, NULL),
	__ATTR(raw_data, S_IRUGO, adc_channel_show_raw_data, NULL),
	__ATTR(value, S_IRUGO, adc_channel_show_value, NULL),
	__ATTR_NULL,
};

static void adc_channel_release(struct device *dev) { }
static struct class adc_channel_class = {
	.name = "adc_channel",
	.owner = THIS_MODULE,
	.dev_release = adc_channel_release,
	.dev_attrs = adc_channel_attrs,
};

int adc_channel_register(struct adc_device *adev, struct adc_channel *chnl,
	int device_chnl)
{
	int rc;
	int i;

	if (!chnl->name)
		return -EINVAL;

	dbg("adc_channel_register: %s\n", chnl->name);
	chnl->adev = adev;
	chnl->dev.release = adc_channel_release;
	chnl->dev.parent = &adev->dev;
	if (!device_chnl)
		chnl->dev.class = &adc_channel_class;
	strlcpy(chnl->dev.bus_id, chnl->name, BUS_ID_SIZE);
	rc = device_register(&chnl->dev);
	if (rc)
		return rc;

	if (!chnl->dev.class) {
		for (i = 0; attr_name(adc_channel_attrs[i]); i++) {
			rc = device_create_file(&chnl->dev,
					&adc_channel_attrs[i]);
			if (rc)
				break;
		}
		if (rc) {
			for (i = i - 1; i >= 0; i--) {
				device_remove_file(&chnl->dev,
					&adc_channel_attrs[i]);
			}
			device_unregister(&chnl->dev);
			return rc;
		}
	}

	list_add_tail(&chnl->list, &adev->channel_head);
	return 0;
}
EXPORT_SYMBOL(adc_channel_register);

int adc_channel_unregister(struct adc_channel *chnl)
{
	int i;

	dbg("adc_channel_unregister: %s\n", chnl->name);
	list_del(&chnl->list);
	if (!chnl->dev.class) {
		for (i = 0; attr_name(adc_channel_attrs[i]); i++)
			device_remove_file(&chnl->dev, &adc_channel_attrs[i]);
	}
	device_unregister(&chnl->dev);
	return 0;
}
EXPORT_SYMBOL(adc_channel_unregister);

int adc_device_register(struct adc_device *adev, struct device *dev)
{
	if (!adev->read_channel)
		return -EINVAL;

	if (!adev->name)
		return -EINVAL;

	dbg("adc_device_register: %s\n", adev->name);
	INIT_LIST_HEAD(&adev->channel_head);
	adev->dev.class = &adc_device_class;
	adev->dev.parent = dev;
	strlcpy(adev->dev.bus_id, adev->name, BUS_ID_SIZE);

	return device_register(&adev->dev);
}
EXPORT_SYMBOL(adc_device_register);

void adc_device_unregister(struct adc_device *adev)
{
	struct adc_channel *chnl;
	struct adc_channel *tmp;

	dbg("adc_device_unregister: %s\n", adev->name);
	list_for_each_entry_safe(chnl, tmp, &adev->channel_head, list) {
		adc_channel_unregister(chnl);
	}
	device_unregister(&adev->dev);
}
EXPORT_SYMBOL(adc_device_unregister);

static int __init adc_class_init(void)
{
	int rc;
	dbg("adc_class_init\n");
	rc = class_register(&adc_device_class);
	if (rc)
		return rc;
	rc = class_register(&adc_channel_class);
	if (rc)
		class_unregister(&adc_device_class);

	return rc;
}

static void __exit adc_class_exit(void)
{
	dbg("adc_class_exit\n");
	class_unregister(&adc_channel_class);
	class_unregister(&adc_device_class);
}

/*
 * if this is compiled into the kernel, we need to ensure that the
 * class is registered before users of the class try to register ADCs
 */
postcore_initcall(adc_class_init);
module_exit(adc_class_exit);

MODULE_AUTHOR("Kelvin Cheng");
MODULE_DESCRIPTION("ADC Class Driver");
MODULE_LICENSE("GPL");

