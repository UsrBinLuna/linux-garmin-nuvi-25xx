/*
 * compass.c: Power Management Driver for Texas Instruments Compass PMIC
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
#include <linux/init.h>
#include <linux/string.h>
#include <linux/device.h>
#include <linux/platform_device.h>
#include <linux/i2c.h>
#include <linux/mfd/compass_pmic.h>

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

static unsigned short probe_i2c[] = {0, COMPASS_PMIC_I2C_ADDR, I2C_CLIENT_END};   /* { i2c_num, i2c_addr } */
static unsigned short dummy[] = {I2C_CLIENT_END};

static struct compass_pmic_bus *compass_bus;
static struct i2c_client_address_data addr_data = {
    .normal_i2c = dummy,
    .probe = probe_i2c,
    .ignore = dummy,
};

static struct i2c_driver compass_i2c_driver;
struct i2c_client *compass_i2c_client = NULL;

struct compass_pmic_bus_private {
	struct compass_pmic_bus *bus;
	int reserve_count;
	struct task_struct *owner;
	struct work_struct work;
	struct mutex mutex;
	struct i2c_client *client;
	u8 irq_mask;
};

static int __devinit compass_i2c_probe(struct i2c_adapter *adap, int addr, int kind)
{
	struct compass_pmic_bus *bus = NULL;
	int ret = 0;

    struct i2c_client *client;

    client = kzalloc(sizeof(*client), GFP_KERNEL);
    if (!client)
        return -ENOMEM;

    strcpy(client->name, "compass-pmic");
    client->flags = 0;
    client->addr = addr;
    client->adapter = adap;
    client->driver = &compass_i2c_driver;

    compass_i2c_client = client;


    ret = i2c_attach_client(client);
	if (ret < 0 ) {
		printk("compass: can not i2c_attach_client\n");
		return -ENODEV;
	}

	client->dev.platform_data = compass_bus;
	bus = client->dev.platform_data;
	if (bus == NULL) {
		printk(KERN_ERR "compass: missing I2C platform data\n");
		return -ENODEV;
	}

	if (bus->ready) {
		printk(KERN_ERR "compass: bus has already been initialized %d\n", bus->ready);
		return -EBUSY;
	}

	bus->private->client = client;
	i2c_set_clientdata(client, bus);

	/* clear the interrupt status by reading the interrupt register */
	ret = i2c_smbus_read_byte_data(client, COMPASS_REG_INT);
	if (ret < 0)
		goto ERROR0;
	/* setup the interrupt mask */
	ret = i2c_smbus_write_byte_data(client, COMPASS_REG_INT,
		bus->private->irq_mask);
	if (ret)
		goto ERROR0;
	if (bus->init) {
		ret = bus->init(bus);
		if (ret)
			goto ERROR0;
	}

	bus->ready = 1;
	dbg("compass: bus ready\n");
	if (bus->bus_ready)
		bus->bus_ready(bus);

ERROR0:
	if (ret) {
		printk(KERN_ERR "compass: bus init failed with %d\n", ret);
		i2c_set_clientdata(client, NULL);
	}

	return ret;
}

static int __devexit compass_i2c_remove(struct i2c_client *client)
{
	struct compass_pmic_bus *bus = i2c_get_clientdata(client);

	bus->ready = 0;
	bus->private->client = 0;
	i2c_set_clientdata(client, NULL);

	return 0;
}

static int compass_i2c_detach(struct i2c_client *client)
{
    i2c_detach_client(client);
    kfree(compass_i2c_client);
    return 0;
}

static int compass_i2c_attach(struct i2c_adapter *adap)
{
    if (!i2c_check_functionality(adap,
            I2C_FUNC_SMBUS_BYTE_DATA | I2C_FUNC_SMBUS_WORD_DATA))
        return -EINVAL;

    return i2c_probe(adap, &addr_data, compass_i2c_probe);
}


