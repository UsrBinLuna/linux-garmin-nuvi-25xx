/*
 * compass_ts.c: Texas Instruments Compass Touch Screen Driver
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
#include <linux/input.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/workqueue.h>
#include <linux/mfd/compass_pmic.h>

#if 0
#define dbg(format, arg...) printk("%s(%s:%d): " format "\n", __FILE__, __FUNCTION__, __LINE__, ## arg)
#else
#define dbg(format, arg...)
#endif

#define PRESSURE_THRESHOLD 500
#define TOUCH_COUNT_THRESHOLD 2
int touch_count = 0;  // It is for touch count of each IRQ

struct compass_ts_device {
	struct compass_pmic_device *dev;
	struct delayed_work dwork;
	struct input_dev *idev;
	int pressed;
	int use_count;
	int normal_delay;
	int fast_delay;
	int use_interrupt;
	u16 min_pressure;
	int x_sample;
	int y_sample;
	int p_sample;
};

#define to_compass_ts_device(x) \
	((struct compass_ts_device *)(x)->private)
#define to_compass_ts_device_from_work(x) \
	container_of(container_of((x), struct delayed_work, work), \
		struct compass_ts_device, dwork)
#define to_compass_ts_device_from_idev(x) \
	((struct compass_ts_device *) input_get_drvdata(x))

static inline int compass_ts_set_mode(struct compass_pmic_device *dev, int tscmode)
{
	return dev->bus->write(dev, COMPASS_REG_TSCMODE, tscmode);
}

static int compass_ts_input_open(struct input_dev *_dev)
{
	struct compass_ts_device *tsdev = input_get_drvdata(_dev);
	struct compass_pmic_device *dev = tsdev->dev;
	int ret = 0;

	dbg("compass-ts: input open\n");
	tsdev->use_count++;
	if (tsdev->use_interrupt) {
		ret = dev->bus->enable_irq(dev, COMPASS_IRQ_TSC);
		if (!ret)
			ret = compass_ts_set_mode(dev,
				COMPASS_TSCMODE_TSC_STANDBY);
		else
			printk("compass_ts_input_open enable_irq failed\n");
	}
	else
	{
		queue_delayed_work(dev->bus->workqueue, &tsdev->dwork, 0);
	}

	return ret;
}

static void compass_ts_input_close(struct input_dev *_dev)
{
	struct compass_ts_device *tsdev = input_get_drvdata(_dev);
	struct compass_pmic_device *dev = tsdev->dev;

	if (tsdev->use_interrupt)
		dev->bus->disable_irq(dev, COMPASS_IRQ_TSC);
	tsdev->use_count--;
	cancel_delayed_work(&tsdev->dwork);
	flush_workqueue(dev->bus->workqueue);
	dbg("compass-ts: input close\n");
}

static int compass_ts_read_adc(struct compass_pmic_device *dev)
{
	int ret = 0;
	int tries = 5;
	u16 adc_result = 0;
	u8 reg;

	/* Enable the ADC */
	ret = dev->bus->write(dev, COMPASS_REG_ADCONFIG,
		COMPASS_ADCONFIG_AD_ENABLE |
		COMPASS_ADCONFIG_CONVERSION_START |
		COMPASS_ADCONFIG_INPUT_SELECT_TSC);
	if (ret)
		return ret;

	do {
		udelay(1);
		ret = dev->bus->read(dev, COMPASS_REG_ADCONFIG, &reg);
		if (ret)
			goto ERROR;
	} while (--tries && (reg & COMPASS_ADCONFIG_END_OF_CONVERSION) == 0);

	if (tries) {
		ret = dev->bus->read16(dev, COMPASS_REG_ADRESULT_1,
			&adc_result);
	} else {
		printk(KERN_ERR "compass: touchscreen ADC read timeout\n");
		ret = -EIO;
	}

ERROR:
	/* Disable the ADC */
	dev->bus->write(dev, COMPASS_REG_ADCONFIG, 0);
	if (ret)
		return ret;
	else
		return adc_result;
}

