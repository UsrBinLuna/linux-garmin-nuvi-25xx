/*
 * compass_bl.c: Texas Instruments Compass PMIC Backlight Driver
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
#include <linux/err.h>
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/ctype.h>
#include <linux/backlight.h>
#include <linux/fb.h>
#include <linux/mfd/compass_pmic.h>

#define COMPASS_BL_ISINK_MASK		0xC0
#define COMPASS_BL_FREQ_MASK		0x30
#define COMPASS_BL_FREQ_OFFSET		4

#define COMPASS_BL_CUR_LEVEL_MASK	0x80
#define COMPASS_BL_PWM_OFF		0x7F
#define COMPASS_BL_INTENSITY_UNKNOWN	0x7E
#define COMPASS_BL_MAX_BRIGHTNESS	100
#define COMPASS_BL_MAX_INTENSITY	100

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

struct compass_bl_device {
	struct compass_pmic_device *dev;
	struct backlight_ops ops;
	struct backlight_device *bdev;
	int (*get_mach_intensity)(unsigned int brightness,
		unsigned int *intensity, unsigned int *level);
	unsigned freq:2;
	unsigned cur_level:1;
	unsigned enabled:1;
	unsigned intensity:7;
};
#define to_compass_bl_device(x) \
	((struct compass_bl_device *)(x)->private)
#define to_compass_bl_device_from_bdev(x) \
	(bl_get_data((x)))
#define to_compass_bl_device_from_dev(x) \
	(to_compass_bl_device(to_compass_pmic_device(x)))

static int compass_bl_write_wled_ctrl1(struct compass_pmic_device *dev,
		unsigned int enable, unsigned int freq)
{
	u8 reg_value;

	if (freq > COMPASS_BL_FREQ_MAX)
		return -EINVAL;

	reg_value = (freq << COMPASS_BL_FREQ_OFFSET) & COMPASS_BL_FREQ_MASK;
	if (enable)
		reg_value |= COMPASS_BL_ISINK_MASK;

	return dev->bus->write(dev, COMPASS_REG_WLED_CTRL1, reg_value);
}

static int compass_bl_write_wled_ctrl2(struct compass_pmic_device *dev,
		unsigned int intensity, unsigned int level)
{
	u8 reg_value = 0;

	if (level)
		reg_value |= COMPASS_BL_CUR_LEVEL_MASK;

	if (intensity > COMPASS_BL_MAX_INTENSITY)
		intensity = COMPASS_BL_MAX_INTENSITY;

	if (intensity == 0)
		reg_value |= COMPASS_BL_PWM_OFF;
	else
		reg_value |= intensity - 1;

	return dev->bus->write(dev, COMPASS_REG_WLED_CTRL2, reg_value);
}

static int compass_bl_read_intensity(struct compass_pmic_device *dev,
		unsigned int *intensity, unsigned int *level)
{
	int ret;
	unsigned int pwm;
	u8 reg_value;

	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL2, &reg_value);
	if (!ret) {
		*level = (reg_value & COMPASS_BL_CUR_LEVEL_MASK) ? 1 : 0;
		pwm = (reg_value & COMPASS_BL_PWM_OFF) + 1;
		if (pwm > COMPASS_BL_MAX_INTENSITY)
			*intensity = 0;
		else
			*intensity = pwm;
	}

	return ret;
}

static int compass_bl_set_intensity(struct compass_pmic_device *dev,
		unsigned int intensity, unsigned int level)
{
	struct compass_bl_device *bl = to_compass_bl_device(dev);
	int ret;

	level = (level) ? 1 : 0;
	if (intensity > COMPASS_BL_MAX_INTENSITY)
		intensity = COMPASS_BL_MAX_INTENSITY;

	ret = compass_bl_write_wled_ctrl2(bl->dev, intensity, level);
	if (!ret) {
		bl->cur_level = level;
		bl->intensity = intensity;
	}

	return ret;
}

static int compass_bl_read_power(struct compass_pmic_device *dev, int *enabled)
{
	int ret;
	u8 value;

	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL1, &value);
	if (!ret)
		*enabled = (value & COMPASS_BL_ISINK_MASK) ? 1 : 0;

	return ret;
}

int compass_bl_set_power(struct compass_pmic_device *dev, int enable)
{
	struct compass_bl_device *bl = to_compass_bl_device(dev);
	int ret;

	ret = compass_bl_write_wled_ctrl1(bl->dev, enable, bl->freq);
	if (!ret)
		bl->enabled = (enable) ? 1 : 0;

	return ret;
}
EXPORT_SYMBOL(compass_bl_set_power);

int compass_bl_set_brightness(struct compass_pmic_device *dev,
		unsigned int brightness)
{
	int ret = 0;
	struct compass_bl_device *bl = to_compass_bl_device(dev);
	unsigned int intensity, level;

	if (brightness > COMPASS_BL_MAX_BRIGHTNESS)
		brightness = COMPASS_BL_MAX_BRIGHTNESS;

	if (bl->get_mach_intensity) {
		ret = bl->get_mach_intensity(brightness,
			&intensity, &level);
		if (ret)
			return ret;
	} else {
		intensity = brightness;
		level = bl->cur_level;
	}

	if (intensity > COMPASS_BL_MAX_INTENSITY)
		intensity = COMPASS_BL_MAX_INTENSITY;
	level = (level) ? 1 : 0;

	if (bl->cur_level == level && bl->intensity == intensity)
		return 0;

	ret = compass_bl_set_intensity(dev, intensity, level);
	if (!ret)
		bl->bdev->props.brightness = brightness;

	return ret;
}
EXPORT_SYMBOL(compass_bl_set_brightness);

static ssize_t compass_bl_show_enable(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	int ret;
	u8 value;

	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL1, &value);
	if (ret < 0)
		return ret;

	return sprintf(buf, "%d\n", (value & COMPASS_BL_ISINK_MASK) ? 1 : 0);
}

static ssize_t compass_bl_store_enable(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long enable;
	int ret;
	u8 mask;

	if (strict_strtoul(buf, 10, &enable))
		return -EINVAL;

	if (enable != 0 && enable != 1)
		return -EINVAL;

	mask = COMPASS_BL_ISINK_MASK;

	if (enable)
		ret = dev->bus->set_bits(dev, COMPASS_REG_WLED_CTRL1, mask);
	else
		ret = dev->bus->clear_bits(dev, COMPASS_REG_WLED_CTRL1, mask);

	if (!ret)
		ret = count;

	return ret;
}
static DEVICE_ATTR(enable, 0644,
	compass_bl_show_enable, compass_bl_store_enable);

static ssize_t compass_bl_show_freq(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	int ret;
	int freq;
	u8 value;

	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL1, &value);
	if (ret < 0)
		return ret;

	freq = (value & COMPASS_BL_FREQ_MASK) >> COMPASS_BL_FREQ_OFFSET;
	return sprintf(buf, "%d\n", freq);
}

static ssize_t compass_bl_store_freq(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long freq;
	int ret;
	u8 value;

	if (strict_strtoul(buf, 10, &freq))
		return -EINVAL;

	if (freq > COMPASS_BL_FREQ_MAX)
		return -EINVAL;

	dev->bus->claim(dev);
	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL1, &value);
	if (!ret) {
		value &= ~COMPASS_BL_FREQ_MASK;
		value |= (freq << COMPASS_BL_FREQ_OFFSET)
			& COMPASS_BL_FREQ_MASK;
		ret = dev->bus->write(dev, COMPASS_REG_WLED_CTRL1, value);
	}
	dev->bus->release(dev);

	if (!ret) {
		to_compass_bl_device(dev)->freq = freq;
		ret = count;
	}

	return ret;
}
static DEVICE_ATTR(freq, 0644, compass_bl_show_freq, compass_bl_store_freq);

static ssize_t compass_bl_show_cur_level(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	int ret;
	u8 value;


	ret = dev->bus->read(dev, COMPASS_REG_WLED_CTRL2, &value);
	if (ret < 0)
		return ret;

	return sprintf(buf, "%d\n",
		(value & COMPASS_BL_CUR_LEVEL_MASK) ? 1 : 0);
}

static ssize_t compass_bl_store_cur_level(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long level;
	int ret;


	if (strict_strtoul(buf, 10, &level))
		return -EINVAL;

	if (level != 0 && level != 1)
		return -EINVAL;

	if (level)
		ret = dev->bus->set_bits(dev, COMPASS_REG_WLED_CTRL2,
			COMPASS_BL_CUR_LEVEL_MASK);
	else
		ret = dev->bus->clear_bits(dev, COMPASS_REG_WLED_CTRL2,
			COMPASS_BL_CUR_LEVEL_MASK);

	if (!ret) {
		to_compass_bl_device(dev)->cur_level = level;
		ret = count;
	}

	return ret;
}
static DEVICE_ATTR(cur_level, 0644,
	compass_bl_show_cur_level, compass_bl_store_cur_level);

static int compass_bl_get_brightness(struct backlight_device *bd)
{
	struct compass_bl_device *bl = to_compass_bl_device_from_bdev(bd);


	return (bl->enabled) ? bl->intensity : 0;
}

static int compass_bl_update_status(struct backlight_device *bd)
{
	int ret = 0;
	struct compass_bl_device *bl = to_compass_bl_device_from_bdev(bd);
	int enable;


	ret = compass_bl_set_brightness(bl->dev, bd->props.brightness);
	if (ret)
		return ret;

	enable = (bd->props.power == FB_BLANK_UNBLANK &&
		bd->props.fb_blank == FB_BLANK_UNBLANK);
	if (bl->enabled != enable)
		ret = compass_bl_set_power(bl->dev, enable);

	return ret;
}

static int __devinit compass_bl_probe(struct compass_pmic_device *dev)
{
	int ret = 0;
	struct backlight_device *bdev;
	struct compass_bl_device *bl;
	struct compass_bl_device_data *data = dev->data;
	int enabled = 0;
	unsigned int intensity = 0;
	unsigned int level = 0;


	if (!data) {
		printk(KERN_ERR "compass-bl: missing device data\n");
		return -EINVAL;
	}

	if (data->brightness > COMPASS_BL_MAX_BRIGHTNESS) {
		printk(KERN_ERR "compass-bl: invalid brightness\n");
		return -EINVAL;
	}

	bl = kzalloc(sizeof(struct compass_bl_device), GFP_KERNEL);
	if (unlikely(!bl))
		return -ENOMEM;

	bl->dev = dev;
	bl->ops.update_status = compass_bl_update_status;
	bl->ops.get_brightness = compass_bl_get_brightness;
	bl->ops.check_fb = data->check_fb;
	bl->get_mach_intensity = data->get_mach_intensity;
	bl->freq = data->freq;
	bl->intensity = COMPASS_BL_INTENSITY_UNKNOWN;

	bdev = backlight_device_register(dev_name(&dev->dev), &dev->dev,
		bl, &bl->ops);
	if (IS_ERR(bdev)) {
		kfree(bl);
		return PTR_ERR(bdev);
	}
	bl->bdev = bdev;

	/* setup access from the device to the backlight device */
	dev->private = bl;

	if (data->skip_init) {
		ret = compass_bl_read_power(bl->dev, &enabled);
		if (ret < 0)
			goto ERROR0;
		bl->enabled = enabled;

		ret = compass_bl_read_intensity(bl->dev, &intensity, &level);
		if (ret < 0)
			goto ERROR0;
		bl->intensity = intensity;
		bl->cur_level = level;

		bdev->props.brightness = compass_bl_get_brightness(bl->bdev);
	} else {
		bl->cur_level = data->cur_level;
		bdev->props.brightness = data->brightness;

		ret = compass_bl_set_brightness(bl->dev,
			bdev->props.brightness);
		if (ret)
			goto ERROR0;

		ret = compass_bl_set_power(bl->dev, data->enable);
		if (ret)
			goto ERROR0;
	}

	bdev->props.max_brightness = COMPASS_BL_MAX_BRIGHTNESS;
	bdev->props.power =
		(bl->enabled) ? FB_BLANK_UNBLANK : FB_BLANK_POWERDOWN;
	bdev->props.fb_blank = bdev->props.power;

	ret = device_create_file(&dev->dev, &dev_attr_enable);
	if (ret)
		goto ERROR0;
	ret = device_create_file(&dev->dev, &dev_attr_freq);
	if (ret)
		goto ERROR1;
	ret = device_create_file(&dev->dev, &dev_attr_cur_level);
	if (ret)
		goto ERROR2;

	printk(KERN_INFO "compass-bl: backlight initialized\n");
	return 0;