static struct i2c_driver compass_i2c_driver = {
	.driver = {
		.name = "compass-pmic",
        .owner = THIS_MODULE,
	},
    .id = 1,
    .attach_adapter = compass_i2c_attach,
    .detach_client = compass_i2c_detach,

};

static int __init compass_pmic_device_init(void)
{
	dbg("compass: adding i2c driver\n");
	return i2c_add_driver(&compass_i2c_driver);
}
device_initcall(compass_pmic_device_init);

static void compass_notify_irq(struct compass_pmic_bus *bus)
{
	if (bus->ready)
		queue_work(bus->workqueue, &bus->private->work);
}

static void compass_claim_bus(struct compass_pmic_device *dev)
{
	struct compass_pmic_bus_private *bus_private = dev->bus->private;

	if (bus_private->owner == current) {
		bus_private->reserve_count++;
	} else {
		mutex_lock(&bus_private->mutex);
		bus_private->reserve_count = 1;
		bus_private->owner = current;
	}
}

static void compass_release_bus(struct compass_pmic_device *dev)
{
	struct compass_pmic_bus_private *bus_private = dev->bus->private;

	--bus_private->reserve_count;
	if (bus_private->reserve_count == 0) {
		bus_private->owner = NULL;
		mutex_unlock(&bus_private->mutex);
	}
}

static inline int compass_device_access_ok(struct compass_pmic_device *dev)
{

	if (!dev->bus) {
		printk(KERN_ERR "compass: invalid bus access by device\n");
		return 0;
	}

	if (!dev->bus->ready) {
		printk(KERN_ERR "compass: device access when bus not ready\n");
		return 0;
	}

	return 1;
}

static int compass_read(struct compass_pmic_device *dev, u8 reg, u8 *val)
{
	int ret;

	/* do not allow generic reads from the interrupt register */
	if (reg == COMPASS_REG_INT) {
		printk(KERN_WARNING "%s: reads from the interrupt "
			"register prohibited\n", dev->name);
		return -EINVAL;
	}

	if (!compass_device_access_ok(dev))
		return -ENODEV;

	dev->bus->claim(dev);
	ret = i2c_smbus_read_byte_data(dev->bus->private->client, reg);
	dev->bus->release(dev);

	if (ret >= 0) {
		*val = (u8)ret;
		ret = 0;
	}
	return ret;
}

static int compass_read16(struct compass_pmic_device *dev, u8 reg, u16 *val)
{
	int ret;
	u16 wdata = 0;

	/* do not allow generic reads from the interrupt register */
	if (reg == COMPASS_REG_INT) {
		printk(KERN_WARNING "%s: reads from the interrupt "
			"register prohibited\n", dev->name);
		return -EINVAL;
	}

	if (!compass_device_access_ok(dev))
		return -ENODEV;

	dev->bus->claim(dev);
	// Use telechips i2c read_word api to decrease CPU usage
	ret = i2c_smbus_read_word_data(dev->bus->private->client, reg);
	dev->bus->release(dev);

	if (ret >= 0) {
		*val = (u16)ret;
		ret = 0;
	}
	return ret;
}

static int compass_write(struct compass_pmic_device *dev, u8 reg, u8 val)
{
	int ret;

	/* do not allow generic writes to the interrupt register */
	if (reg == COMPASS_REG_INT) {
		printk(KERN_WARNING "%s: writes to the interrupt "
			"register prohibited\n", dev->name);
		return -EINVAL;
	}

	if (!compass_device_access_ok(dev))
		return -ENODEV;

	dev->bus->claim(dev);
	ret = i2c_smbus_write_byte_data(dev->bus->private->client, reg, val);
	dev->bus->release(dev);
	return ret;
}

