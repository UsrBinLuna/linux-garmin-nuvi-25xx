/*
 * compass_power.c: Texas Instruments Compass PMIC Power Driver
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
#include <linux/ctype.h>
#include <linux/types.h>
#include <../nwfpe/fpa11.h>
#include <linux/power_supply.h>
#include <linux/platform_device.h>
#include <linux/gpio.h>
#include <linux/workqueue.h>
#include <mach/board-tccleo.h>
#include "../../arch/arm/mach-tcc92x/tcc_adc.h"
#ifdef CONFIG_COMPASS_POWER_TIMER
#include <linux/timer.h>
#endif

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

#define COMPASS_REG_PPATH1_USB_VALID          (1 << 7)
#define COMPASS_REG_PPATH1_AC_VALID	          (1 << 6)
#define COMPASS_REG_PPATH1_USB_EN             (1 << 5)
#define COMPASS_REG_PPATH1_AC_EN              (1 << 4)
#define COMPASS_REG_PPATH1_AC_CUR_MASK        (0x3 << 2)
#define COMPASS_REG_PPATH1_USB_CUR_MASK       (0x3 << 0)
#define COMPASS_REG_PPATH1_AC_CUR_OFFSET      2
#define COMPASS_REG_PPATH1_USB_CUR_OFFSET     0
#define COMPASS_REG_CHGCONFIG1_CHARGER_EN     (1 << 0)
#define COMPASS_REG_CHGCONFIG3_CHARGER_ACTIVE (1 << 1)

#define COMPASS_REG_DEFDCDCX_VOLTS_MASK       0x3F
#define COMPASS_REG_LDO_CTRL1_VOLTS_MASK      0x0F
#define COMPASS_REG_DEFSLEW_GO                (1 << 7)
static struct platform_device *compass_dr;
struct compass_power_attr {
	struct device_attribute dev_attr;
	u8 addr;
	u8 mask;
	u8 offset;
};

struct compass_pmic_device *work_dev;

struct workqueue_struct *compass_power_workqueue;
struct work_struct compass_power_work;

struct compass_power_private {
	int usb_power_valid_flag;
	int ac_power_valid_flag;
	int compass_access_ok;
#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
	int compass_ac_ok;
#endif
	struct power_supply usb;
	struct power_supply battery;
	struct power_supply ac;
};

typedef enum {
	CHARGER_BATTERY = 0,
	CHARGER_USB,
	CHARGER_AC
} charger_type_t;

#define to_compass_power_attr(x) \
	container_of((x), struct compass_power_attr, dev_attr)

#define PATTR_RW_SPECIAL(_name) { \
	.dev_attr = __ATTR(_name, S_IRUGO | S_IWUSR, \
		compass_power_##_name##_show, \
		compass_power_##_name##_store), \
}

#define PATTR_RO_SPECIAL(_name) { \
	.dev_attr = __ATTR(_name, S_IRUGO, \
		compass_power_##_name##_show, NULL), \
}

#define PATTR_RW(_name, _addr, _bsize, _offset) { \
	.dev_attr = __ATTR(_name, S_IRUGO | S_IWUSR, \
		compass_power_pattr_show, compass_power_pattr_store), \
	.addr = _addr, \
	.mask = ((1 << _bsize) - 1) << _offset, \
	.offset = _offset, \
}

#define PATTR_RO(_name, _addr, _bsize, _offset) { \
	.dev_attr = __ATTR(_name, S_IRUGO, \
		compass_power_pattr_show, NULL), \
	.addr = _addr, \
	.mask = ((1 << _bsize) - 1) << _offset, \
	.offset = _offset, \
}

#ifdef CONFIG_COMPASS_POWER_TIMER
struct timer_list compass_power_update_timer;
#endif

static enum power_supply_property compass_bat_props[] = {
	POWER_SUPPLY_PROP_STATUS,
	POWER_SUPPLY_PROP_HEALTH,
	POWER_SUPPLY_PROP_PRESENT,
	POWER_SUPPLY_PROP_TECHNOLOGY,
#ifdef CONFIG_ADC_COMPASS
	//read battery infomation from compass-adc driver
	//this is a requirement by android battery service
	POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_TEMP,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
#endif
};

static enum power_supply_property compass_ac_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
};

static enum power_supply_property compass_usb_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
};

static int compass_ac_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val);
static int compass_usb_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val);
static int compass_bat_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val);

static int compass_power_setup_max_curr_limit(struct compass_pmic_device *dev);

static struct power_supply compass_power_supplies[] = {
	{
		.name = "battery",
		.type = POWER_SUPPLY_TYPE_BATTERY,
		.properties = compass_bat_props,
		.num_properties = ARRAY_SIZE(compass_bat_props),
		.get_property = compass_bat_get_prop,
	},
	{
		.name = "usb",
		.type = POWER_SUPPLY_TYPE_USB,
		.properties = compass_usb_props,
		.num_properties = ARRAY_SIZE(compass_usb_props),
		.get_property = compass_usb_get_prop,
	},
	{
		.name = "ac",
		.type = POWER_SUPPLY_TYPE_MAINS,
		.properties = compass_ac_props,
		.num_properties = ARRAY_SIZE(compass_ac_props),
		.get_property = compass_ac_get_prop,
	},
};

#ifdef CONFIG_GARMIN_GTM
extern int gtm_change_status(void);
#endif

#ifdef CONFIG_ADC_COMPASS

#define hwm_COMPASS_INTBAT_VMIN_SHUTDN_DFLT_MV      3500	/* Compass battery empty voltage shutdown */
#define hwm_COMPASS_INTBAT_CAPACITY_CURVE_CUTOFF    3740	/* Compass cutoff for curve to calculate battery capacity */
#define hwm_COMPASS_INTBAT_CAPACITY_CURVE_MAX	    4000	/* Compass battery max voltage to calculate battery capacity */
/*--------------------------------------------------------------------------------------------
Convert to degrees C

NOTE: It uses a 5th order polynomial line fit from that data.
The data is valid for temps from -40C to 125C

T=temperature V=voltage .
T= -4.941174822064750e-014 * V^5 +  2.705866622537871e-010 * V^4 -5.897210996793037e-007 * V^3 \
   + 6.427881786154730e-004 * V^2 -4.097690041594228e-001 * V + 1.732602780186611e+002

use IEEE-754 Floating-Point
----------------------------------------------------------------------------------------------*/