ERROR2:
	device_remove_file(&dev->dev, &dev_attr_freq);
ERROR1:
	device_remove_file(&dev->dev, &dev_attr_enable);
ERROR0:
	backlight_device_unregister(bl->bdev);
	kfree(bl);

	return ret;
}

static int __devexit compass_bl_remove(struct compass_pmic_device *dev)
{
	struct compass_bl_device *bl = to_compass_bl_device(dev);


	device_remove_file(&dev->dev, &dev_attr_cur_level);
	device_remove_file(&dev->dev, &dev_attr_freq);
	device_remove_file(&dev->dev, &dev_attr_enable);
	backlight_device_unregister(bl->bdev);
	kfree(bl);

	return 0;
}

#ifdef CONFIG_PM
static int compass_bl_suspend(struct compass_pmic_device *dev,
		pm_message_t state)
{

	compass_bl_set_power(dev, 0);

	return 0;
}

static int compass_bl_resume(struct compass_pmic_device *dev)
{
	struct compass_bl_device *bl = to_compass_bl_device(dev);
	int enable;


	compass_bl_set_intensity(dev, bl->intensity, bl->cur_level);

	enable = (bl->bdev->props.power == FB_BLANK_UNBLANK &&
		bl->bdev->props.fb_blank == FB_BLANK_UNBLANK);
	if (enable)
		compass_bl_set_power(bl->dev, enable);

	return 0;
}
#else
#define compass_bl_suspend	NULL
#define compass_bl_resume	NULL
#endif

static struct compass_pmic_driver compass_bl_driver = {
	.probe		= compass_bl_probe,
	.remove		= __devexit_p(compass_bl_remove),
	.suspend	= compass_bl_suspend,
	.resume		= compass_bl_resume,
	.driver		= {
		.name	= "compass-bl",
		.owner	= THIS_MODULE,
	},
};

static int __init compass_bl_init(void)
{

	return compass_pmic_driver_register(&compass_bl_driver);
}

static void __exit compass_bl_exit(void)
{
	compass_pmic_driver_unregister(&compass_bl_driver);
}

module_init(compass_bl_init);
module_exit(compass_bl_exit);

MODULE_DESCRIPTION("Compass PMIC Backlight Driver");
MODULE_LICENSE("GPL");