static int compass_clear_bits(struct compass_pmic_device *dev, u8 reg, u8 mask)
{
	int ret;
	u8 data;

	if (!compass_device_access_ok(dev))
		return -ENODEV;

	dev->bus->claim(dev);
	ret = dev->bus->read(dev, reg, &data);
	if (ret) {
		printk(KERN_ERR "compass: read from reg R%d failed\n", reg);
		goto ERROR0;
	}

	data &= ~mask;
	ret = dev->bus->write(dev, reg, data);
	if (ret)
		printk(KERN_ERR "compass: write to reg R%d failed\n", reg);
ERROR0:
	dev->bus->release(dev);
	return ret;
}

static int compass_set_bits(struct compass_pmic_device *dev, u8 reg, u8 mask)
{
	int ret;
	u8 data;

	if (!compass_device_access_ok(dev))
		return -ENODEV;

	dev->bus->claim(dev);
	ret = dev->bus->read(dev, reg, &data);
	if (ret) {
		printk(KERN_ERR "compass: read from reg R%d failed\n", reg);
		goto ERROR0;
	}

	data |= mask;
	ret = dev->bus->write(dev, reg, data);
	if (ret)
		printk(KERN_ERR "compass: write to reg R%d failed\n", reg);
ERROR0:
	dev->bus->release(dev);
	return ret;
}

static int compass_get_irq_mask(struct device *_dev, void *pdata)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	u8 *ptr_mask = (u8 *)pdata;
	*ptr_mask |= dev->irq_mask;
	return 0;
}

static int compass_update_irq_mask(struct compass_pmic_bus *bus)
{
	int ret = 0;
	u8 mask = 0;
	u8 irq_mask = 0;

	device_for_each_child(&bus->dev.dev, &irq_mask, compass_get_irq_mask);

	if (irq_mask & COMPASS_INT_PWR)
		mask |= COMPASS_INT_PWR_MASK;
	if (irq_mask & COMPASS_INT_PB_IN)
		mask |= COMPASS_INT_PB_IN_MASK;
	if (irq_mask & COMPASS_INT_TSC)
		mask |= COMPASS_INT_TSC_MASK;

	if (bus->private->irq_mask != mask) {
		if (bus->ready) {
			/* clear pending IRQs if all IRQs are masked off */
			if (bus->private->irq_mask == 0 || mask == 0)
				i2c_smbus_read_byte_data(bus->private->client,
					COMPASS_REG_INT);

			dbg("compass: updating irq mask 0x%02X\n", mask);
			ret = i2c_smbus_write_byte_data(bus->private->client,
				COMPASS_REG_INT, mask);
			if (!ret)
				bus->private->irq_mask = mask;
		} else {
			bus->private->irq_mask = mask;
		}
	}
	return ret;
}

static int compass_disable_irq(struct compass_pmic_device *dev,
		unsigned int irq)
{
	int ret;
	u8 mask;
	u8 old_mask;

	if (irq >= COMPASS_NUM_IRQ) {
		printk(KERN_ERR "%s: invalid irq (%d) to disable\n",
			dev->name, irq);
		return -EINVAL;
	}
	mask = 1 << irq;
	if ((dev->irq_mask & mask) == 0) {
		printk(KERN_WARNING "%s: irq (%d) is already disabled\n",
			dev->name, irq);
		return 0;
	}

	dev->bus->claim(dev);

	old_mask = dev->irq_mask; /* save the old mask in case of error */
	dev->irq_mask &= ~mask;

	ret = compass_update_irq_mask(dev->bus);
	if (ret)
		dev->irq_mask = old_mask;

	dev->bus->release(dev);
	return ret;
}

static int compass_enable_irq(struct compass_pmic_device *dev,
		unsigned int irq)
{
	int ret;
	u8 mask;
	u8 old_mask;

	if (irq >= COMPASS_NUM_IRQ) {
		printk(KERN_ERR "%s: invalid irq (%d) to enable\n",
			dev->name, irq);
		return -EINVAL;
	}
	mask = 1 << irq;
	if (dev->irq_mask & mask) {
		printk(KERN_WARNING "%s: irq (%d) is already enabled\n",
			dev->name, irq);
		return 0;
	}

	dev->bus->claim(dev);

	old_mask = dev->irq_mask; /* save the old mask in case of error */
	dev->irq_mask |= mask;

	ret = compass_update_irq_mask(dev->bus);
	if (ret)
		dev->irq_mask = old_mask;

	dev->bus->release(dev);
	return ret;
}