int compass_intbat_temperature( int volt )
{
	float64 a = 0xBD2BD0FBBF5079D8ll;
	float64 b = 0x3DF29835FDC5ADA7ll;
	float64 c = 0xBEA3C9AA6998955All;
	float64 d = 0x3F4510191A4AD66Fll;
	float64 e = 0xBFDA39A7C5F1DE8Fll;
	float64 f = 0x4065A8543291408Cll;

	float64 x, ret;
	struct roundingData round;

	round.mode = 0;
	round.precision = 64;
	round.exception = 0;
	x = int32_to_float64(volt);
	ret = float64_add(&round, float64_mul(&round, a,   x),b);
	ret = float64_add(&round, float64_mul(&round, ret, x),c);
	ret = float64_add(&round, float64_mul(&round, ret, x),d);
	ret = float64_add(&round, float64_mul(&round, ret, x),e);
	ret = float64_add(&round, float64_mul(&round, ret, x),f);

	return float64_to_int32(&round, ret);
}

int compass_intbat_capacity_low_curve( int volt )
{
	float64 a = 0xBDE0BA6E2602BD80ll;
	float64 b = 0x3EC2099C4A263039ll;
	float64 c = 0xBF8F19539A9F727Ell;
	float64 d = 0x404ACABA0EE2AA02ll;
	float64 e = 0xC0F710FDDB653875ll;
	float64 f = 0x418FC0DC0CFC9A35ll;
	float64 x, ret;
	struct roundingData round;

	round.mode = 0;
	round.precision = 64;
	round.exception = 0;
	x = int32_to_float64(volt);
	ret = float64_add(&round, float64_mul(&round, a,   x),b);
	ret = float64_add(&round, float64_mul(&round, ret, x),c);
	ret = float64_add(&round, float64_mul(&round, ret, x),d);
	ret = float64_add(&round, float64_mul(&round, ret, x),e);
	ret = float64_add(&round, float64_mul(&round, ret, x),f);

	return float64_to_int32(&round, ret);
}

static int compass_intbat_capacity_high_curve( int volt )
{
	float64 a = 0xBE3AA425C0F39642ll;
	float64 b = 0x3F1916A78919236Dll;
	float64 c = 0xBFE1B99EC7B3C69Cll;
	float64 d = 0x409645AA127F6380ll;
	float64 e = 0xC134FFCF144C269Fll;
	float64 x, ret;
	struct roundingData round;

	round.mode = 0;
	round.precision = 64;
	round.exception = 0;
	x = int32_to_float64(volt);
	ret = float64_add(&round, float64_mul(&round, a,   x),b);
	ret = float64_add(&round, float64_mul(&round, ret, x),c);
	ret = float64_add(&round, float64_mul(&round, ret, x),d);
	ret = float64_add(&round, float64_mul(&round, ret, x),e);

	return float64_to_int32(&round, ret);
}

int compass_batt_vol_to_percent(int batt_volt)
{
	int val=0;

	if (batt_volt > hwm_COMPASS_INTBAT_CAPACITY_CURVE_MAX) {
		val = 100;
	}
	else if ( batt_volt < hwm_COMPASS_INTBAT_VMIN_SHUTDN_DFLT_MV ) {
		val = 0;
	}
	else if (batt_volt < hwm_COMPASS_INTBAT_CAPACITY_CURVE_CUTOFF ) {
		val = compass_intbat_capacity_low_curve( batt_volt );
	}
	else {
		val = compass_intbat_capacity_high_curve( batt_volt );
		if (val > 100) {
			val = 100;
		}
	}
	return val;

}

static int compass_pmic_match_adc_callback(struct device *_dev, void *pdata)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	return !strncmp(dev->name, "compass-adc", 11);
}
#endif

int compass_power_usb_valid(struct compass_pmic_device *dev)
{
	struct compass_power_private *pdata = dev->private;
	int ret;
	u8 reg;

	if (pdata->compass_access_ok) {
		ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
		if (ret)
			return ret;
		else
			return (reg & COMPASS_REG_PPATH1_USB_VALID) ? 1 : 0;
	} else {
		printk(KERN_INFO "Compass Power: Trying to access Compass "
			"when suspended, returning cached usb_valid flag\n");
		return pdata->usb_power_valid_flag;
	}
}
EXPORT_SYMBOL(compass_power_usb_valid);

static void compass_select(unsigned int selected)
{
    /* dummy */
}

static void compass_conv(unsigned d0, unsigned d1)
{
    /* dummy */
}

static int get_ext_id(void)
{
	int ext_id = 0;
#ifdef CONFIG_ARCH_TCC92X
	struct tcc_adc_client *client;
        client = tcc_adc_register(&compass_dr, compass_select, compass_conv, 0);
        ext_id = tcc_adc_start(client, 0, 0)   * 3300 / 1024;
#endif
	return ext_id;
}

static int get_drm_id(void)
{
	int drm_id = 0;
#ifdef CONFIG_ARCH_TCC92X
	struct tcc_adc_client *client;
        client = tcc_adc_register(&compass_dr, compass_select, compass_conv, 0);
        drm_id = tcc_adc_start(client, 3, 0)   * 3300 / 1024;
#endif
	return drm_id;
}