int compass_ts_read_input(struct compass_pmic_device *dev, unsigned int tscmode)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	int ret = 0;

	if (tscmode > COMPASS_TSCMODE_MAX_VALUE)
		return -EINVAL;

	dev->bus->claim(dev);

	ret = compass_ts_set_mode(dev, (u8)tscmode);
	if (!ret)
		ret = compass_ts_read_adc(dev);

	/* set the mode back to standby so we get the next interrupt */
	if (tsdev->use_interrupt)
		compass_ts_set_mode(dev, COMPASS_TSCMODE_TSC_STANDBY);
	dev->bus->release(dev);

	return ret;
}
EXPORT_SYMBOL(compass_ts_read_input);

static u16 compass_ts_median_filter(int *val, int sample)
{
	int ret;
	int i;
	int j;
	int index;

	/* insertion sort */
	for (i = 0; i < sample; i++) {
		index = val[i];
	for (j = i; j > 0 && val[j-1] > index; j--)
		val[j] = val[j-1];
		val[j] = index;
	}

	/* Take the median... roughly :) */
	ret = (u16)val[sample / 2];

	return ret;
}

int compass_ts_read_raw_data(struct compass_pmic_device *dev,
	struct compass_ts_touch_raw_data *data)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	int ret = 0;
	int val[COMPASS_TS_MAX_SAMPLES];
	int i;

	if (!data)
		return -EINVAL;

	dev->bus->claim(dev);

	ret = compass_ts_set_mode(dev, COMPASS_TSCMODE_X_POSITION);
	if (ret)
		goto ERROR;
	for (i = 0; i < tsdev->x_sample; i++) {
		ret = compass_ts_read_adc(dev);
		if (ret < 0)
        	goto ERROR;
		val[i] = ret;
	}
	data->x = compass_ts_median_filter(&val[0], tsdev->x_sample);

	ret = compass_ts_set_mode(dev, COMPASS_TSCMODE_Y_POSITION);
	if (ret)
        goto ERROR;

	for (i = 0; i < tsdev->y_sample; i++) {
		ret = compass_ts_read_adc(dev);
		if (ret < 0)
	        goto ERROR;
		val[i] = ret;
	}
	data->y = compass_ts_median_filter(&val[0], tsdev->y_sample);

	ret = compass_ts_set_mode(dev, COMPASS_TSCMODE_PRESSURE);
	if (ret)
        goto ERROR;

	for (i = 0; i < tsdev->p_sample; i++) {
		ret = compass_ts_read_adc(dev);
		if (ret < 0)
        	goto ERROR;
		val[i] = ret;
	}
	data->pressure = compass_ts_median_filter(&val[0], tsdev->p_sample);

	ret = 0; /* return success at this point */
	dev->bus->release(dev);
	return ret;

ERROR:
	/* set the mode back to standby so we get the next interrupt */
	if (tsdev->use_interrupt)
		compass_ts_set_mode(dev, COMPASS_TSCMODE_TSC_STANDBY);
	dev->bus->release(dev);

	return ret;
}
EXPORT_SYMBOL(compass_ts_read_raw_data);

int compass_ts_pressed(struct compass_pmic_device *dev)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	int ret;

	ret = compass_ts_read_input(tsdev->dev, COMPASS_TSCMODE_PRESSURE);
	if (ret < 0)
		return ret;

	return ((u16)ret > tsdev->min_pressure);
}
EXPORT_SYMBOL(compass_ts_pressed);