static int compass_drv_probe(struct device *_dev)
{

	struct compass_pmic_driver *drv = to_compass_pmic_driver(_dev->driver);
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	return drv->probe(dev);
}

static int compass_drv_remove(struct device *_dev)
{
	struct compass_pmic_driver *drv = to_compass_pmic_driver(_dev->driver);
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	return drv->remove(dev);
}

static void compass_drv_shutdown(struct device *_dev)
{
	struct compass_pmic_driver *drv = to_compass_pmic_driver(_dev->driver);
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	drv->shutdown(dev);
}

static int compass_drv_suspend(struct device *_dev, pm_message_t state)
{
	struct compass_pmic_driver *drv = to_compass_pmic_driver(_dev->driver);
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	return drv->suspend(dev, state);
}

static int compass_drv_resume(struct device *_dev)
{
	struct compass_pmic_driver *drv = to_compass_pmic_driver(_dev->driver);
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	return drv->resume(dev);
}

int compass_pmic_driver_register(struct compass_pmic_driver *drv)
{
	drv->driver.bus = &compass_pmic_bus_type;
	if (drv->probe)
		drv->driver.probe = compass_drv_probe;
	if (drv->remove)
		drv->driver.remove = compass_drv_remove;
	if (drv->shutdown)
		drv->driver.shutdown = compass_drv_shutdown;
	if (drv->suspend)
		drv->driver.suspend = compass_drv_suspend;
	if (drv->resume)
		drv->driver.resume = compass_drv_resume;

	return driver_register(&drv->driver);
}
EXPORT_SYMBOL(compass_pmic_driver_register);

void compass_pmic_driver_unregister(struct compass_pmic_driver *driver)
{
	driver_unregister(&driver->driver);
}
EXPORT_SYMBOL(compass_pmic_driver_unregister);

static void compass_pmic_device_release(struct device *pdev)
{
}

int compass_pmic_device_register(struct compass_pmic_bus *bus,
		struct compass_pmic_device *pdev)
{
	if (!bus->private) {
		printk(KERN_ERR "compass: device registered to invalid bus\n");
		return -ENODEV;
	}

	pdev->bus = bus;
	pdev->dev.bus = &compass_pmic_bus_type;
	pdev->dev.parent = &bus->dev.dev;
	pdev->dev.release = compass_pmic_device_release;

	if (pdev->id != -1)
		dev_set_name(&pdev->dev, "%s.%u", pdev->name, pdev->id);
	else
		dev_set_name(&pdev->dev, "%s", pdev->name);

	return device_register(&pdev->dev);
}
EXPORT_SYMBOL(compass_pmic_device_register);

void compass_pmic_device_unregister(struct compass_pmic_device *pdev)
{
	device_unregister(&pdev->dev);
}
EXPORT_SYMBOL(compass_pmic_device_unregister);

static int compass_pmic_device_callback(struct device *_dev, void *pdata)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	u8 reg_data = *(u8 *)pdata;
	if (dev->irq_handler) {
		if (dev->irq_mask & reg_data)
			dev->irq_handler(dev, reg_data);
	}

	return 0;
}

static void compass_work_handler(struct work_struct *work)
{
	struct compass_pmic_bus_private *bus_private =
		container_of(work, struct compass_pmic_bus_private, work);
	int error;
	u8 data;

	if (!bus_private->bus->ready)
		return;

	mutex_lock(&bus_private->mutex);
	error = i2c_smbus_read_byte_data(bus_private->client,
		COMPASS_REG_INT);
	mutex_unlock(&bus_private->mutex);

	if (error < 0) {
		printk(KERN_ERR "compass: failed to read IRQ (%d)\n", error);
		return;
	}
	data = (u8)error;
	dbg("compass: irq 0x%02X\n", data);

	error = device_for_each_child(&bus_private->bus->dev.dev, &data,
			compass_pmic_device_callback);

	if (error)
		printk(KERN_ERR "compass: IRQ handler error (%d)\n", error);
}