int compass_power_ac_valid(struct compass_pmic_device *dev)
{
	struct compass_power_private *pdata = dev->private;
	int ret;
	u8 reg;

	if (pdata->compass_access_ok) {
		ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
		if (ret)
			return ret;
		else
			return (reg & COMPASS_REG_PPATH1_AC_VALID) ? 1 : 0;
	} else {
		printk(KERN_INFO "Compass Power: Trying to access Compass "
			"when suspended, returning cached ac_valid flag\n");
		return pdata->ac_power_valid_flag;
	}
}
EXPORT_SYMBOL(compass_power_ac_valid);

int compass_power_usb_enabled(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		return ret;

	return (reg & COMPASS_REG_PPATH1_USB_EN) ? 1 : 0;
}
EXPORT_SYMBOL(compass_power_usb_enabled);

int compass_power_ac_enabled(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		return ret;

	return (reg & COMPASS_REG_PPATH1_AC_EN) ? 1 : 0;
}
EXPORT_SYMBOL(compass_power_ac_enabled);

int compass_power_enable_usb(struct compass_pmic_device *dev, int enable)
{
	int ret = 0;
	u8 mask = COMPASS_REG_PPATH1_USB_EN;

	if (enable)
		ret = dev->bus->set_bits(dev, COMPASS_REG_PPATH1, mask);
	else
		ret = dev->bus->clear_bits(dev, COMPASS_REG_PPATH1, mask);

	return ret;
}
EXPORT_SYMBOL(compass_power_enable_usb);

int compass_power_enable_ac(struct compass_pmic_device *dev, int enable)
{
	int ret = 0;
	u8 mask = COMPASS_REG_PPATH1_AC_EN;

	if (enable)
		ret = dev->bus->set_bits(dev, COMPASS_REG_PPATH1, mask);
	else
		ret = dev->bus->clear_bits(dev, COMPASS_REG_PPATH1, mask);

	return ret;
}
EXPORT_SYMBOL(compass_power_enable_ac);

int compass_power_usb_cur_max(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;
	u8 mask = COMPASS_REG_PPATH1_USB_CUR_MASK;
	u8 offset = COMPASS_REG_PPATH1_USB_CUR_OFFSET;

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		goto ERROR;

	switch ((reg & mask) >> offset) {
	case 0:
		ret = 100; /* 100 mA max */
		break;
	case 1:
		ret = 500; /* 500 mA max */
		break;
	case 2:
		ret = 800; /* 800 mA max */
		break;
	case 3:
		ret = 1300; /* 1300 mA max */
		break;
	default:
		printk(KERN_WARNING
			"compass-power: invalid reg value (0x%X)\n", reg);
		ret = -EIO;
		break;
	}
ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_usb_cur_max);

int compass_power_ac_cur_max(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;
	u8 mask = COMPASS_REG_PPATH1_AC_CUR_MASK;
	u8 offset = COMPASS_REG_PPATH1_AC_CUR_OFFSET;

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		goto ERROR;

	switch ((reg & mask) >> offset) {
	case 0:
		ret = 100; /* 100 mA max */
		break;
	case 1:
		ret = 500; /* 500 mA max */
		break;
	case 2:
		ret = 1300; /* 1300 mA max */
		break;
	case 3:
		ret = 2500; /* 2500 mA max */
		break;
	default:
		printk(KERN_WARNING
			"compass-power: invalid reg value (0x%X)\n", reg);
		ret = -EIO;
		break;
	}
ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_ac_cur_max);

int compass_power_set_usb_cur_max(struct compass_pmic_device *dev, int mamps)
{
	int ret = 0;
	u8 reg;
	u8 value;
	u8 mask = COMPASS_REG_PPATH1_USB_CUR_MASK;
	u8 offset = COMPASS_REG_PPATH1_USB_CUR_OFFSET;

	if (mamps < 500)
		value = 0;
	else if (mamps < 800)
		value = 1;
	else if (mamps < 1300)
		value = 2;
	else
		value = 3;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= (value << offset);

	ret = dev->bus->write(dev, COMPASS_REG_PPATH1, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_usb_cur_max);

int compass_power_set_ac_cur_max(struct compass_pmic_device *dev, int mamps)
{
	int ret = 0;
	u8 reg;
	u8 value;
	u8 mask = COMPASS_REG_PPATH1_AC_CUR_MASK;
	u8 offset = COMPASS_REG_PPATH1_AC_CUR_OFFSET;

	if (mamps < 500)
		value = 0;
	else if (mamps < 1300)
		value = 1;
	else if (mamps < 2500)
		value = 2;
	else
		value = 3;

#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
	if (((struct compass_power_private *)dev->private)->compass_ac_ok == 0)
		value = 0;
#endif

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_PPATH1, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= (value << offset);

	ret = dev->bus->write(dev, COMPASS_REG_PPATH1, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_ac_cur_max);

#ifdef CONFIG_COMPASS_POWER_CHARGER
int compass_power_enable_charger(struct compass_pmic_device *dev, int enable)
{
	int ret = 0;
	u8 mask = COMPASS_REG_CHGCONFIG1_CHARGER_EN;

	if (enable)
		ret = dev->bus->set_bits(dev, COMPASS_REG_CHGCONFIG1, mask);
	else
		ret = dev->bus->clear_bits(dev, COMPASS_REG_CHGCONFIG1, mask);

	return ret;
}
EXPORT_SYMBOL(compass_power_enable_charger);

int compass_power_charger_enabled(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;

	ret = dev->bus->read(dev, COMPASS_REG_CHGCONFIG1, &reg);
	if (ret)
		goto ERROR;

	return (reg & COMPASS_REG_CHGCONFIG1_CHARGER_EN) ? 1 : 0;
ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_charger_enabled);

int compass_power_charger_active(struct compass_pmic_device *dev)
{
	int ret;
	u8 reg;

	ret = dev->bus->read(dev, COMPASS_REG_CHGCONFIG3, &reg);
	if (ret)
		goto ERROR;

	return (reg & COMPASS_REG_CHGCONFIG3_CHARGER_ACTIVE) ? 1 : 0;
ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_charger_active);
#endif /* ifdef CONFIG_COMPASS_POWER_CHARGER */

#ifdef CONFIG_COMPASS_POWER_REGULATOR
static inline u8 compass_power_mvolts_to_dcdc_val(int mvolts)
{
	u8 ret;

	if (mvolts <= 725)
		ret = 0;
	else if (mvolts <= 1500)
		ret = (mvolts - 725) / 25;
	else if (mvolts <= 2900)
		ret = ((mvolts - 1500) / 50) + 31;
	else if (mvolts <= 3300)
		ret = ((mvolts - 2900) / 100) + 59;
	else
		ret = 63;

	return ret;
}

static inline int compass_power_dcdc_val_to_mvolts(u8 val)
{
	int ret;

	if (val < 31)
		ret = val * 25 + 725;
	else if (val < 59)
		ret = (val - 31) * 50 + 1500;
	else
		ret = (val - 59) * 100 + 2900;

	return ret;
}

static const int compass_power_ldo_mvolts[] = {
	1000, 1100, 1200, 1250, 1300, 1350, 1400, 1500,
	1600, 1800, 2500, 2750, 2800, 3000, 3100, 3300,
};

static inline u8 compass_power_mvolts_to_ldo_val(int mvolts)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(compass_power_ldo_mvolts); i++) {
		if (mvolts < compass_power_ldo_mvolts[i])
			break;
	}

	return (i > 0) ? i - 1 : 0;
}