static void compass_ts_read_touch(struct compass_ts_device *tsdev)
{
	struct compass_ts_touch_raw_data data;
	int pressed = 0;

	if (!compass_ts_read_raw_data(tsdev->dev, &data)) {
		pressed = (data.pressure > tsdev->min_pressure);
		dbg("pressed is %d, data.pressure = %d\n", pressed, data.pressure);
		if (pressed) {
			input_report_abs(tsdev->idev, ABS_X, data.x);
			input_report_abs(tsdev->idev, ABS_Y, data.y);
			dbg("pen down x=%d y=%d pressure=%d\n", data.x, data.y ,data.pressure);
			input_report_abs(tsdev->idev, ABS_PRESSURE, data.pressure);
			input_report_key(tsdev->idev, BTN_TOUCH, 1);
			input_sync(tsdev->idev);
		} else {
			if (tsdev->pressed) {
				input_report_abs(tsdev->idev, ABS_PRESSURE, 0);
				input_report_key(tsdev->idev, BTN_TOUCH, 0);
				input_sync(tsdev->idev);
			}
		}

		tsdev->pressed = pressed;
	}

	if (tsdev->use_interrupt) {
#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
		if (data.pressure > PRESSURE_THRESHOLD) {
			compass_power_enable_ac(tsdev->dev, 0);
			printk(KERN_ERR "compass pressure is abnormal, turn off AC power\n");
			if (tsdev->pressed) {
				input_report_abs(tsdev->idev, ABS_PRESSURE, 0);
				input_report_key(tsdev->idev, BTN_TOUCH, 0);
				input_sync(tsdev->idev);
			}
			compass_ts_set_mode(tsdev->dev, COMPASS_TSCMODE_TSC_STANDBY);
			return;
		}
#endif
		if (pressed) {
			if (touch_count > TOUCH_COUNT_THRESHOLD) {
				queue_delayed_work(tsdev->dev->bus->workqueue,
					&tsdev->dwork, tsdev->fast_delay);
			}
			else {
				/* Use smaller delay time of first two touch samples */
				queue_delayed_work(tsdev->dev->bus->workqueue,
					&tsdev->dwork, 3);
			}
		}
		else
			/* set the mode back to standby so we get the next interrupt */
			compass_ts_set_mode(tsdev->dev, COMPASS_TSCMODE_TSC_STANDBY);

	} else {
		int delay = pressed ? tsdev->fast_delay : tsdev->normal_delay;
		if (tsdev->use_count)
			queue_delayed_work(tsdev->dev->bus->workqueue,
				&tsdev->dwork, delay);
	}
}

static void compass_ts_irq_handler(struct compass_pmic_device *dev, u8 data)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	dbg("compass-ts: irq 0x%02X\n", data);
	/* Initial counter when new IRQ occurs */
	touch_count = 0;
	compass_ts_read_touch(tsdev);
}

static void compass_ts_work_handler(struct work_struct *work)
{
	struct compass_ts_device *tsdev = to_compass_ts_device_from_work(work);
	/* Increase touch counter */
	touch_count++;
	compass_ts_read_touch(tsdev);
}