static int compass_pmic_bus_match(struct device *dev,
		struct device_driver *drv)
{
	struct compass_pmic_device *pdev = to_compass_pmic_device(dev);

	return (strcmp(pdev->name, drv->name) == 0);
}

static int compass_pmic_bus_suspend(struct device *dev, pm_message_t state)
{
	int ret = 0;

	if (dev->driver && dev->driver->suspend)
		ret = dev->driver->suspend(dev, state);

	return ret;
}

static int compass_pmic_bus_resume(struct device *dev)
{
	int ret = 0;

	if (dev->driver && dev->driver->resume)
		ret = dev->driver->resume(dev);

	return ret;
}

struct bus_type compass_pmic_bus_type = {
	.name		= "compass-pmic",
	.match		= compass_pmic_bus_match,
	.suspend	= compass_pmic_bus_suspend,
	.resume		= compass_pmic_bus_resume,
};
EXPORT_SYMBOL(compass_pmic_bus_type);

static int compass_pmic_bus_device_probe(struct platform_device *device)
{
	struct compass_pmic_bus *bus;
	struct compass_pmic_bus_private *bus_private;
	bus = to_compass_pmic_bus(device);
	if (bus == NULL) {
		printk("compass_pmic_bus_device_probe can not get bus\n");
	}
	compass_bus = bus;

	bus_private = kzalloc(sizeof(struct compass_pmic_bus_private),
			GFP_KERNEL);
	if (!bus_private)
		return -ENOMEM;

	bus_private->bus = bus;
	INIT_WORK(&bus_private->work, compass_work_handler);
	mutex_init(&bus_private->mutex);

	bus->workqueue = create_workqueue(bus->dev.name);
	if (!bus->workqueue) {
		printk(KERN_ERR "compass: error creating workqueue\n");
		kfree(bus_private);
		return -ENOMEM;
	}
	bus->notify_irq = compass_notify_irq;
	bus->claim = compass_claim_bus;
	bus->release = compass_release_bus;
	bus->read = compass_read;
	bus->read16 = compass_read16;
	bus->write = compass_write;
	bus->clear_bits = compass_clear_bits;
	bus->set_bits = compass_set_bits;
	bus->disable_irq = compass_disable_irq;
	bus->enable_irq = compass_enable_irq;
	bus->private = bus_private;

	return 0;
}

static int __exit compass_pmic_bus_device_remove(
		struct platform_device *device)
{
	struct compass_pmic_bus *bus = to_compass_pmic_bus(device);

	printk(KERN_ERR "compass: error the bus device was removed\n");

	destroy_workqueue(bus->workqueue);
	kfree(bus->private);

	return 0;
}

static struct platform_driver compass_pmic_bus_driver = {
	.probe	= compass_pmic_bus_device_probe,
	.remove = __exit_p(compass_pmic_bus_device_remove),
	.driver	= {
		.name	= "compass-pmic-bus",
	},
};

static int __init compass_pmic_bus_init(void)
{
	int error;

	printk(KERN_INFO "compass: bus initializing\n");
	error = platform_driver_register(&compass_pmic_bus_driver);
	if (error) {
		printk("compass: platform_driver_register failed\n");
		return error;
	}
	error = bus_register(&compass_pmic_bus_type);
	if (error) {
		printk("compass: bus_register failed\n");
		platform_driver_unregister(&compass_pmic_bus_driver);
		}

	return error;
}

subsys_initcall(compass_pmic_bus_init);

MODULE_DESCRIPTION("Compass PMIC Core Driver");
MODULE_LICENSE("GPL");