static inline int compass_power_ldo_val_to_mvolts(u8 val)
{
	return compass_power_ldo_mvolts[val];
}

int compass_power_set_dcdc1(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC1, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFDCDC1, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_dcdc1);

int compass_power_get_dcdc1(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC1, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_dcdc1);

int compass_power_set_dcdc2_low(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC2_LOW, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFDCDC2_LOW, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_dcdc2_low);

int compass_power_get_dcdc2_low(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC2_LOW, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_dcdc2_low);

int compass_power_set_dcdc2_high(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC2_HIGH, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFDCDC2_HIGH, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_dcdc2_high);

int compass_power_get_dcdc2_high(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC2_HIGH, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_dcdc2_high);

int compass_power_set_dcdc3_low(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC3_LOW, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFDCDC3_LOW, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_dcdc3_low);

int compass_power_get_dcdc3_low(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC3_LOW, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_dcdc3_low);

int compass_power_set_dcdc3_high(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC3_HIGH, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFDCDC3_HIGH, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_dcdc3_high);

int compass_power_get_dcdc3_high(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFDCDC3_HIGH, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_dcdc3_high);

int compass_power_set_ldo1(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_ldo_val(mvolts);
	u8 mask = COMPASS_REG_LDO_CTRL1_VOLTS_MASK;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_LDO_CTRL1, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_LDO_CTRL1, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_ldo1);

int compass_power_get_ldo1(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_LDO_CTRL1_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_LDO_CTRL1, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_ldo_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_ldo1);

int compass_power_set_ldo2(struct compass_pmic_device *dev, int mvolts)
{
	int ret = 0;
	u8 reg;
	u8 value = compass_power_mvolts_to_dcdc_val(mvolts);
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	if (value < 7)
		value = 7;

	dev->bus->claim(dev);

	ret = dev->bus->read(dev, COMPASS_REG_DEFLDO2, &reg);
	if (ret)
		goto ERROR;

	reg &= ~mask;
	reg |= value;

	ret = dev->bus->write(dev, COMPASS_REG_DEFLDO2, reg);

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_ldo2);

int compass_power_get_ldo2(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;
	u8 mask = COMPASS_REG_DEFDCDCX_VOLTS_MASK;

	ret = dev->bus->read(dev, COMPASS_REG_DEFLDO2, &reg);
	if (ret)
		goto ERROR;

	ret = compass_power_dcdc_val_to_mvolts(reg & mask);

ERROR:
	return ret;
}
EXPORT_SYMBOL(compass_power_get_ldo2);

int compass_power_set_slew_go(struct compass_pmic_device *dev)
{
	int ret = 0;
	u8 reg;

	ret = dev->bus->read(dev, COMPASS_REG_DEFSLEW, &reg);
	if (ret)
		goto ERROR;

	reg |= COMPASS_REG_DEFSLEW_GO;
	ret = dev->bus->write(dev, COMPASS_REG_DEFSLEW, reg);
	if (ret)
		goto ERROR;

ERROR:
	dev->bus->release(dev);
	return ret;
}
EXPORT_SYMBOL(compass_power_set_slew_go);