static int __devinit compass_ts_probe(struct compass_pmic_device *dev)
{
	int ret;
	struct compass_ts_device *tsdev;
	struct input_dev *idev;
	struct compass_ts_device_data *data = dev->data;

	dbg("compass-ts: touchscreen probe\n");
	if (!data) {
		printk(KERN_ERR "compass-ts: missing device data\n");
		return -EINVAL;
	}

	if (data->normal_rate == 0 || data->normal_rate > 1000) {
		printk(KERN_ERR "compass-ts: invalid normal rate\n");
		return -EINVAL;
	}
	if (data->fast_rate == 0 || data->fast_rate > 1000) {
		printk(KERN_ERR "compass-ts: invalid fast rate\n");
		return -EINVAL;
	}

	tsdev = kzalloc(sizeof(struct compass_ts_device), GFP_KERNEL);
	if (!tsdev)
		return -ENOMEM;

	tsdev->dev = dev;
	INIT_DELAYED_WORK(&tsdev->dwork, compass_ts_work_handler);

	tsdev->pressed = 0;
	tsdev->use_count = 0;
	tsdev->normal_delay = data->normal_rate;
	tsdev->fast_delay = data->fast_rate;

	tsdev->use_interrupt = data->use_interrupt;
	tsdev->min_pressure = data->min_pressure;
	tsdev->x_sample = max(1, min(data->x_sample, COMPASS_TS_MAX_SAMPLES));
	tsdev->y_sample = max(1, min(data->y_sample, COMPASS_TS_MAX_SAMPLES));
	tsdev->p_sample = max(1, min(data->p_sample, COMPASS_TS_MAX_SAMPLES));

	/* setup access from the device to the touchscreen device */
	dev->private = tsdev;

	/* allocate and register the input device */
	idev = input_allocate_device();
	if (!idev) {
		kfree(tsdev);
		return -ENOMEM;
	}
	tsdev->idev = idev;

	idev->name = "Compass Touchscreen";
	idev->open = compass_ts_input_open;
	idev->close = compass_ts_input_close;
	idev->evbit[0] = BIT(EV_SYN) | BIT(EV_KEY) | BIT(EV_ABS);
	idev->keybit[BIT_WORD(BTN_TOUCH)] |= BIT_MASK(BTN_TOUCH);;
	idev->absbit[0] = BIT(ABS_X)|BIT(ABS_Y)|BIT(ABS_PRESSURE);
	input_set_abs_params(idev, ABS_X, 0, 480, 0, 0);
	input_set_abs_params(idev, ABS_Y, 0, 272, 0, 0);

	input_set_drvdata( idev ,tsdev);
	ret = input_register_device(idev);
	if (ret) {
		input_free_device(idev);
		kfree(tsdev);
		return ret;
	}

	if (tsdev->use_interrupt) {
		dbg("compass-ts: touchscreen using interrupt line\n");
		dev->irq_handler = compass_ts_irq_handler;
		compass_ts_set_mode(dev, COMPASS_TSCMODE_TSC_STANDBY);
	} else {
		dbg("compass-ts: touchscreen using polling\n");
		dev->irq_handler = NULL;
	}

	return 0;
}

static int __devexit compass_ts_remove(struct compass_pmic_device *_dev)
{
	struct compass_ts_device *dev = to_compass_ts_device(_dev);
	if (dev->idev)
		input_unregister_device(dev->idev);
	kfree(dev);

	return 0;
}

#ifdef CONFIG_PM
static int compass_ts_suspend(struct compass_pmic_device *dev,
       pm_message_t state)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	struct compass_ts_device_data *data = dev->data;
	int ret = 0;

	/* Disable TS interrupts from Compass if needed */
	if (!data->interrupts_in_suspend && tsdev->use_interrupt
		&& (tsdev->use_count > 0))
		ret = dev->bus->disable_irq(dev, COMPASS_IRQ_TSC);

	return ret;
}

static int compass_ts_resume(struct compass_pmic_device *dev)
{
	struct compass_ts_device *tsdev = to_compass_ts_device(dev);
	struct compass_ts_device_data *data = dev->data;
	int ret = 0;

	/* Enable TS interrupts from Compass if previously disabled */
	if (!data->interrupts_in_suspend && tsdev->use_interrupt
		&& (tsdev->use_count > 0))
		ret = dev->bus->enable_irq(dev, COMPASS_IRQ_TSC);

	return ret;
}
#else
#define compass_ts_resume  NULL
#define compass_ts_suspend NULL
#endif

static struct compass_pmic_driver compass_ts_driver = {
	.probe	= compass_ts_probe,
	.remove	= __devexit_p(compass_ts_remove),
	.driver		= {
		.name	= "compass-ts",
		.owner	= THIS_MODULE,
	},
	.suspend = compass_ts_suspend,
	.resume  = compass_ts_resume,
};

static int __init compass_ts_init(void)
{
	return compass_pmic_driver_register(&compass_ts_driver);
}

static void __exit compass_ts_exit(void)
{
	compass_pmic_driver_unregister(&compass_ts_driver);
}

module_init(compass_ts_init);
module_exit(compass_ts_exit);

MODULE_DESCRIPTION("Compass PMIC Touchscreen Input Driver");
MODULE_LICENSE("GPL");