static ssize_t compass_power_dcdc1_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_dcdc1(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_dcdc1_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_dcdc1(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_dcdc2_low_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_dcdc2_low(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_dcdc2_low_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_dcdc2_low(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_dcdc2_high_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_dcdc2_high(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_dcdc2_high_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_dcdc2_high(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_dcdc3_low_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_dcdc3_low(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_dcdc3_low_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_dcdc3_low(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_dcdc3_high_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_dcdc3_high(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_dcdc3_high_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_dcdc3_high(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_ldo1_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_ldo1(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_ldo1_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_ldo1(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_ldo2_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_get_ldo2(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_ldo2_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_ldo2(dev, value);
	if (!rc)
		rc = count;

	return rc;
}
#endif /* ifdef CONFIG_COMPASS_POWER_REGULATOR */

static ssize_t compass_power_usb_max_current_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_usb_cur_max(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_usb_max_current_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_usb_cur_max(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_ac_max_current_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	int rc = -ENXIO;
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);

	rc = compass_power_ac_cur_max(dev);
	if (rc < 0)
		return rc;

	return sprintf(buf, "%d\n", rc);
}

static ssize_t compass_power_ac_max_current_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	unsigned long value;
	int rc = -ENXIO;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	rc = compass_power_set_ac_cur_max(dev, value);
	if (!rc)
		rc = count;

	return rc;
}

static ssize_t compass_power_pattr_show(struct device *_dev,
		struct device_attribute *attr, char *buf)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	struct compass_power_attr *pattr = to_compass_power_attr(attr);
	unsigned int value;
	int rc = -ENXIO;
	u8 reg;

	rc = dev->bus->read(dev, pattr->addr, &reg);
	if (rc < 0)
		return rc;

	value = (reg & pattr->mask) >> pattr->offset;

	return sprintf(buf, "%d\n", value);
}

static ssize_t compass_power_pattr_store(struct device *_dev,
		struct device_attribute *attr, const char *buf, size_t count)
{
	struct compass_pmic_device *dev = to_compass_pmic_device(_dev);
	struct compass_power_attr *pattr = to_compass_power_attr(attr);
	unsigned long value;
	int rc = -ENXIO;
	u8 max = pattr->mask >> pattr->offset;
	u8 reg;

	if (strict_strtoul(buf, 10, &value))
		return -EINVAL;

	if (value > max)
		return -EINVAL;

	dev->bus->claim(dev);

	rc = dev->bus->read(dev, pattr->addr, &reg);
	if (rc)
		goto ERROR;

	reg &= ~pattr->mask;
	reg |= (value << pattr->offset);

	rc = dev->bus->write(dev, pattr->addr, reg);
	if (!rc)
		rc = count;
ERROR:
	dev->bus->release(dev);

	return rc;
}

struct compass_power_attr compass_power_attrs[] = {
PATTR_RO(usb_power_valid,            COMPASS_REG_PPATH1,	1,	7),
PATTR_RO(ac_power_valid,             COMPASS_REG_PPATH1,	1,	6),
PATTR_RW(usb_power_enable,           COMPASS_REG_PPATH1,	1,	5),
PATTR_RW(ac_power_enable,            COMPASS_REG_PPATH1,	1,	4),
PATTR_RW_SPECIAL(usb_max_current),
PATTR_RW_SPECIAL(ac_max_current),
#ifdef CONFIG_COMPASS_POWER_CHARGER
PATTR_RO(thermal_regulation,         COMPASS_REG_CHGCONFIG0,	1,	7),
PATTR_RO(dppm_active,                COMPASS_REG_CHGCONFIG0,	1,	6),
PATTR_RO(thermal_suspend,            COMPASS_REG_CHGCONFIG0,	1,	5),
PATTR_RO(term_current,               COMPASS_REG_CHGCONFIG0,	1,	4),
PATTR_RO(charge_timeout,             COMPASS_REG_CHGCONFIG0,	1,	2),
PATTR_RO(precharge_timeout,          COMPASS_REG_CHGCONFIG0,	1,	1),
PATTR_RO(battery_temp_error,         COMPASS_REG_CHGCONFIG0,	1,	0),
PATTR_RW(charge_safety_timer_value,  COMPASS_REG_CHGCONFIG1,	2,	6),
PATTR_RW(safety_timer_enable,        COMPASS_REG_CHGCONFIG1,	1,	5),
PATTR_RW(sensor_type,                COMPASS_REG_CHGCONFIG1,	1,	4),
PATTR_RW(charger_reset,              COMPASS_REG_CHGCONFIG1,	1,	3),
PATTR_RW(charge_termination_off,     COMPASS_REG_CHGCONFIG1,	1,	2),
PATTR_RW(suspend_charge,             COMPASS_REG_CHGCONFIG1,	1,	1),
PATTR_RW(charger_enable,             COMPASS_REG_CHGCONFIG1,	1,	0),
PATTR_RW(dynamic_timer_function,     COMPASS_REG_CHGCONFIG2,	1,	7),
PATTR_RW(precharge_voltage,          COMPASS_REG_CHGCONFIG2,	1,	6),
PATTR_RW(charge_voltage_selection,   COMPASS_REG_CHGCONFIG2,	2,	4),
PATTR_RW(discharge_current,          COMPASS_REG_CHGCONFIG2,	1,	3),
PATTR_RW(discharge_enable,           COMPASS_REG_CHGCONFIG2,	1,	2),
PATTR_RW(discharge_off_threshold,    COMPASS_REG_CHGCONFIG2,	2,	0),
PATTR_RW(ac_sink_cur_enable,         COMPASS_REG_CHGCONFIG3,	1,	7),
PATTR_RW(power_path_dppm_threshold,  COMPASS_REG_CHGCONFIG3,	2,	5),
PATTR_RW(precharge_time,             COMPASS_REG_CHGCONFIG3,	1,	4),
PATTR_RW(termination_current_factor, COMPASS_REG_CHGCONFIG3,	2,	2),
PATTR_RO(charger_active,             COMPASS_REG_CHGCONFIG3,	1,	1),
PATTR_RW(usb_sink_cur_enable,        COMPASS_REG_CHGCONFIG3,	1,	0),
#endif /* ifdef CONFIG_COMPASS_POWER_CHARGER */
#ifdef CONFIG_COMPASS_POWER_REGULATOR
PATTR_RW(pgood_delay,                COMPASS_REG_PGOODZ,	2,	5),
PATTR_RO(pgood_vdcdc1,               COMPASS_REG_PGOODZ,	1,	4),
PATTR_RO(pgood_vdcdc2,               COMPASS_REG_PGOODZ,	1,	3),
PATTR_RO(pgood_vdcdc3,               COMPASS_REG_PGOODZ,	1,	2),
PATTR_RO(pgood_ldo1,                 COMPASS_REG_PGOODZ,	1,	1),
PATTR_RO(pgood_ldo2,                 COMPASS_REG_PGOODZ,	1,	0),
PATTR_RW(pgood_mask_vdcdc1,          COMPASS_REG_PGOODMASK,	1,	4),
PATTR_RW(pgood_mask_vdcdc2,          COMPASS_REG_PGOODMASK,	1,	3),
PATTR_RW(pgood_mask_vdcdc3,          COMPASS_REG_PGOODMASK,	1,	2),
PATTR_RW(pgood_mask_ldo1,            COMPASS_REG_PGOODMASK,	1,	1),
PATTR_RW(pgood_mask_ldo2,            COMPASS_REG_PGOODMASK,	1,	0),
PATTR_RW(dcdc_sequence,              COMPASS_REG_CON_CTRL1,	3,	5),
PATTR_RW(dcdc1_enable,               COMPASS_REG_CON_CTRL1,	1,	4),
PATTR_RW(dcdc2_enable,               COMPASS_REG_CON_CTRL1,	1,	3),
PATTR_RW(dcdc3_enable,               COMPASS_REG_CON_CTRL1,	1,	2),
PATTR_RW(ldo1_enable,                COMPASS_REG_CON_CTRL1,	1,	1),
PATTR_RW(ldo2_enable,                COMPASS_REG_CON_CTRL1,	1,	0),
PATTR_RW(enable_1sec_timer,          COMPASS_REG_CON_CTRL2,	1,	7),
PATTR_RW(enable_5sec_timer,          COMPASS_REG_CON_CTRL2,	1,	6),
PATTR_RW(uvlo_hysteresis,            COMPASS_REG_CON_CTRL2,	1,	2),
PATTR_RW(uvlo_voltage,               COMPASS_REG_CON_CTRL2,	2,	0),
PATTR_RW(fpwm_dcdc1,                 COMPASS_REG_CON_CTRL3,	1,	7),
PATTR_RW(fpwm_dcdc2,                 COMPASS_REG_CON_CTRL3,	1,	6),
PATTR_RW(fpwm_dcdc3,                 COMPASS_REG_CON_CTRL3,	1,	5),
PATTR_RW(dcdc1_discharge,            COMPASS_REG_CON_CTRL3,	1,	4),
PATTR_RW(dcdc2_discharge,            COMPASS_REG_CON_CTRL3,	1,	3),
PATTR_RW(dcdc3_discharge,            COMPASS_REG_CON_CTRL3,	1,	2),
PATTR_RW(ldo1_discharge,             COMPASS_REG_CON_CTRL3,	1,	1),
PATTR_RW(ldo2_discharge,             COMPASS_REG_CON_CTRL3,	1,	0),
PATTR_RW(dcdc1_extadj,               COMPASS_REG_DEFDCDC1,	1,	7),
PATTR_RW_SPECIAL(dcdc1),
PATTR_RW_SPECIAL(dcdc2_low),
PATTR_RW(dcdc2_extadj,               COMPASS_REG_DEFDCDC2_HIGH, 1,	7),
PATTR_RW_SPECIAL(dcdc2_high),
PATTR_RW_SPECIAL(dcdc3_low),
PATTR_RW(dcdc3_extadj,               COMPASS_REG_DEFDCDC3_HIGH, 1,	7),
PATTR_RW_SPECIAL(dcdc3_high),
PATTR_RW(dcdc_go,                    COMPASS_REG_DEFSLEW,	1,	7),
PATTR_RW(dcdc_slew,                  COMPASS_REG_DEFSLEW,	3,	0),
PATTR_RW(ldo_sequence,               COMPASS_REG_LDO_CTRL1,	3,	5),
PATTR_RW_SPECIAL(ldo1),
PATTR_RW(ldo2_tracking,              COMPASS_REG_DEFLDO2,	1,	6),
PATTR_RW_SPECIAL(ldo2),
#endif /* ifdef CONFIG_COMPASS_POWER_REGULATOR */
};

#define INTERRUPT_INTERVAL_THRESHOLD 100
#define INTERRUPT_COUNT_THRESHOLD 5
static void compass_power_irq_handler(struct compass_pmic_device *dev, u8 data)
{
#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
	static unsigned long last = 0;
	static int count = 0;
	unsigned long timeout = last + INTERRUPT_INTERVAL_THRESHOLD;

	dbg("compass-power: irq 0x%02X\n", data);
	if (time_before(jiffies, timeout))
		++count;
	if (count >= INTERRUPT_COUNT_THRESHOLD) {
		printk(KERN_ERR "Repeat compass power interrupt detected, set AC current to 100 mA\n");
		((struct compass_power_private *)dev->private)->compass_ac_ok = 0;
		compass_power_set_ac_cur_max(dev, 100);
		count = 0;
	}

	last = jiffies;
#endif

	sysfs_notify(&dev->dev.kobj, NULL, "usb_power_valid");
	sysfs_notify(&dev->dev.kobj, NULL, "ac_power_valid");
	power_supply_changed(&compass_power_supplies[CHARGER_AC]);
	power_supply_changed(&compass_power_supplies[CHARGER_USB]);
	queue_work(compass_power_workqueue, &compass_power_work);
#ifdef CONFIG_GARMIN_GTM
	gtm_change_status();
#endif
}

static void compass_power_work_handler(struct work_struct *work)
{
	compass_power_setup_max_curr_limit(work_dev);
}

static int compass_ac_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val)
{
	struct compass_pmic_device *dev;
	int ret;

	dev = to_compass_pmic_device(psy->dev->parent);
	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		ret = compass_power_ac_valid(dev);
		if (ret < 0) {
			printk(KERN_ERR "compass-power: error reading "
				"AC status\n");
		} else {
			val->intval = ret;
			ret = 0;
		}
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}


static int compass_usb_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val)
{
	struct compass_pmic_device *dev;
	int ret;

	dev = to_compass_pmic_device(psy->dev->parent);
	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		ret  = compass_power_usb_valid(dev);
		if (ret < 0) {
			printk(KERN_ERR "compass-power: error reading "
				"USB status\n");
		} else {
			val->intval = ret;
			ret = 0;
		}
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

static int compass_bat_get_prop(struct power_supply *psy,
		enum power_supply_property psp,
		union power_supply_propval *val)
{
	struct compass_pmic_device *dev;
	int ret = 0;
	static int batt_volt=0;

	dev = to_compass_pmic_device(psy->dev->parent);
	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		ret = compass_power_charger_active(dev);

		if (ret < 0) {
			printk(KERN_ERR "Compass Power: error reading "
					"charger status\n");
			val->intval = POWER_SUPPLY_STATUS_UNKNOWN;
		} else {
			if (ret == 1) {
				val->intval = POWER_SUPPLY_STATUS_CHARGING;
				ret = 0;
			} else if (compass_power_usb_valid(dev) == 1
				|| compass_power_ac_valid(dev) == 1) {
				val->intval = POWER_SUPPLY_STATUS_NOT_CHARGING;
			} else {
				val->intval = POWER_SUPPLY_STATUS_DISCHARGING;
			}
		}
		break;
	case POWER_SUPPLY_PROP_HEALTH:
		val->intval = POWER_SUPPLY_HEALTH_GOOD;
		break;

	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LION;
		break;

#ifdef CONFIG_ADC_COMPASS
	//read battery infomation from compass-adc driver
	case POWER_SUPPLY_PROP_CAPACITY:
		{
		//To report battery capacity in percentage,
		//convert it from volt to percentage if you don't have battery guage or 1-wire.
		struct compass_pmic_device  *pmic_adc;
		int i=0;
		int j=0;
		int batt_volt_tmp=0;
		val->intval = 0;
		pmic_adc = to_compass_pmic_device(device_find_child(dev->dev.parent, NULL,
				compass_pmic_match_adc_callback));
		for(i=0;i<10;i++) {
			if (compass_adc_read_channel(pmic_adc,
				COMPASS_ADCONFIG_INPUT_SELECT_BAT_SENSE, &batt_volt_tmp) < 0) {
				printk("compass: power to read batt_volt error\n");
			}
			j += batt_volt_tmp;
		}
		batt_volt = j/10;
		dbg("compass: batt-volt (avg)= %d\n", batt_volt);

		val->intval = compass_batt_vol_to_percent(batt_volt);
		dbg("compass: battery capacity = %d\n", val->intval);
		}
		break;

	case POWER_SUPPLY_PROP_TEMP:
		{
		struct compass_pmic_device  *pmic_adc;
		int batt_temp=0;
		val->intval = 0;
		pmic_adc = to_compass_pmic_device(device_find_child(dev->dev.parent, NULL,
				compass_pmic_match_adc_callback));
		if (compass_adc_read_channel(pmic_adc,
			COMPASS_ADCONFIG_INPUT_SELECT_TS_PIN, &batt_temp) < 0) {
			printk("compass: power to read batt_volt error\n");
		}
		val->intval = compass_intbat_temperature(batt_temp);
		}
		break;

	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		{
		val->intval = batt_volt * 1000; // voltage_now is in microvolts
		}
		break;
#endif

	case POWER_SUPPLY_PROP_PRESENT:
		//FIXME
		val->intval = 1;
		break;

	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}


static int compass_power_setup_max_curr_limit(struct compass_pmic_device *dev)
{
	//read usb-id from compass-adc driver
	//To report battery capacity in percentage,
	//convert it from volt to percentage if you don't have battery guage or 1-wire.
	struct compass_pmic_device  *pmic_adc;
	int i=0;
	int usb_id=0;
	int ext_id=0;
	msleep(100);
	if (compass_power_usb_valid(dev)) {
#ifdef CONFIG_ADC_COMPASS
		pmic_adc = to_compass_pmic_device(device_find_child(dev->dev.parent, NULL,
				compass_pmic_match_adc_callback));
		//wall charger + garmin-usb = 1253 ---
		//wall charger     = 1400            | set current limit = 1300mA
		//car charger      = 1400            |
		//tmc charger      = 1646 ------------
		//garmin usb cable = 1851 ------------
		//not connected    = 2080            | set curent limit = 500mA
		//normal usb cable = 2080            |
		//others           = ? ---------------
		for(i=0;i<12;i++) {
			if (compass_adc_read_channel(pmic_adc, COMPASS_ADC_CHNL_AD_IN5, &usb_id) < 0) {
				printk("compass: power to read usb_id error\n");
				}
			dbg("compass: usb_id = %d\n", usb_id);
			if ((usb_id >= 1150) && (usb_id <= 1720)) {
				dbg("Set USB current Max = 1300\n");
				compass_power_set_usb_cur_max(dev, 1300);
				break;
			}
			msleep(100);
		}
		if (i>=12) {
			dbg("Set USB current Max = 500\n");
			compass_power_set_usb_cur_max(dev, 500);
		}
		dbg("compass: power to read usb-id count:%d....%d\n",i,usb_id);
#else
		compass_power_set_usb_cur_max(dev, 500);
#endif
	}
	else {
		compass_power_set_usb_cur_max(dev, 500);
	}

#ifdef CONFIG_ADC_COMPASS
	if (compass_power_ac_valid(dev)) {
		//wall charger + garmin-usb = 1883 ------
		//wall charger     = 2090               | set current limit = 2500mA
		//car charger      = 2090               |
		//tmc charger      = 2400 ---------------
		//garmin usb cable = 2700 ---------------
		//not connected    = 3296               | set current limit = 500mA
		//normal usb calbe = 3296               |
		//others           = ? ------------------
		for(i=0;i<6;i++) {
			ext_id = get_ext_id();
			if((ext_id >= 1780 ) && (ext_id <= 2500)) {
				compass_power_set_ac_cur_max(dev, 2500);
				break;
			}
		}
		if (i >= 6) {
			compass_power_set_ac_cur_max(dev, 500);
		}
#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
		compass_power_enable_ac(dev, 1);
#endif
	}
	else {
		compass_power_set_ac_cur_max(dev, 500);
	}
#endif
}

#ifdef CONFIG_COMPASS_POWER_TIMER
static void compass_power_report(unsigned long arg)
{
	compass_power_update_timer.expires = jiffies + 6*HZ;
	power_supply_changed(&compass_power_supplies[CHARGER_BATTERY]);
	add_timer(&compass_power_update_timer);
}
#endif

static int __devinit compass_power_probe(struct compass_pmic_device *dev)
{
	int rc;
	int i;
	struct compass_power_private *pdata;
	struct power_supply *usb = &compass_power_supplies[CHARGER_USB];
	struct power_supply *battery = &compass_power_supplies[CHARGER_BATTERY];
	struct power_supply *ac = &compass_power_supplies[CHARGER_AC];

	dbg("compass-power: probe\n");

	work_dev = dev;
	pdata = kzalloc(sizeof(struct compass_power_private), GFP_KERNEL);
	if (unlikely(!pdata))
		return -ENOMEM;

	usb = &pdata->usb;
	battery = &pdata->battery;
	ac = &pdata->ac;

	pdata->usb_power_valid_flag = -1;
	pdata->ac_power_valid_flag = -1;
	pdata->compass_access_ok = 1;
#ifdef DISABLE_COMPASS_INTERRUPT_DETECT
	pdata->compass_ac_ok = 1;
#endif
	dev->private = pdata;

	for (i = 0; i < ARRAY_SIZE(compass_power_attrs); i++) {
		rc = device_create_file(&dev->dev,
			&compass_power_attrs[i].dev_attr);
		if (rc)
			goto ERROR2;
	}

	/* init power supplier framework */
	for (i = 0; i < ARRAY_SIZE(compass_power_supplies); i++) {
		rc = power_supply_register(&dev->dev, &compass_power_supplies[i]);
		if (rc)	{
			printk(KERN_ERR "compass-power: Failed to register power supply (%d)\n", rc);
			goto ERROR3;
		}
	}

#ifdef CONFIG_COMPASS_POWER_TIMER
	init_timer(&compass_power_update_timer);
	compass_power_update_timer.function = compass_power_report;
	compass_power_update_timer.data = ((unsigned long) 0);
	compass_power_update_timer.expires = jiffies + 6*HZ;
	add_timer(&compass_power_update_timer);
#endif

	compass_power_workqueue = create_workqueue("compass_power_wq");
	INIT_WORK(&compass_power_work, compass_power_work_handler);

	compass_power_setup_max_curr_limit(dev);

	dev->irq_handler = compass_power_irq_handler;
	rc = dev->bus->enable_irq(dev, COMPASS_IRQ_PWR_APPLIED);
	if (rc)
		goto ERROR0;

	rc = dev->bus->enable_irq(dev, COMPASS_IRQ_PWR_REMOVED);
	if (rc)
		goto ERROR1;

	compass_power_enable_ac(dev, 1);
	printk(KERN_INFO "compass-power: initialized successfully\n");
	return 0;

ERROR3:
	for (i = 0; i < ARRAY_SIZE(compass_power_supplies); i++)
		power_supply_unregister(&compass_power_supplies[i]);
ERROR2:
	for (i = i - 1; i >= 0; i--)
		device_remove_file(&dev->dev,
			&compass_power_attrs[i].dev_attr);
	dev->bus->disable_irq(dev, COMPASS_IRQ_PWR_REMOVED);
ERROR1:
	dev->bus->disable_irq(dev, COMPASS_IRQ_PWR_APPLIED);
ERROR0:
	dev->irq_handler = NULL;
	kfree(pdata);

	return rc;
}

static int __devexit compass_power_remove(struct compass_pmic_device *dev)
{
	int i;
	struct compass_power_private *pdata = dev->private;

	for (i = 0; i < ARRAY_SIZE(compass_power_attrs); i++)
		device_remove_file(&dev->dev,
			&compass_power_attrs[i].dev_attr);
	dev->bus->disable_irq(dev, COMPASS_IRQ_PWR_REMOVED);
	dev->bus->disable_irq(dev, COMPASS_IRQ_PWR_APPLIED);
	dev->irq_handler = NULL;

	power_supply_unregister(&pdata->ac);
	power_supply_unregister(&pdata->battery);
	power_supply_unregister(&pdata->usb);

	kfree(pdata);

#ifdef CONFIG_COMPASS_POWER_TIMER
	del_timer(&compass_power_update_timer);
#endif
	return 0;
}

#ifdef CONFIG_PM
static int compass_power_suspend(struct compass_pmic_device *dev,
		pm_message_t state)
{
	struct compass_power_private *pdata = dev->private;

	/* Update flags before we sleep */
	pdata->usb_power_valid_flag = compass_power_usb_valid(dev);
	pdata->ac_power_valid_flag = compass_power_ac_valid(dev);
	pdata->compass_access_ok = 0;

	return 0;
}

static int compass_power_resume(struct compass_pmic_device *dev)
{
	struct compass_power_private *pdata = dev->private;

	pdata->compass_access_ok = 1;
	pdata->usb_power_valid_flag = -1;
	pdata->ac_power_valid_flag = -1;

	return 0;
}
#else
#define compass_power_suspend	NULL
#define compass_power_resume	NULL
#endif

static struct compass_pmic_driver compass_power_driver = {
	.probe	= compass_power_probe,
	.remove	= __devexit_p(compass_power_remove),
	.suspend = compass_power_suspend,
	.resume = compass_power_resume,
	.driver		= {
		.name	= "compass-power",
		.owner	= THIS_MODULE,
	},
};

static int __init compass_power_init(void)
{
	compass_dr = platform_device_register_simple("compass_dr", 0, 0, 0);
	return compass_pmic_driver_register(&compass_power_driver);
}

static void __exit compass_power_exit(void)
{
	destroy_workqueue(compass_power_workqueue);
	compass_pmic_driver_unregister(&compass_power_driver);
}

module_init(compass_power_init);
module_exit(compass_power_exit);

MODULE_AUTHOR("Kelvin Cheng");
MODULE_DESCRIPTION("Compass PMIC Power Driver");
MODULE_LICENSE("GPL");
