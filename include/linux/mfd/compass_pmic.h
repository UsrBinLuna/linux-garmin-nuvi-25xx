/*
 * compass.h: Power Management Driver for Texas Instruments Compass PMIC
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Craig Berscheidt (craig.berscheidt@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#ifndef __COMPASS_PMIC_H__
#define __COMPASS_PMIC_H__

#include <linux/device.h>
#include <linux/platform_device.h>
//#include <linux/adc.h>

/*
 * Register definitions
 */
#define COMPASS_REG_PPATH1		0x01
#define COMPASS_REG_INT			0x02
#define COMPASS_REG_CHGCONFIG0		0x03
#define COMPASS_REG_CHGCONFIG1		0x04
#define COMPASS_REG_CHGCONFIG2		0x05
#define COMPASS_REG_CHGCONFIG3		0x06
#define COMPASS_REG_ADCONFIG		0x07
#define COMPASS_REG_TSCMODE		0x08
#define COMPASS_REG_ADRESULT_1		0x09
#define COMPASS_REG_ADRESULT_2		0x0A
#define COMPASS_REG_PGOODZ		0x0B
#define COMPASS_REG_PGOODMASK		0x0C
#define COMPASS_REG_CON_CTRL1		0x0D
#define COMPASS_REG_CON_CTRL2		0x0E
#define COMPASS_REG_CON_CTRL3		0x0F
#define COMPASS_REG_DEFDCDC1		0x10
#define COMPASS_REG_DEFDCDC2_LOW	0x11
#define COMPASS_REG_DEFDCDC2_HIGH	0x12
#define COMPASS_REG_DEFDCDC3_LOW	0x13
#define COMPASS_REG_DEFDCDC3_HIGH	0x14
#define COMPASS_REG_DEFSLEW		0x15
#define COMPASS_REG_LDO_CTRL1		0x16
#define COMPASS_REG_DEFLDO2		0x17
#define COMPASS_REG_WLED_CTRL1		0x18
#define COMPASS_REG_WLED_CTRL2		0x19

#define COMPASS_MIN_REGISTER		0x01
#define COMPASS_MAX_REGISTER		0x19

/* The ADC has 2^10 or 10 bit resolution */
#define COMPASS_ADC_RESOLUTION 1024

/* Default I2C address for the device */
#define COMPASS_PMIC_I2C_ADDR 0x48

/*
 * IRQ Sources
 */
#define COMPASS_NUM_IRQ         4

#define COMPASS_IRQ_PWR_REMOVED	0 /* USB or AC input voltage removed */
#define COMPASS_IRQ_PWR_APPLIED	1 /* USB or AC input voltage applied */
#define COMPASS_IRQ_PB_IN	2
#define COMPASS_IRQ_TSC		3

/*
 * INT: Interrupt Register (R2)
 */
#define COMPASS_INT_PWR_MASK	0x80 /* Power applied and removed mask */
#define COMPASS_INT_TSC_MASK	0x40
#define COMPASS_INT_PB_IN_MASK	0x20
#define COMPASS_INT_ALL_MASK	\
	(COMPASS_INT_PWR_MASK | COMPASS_INT_TSC_MASK | COMPASS_INT_PB_IN_MASK)

#define COMPASS_INT_PWR_REMOVED (1 << COMPASS_IRQ_PWR_REMOVED)
#define COMPASS_INT_PWR_APPLIED (1 << COMPASS_IRQ_PWR_APPLIED)
#define COMPASS_INT_PB_IN	(1 << COMPASS_IRQ_PB_IN)
#define COMPASS_INT_TSC		(1 << COMPASS_IRQ_TSC)
#define COMPASS_INT_PWR		\
	(COMPASS_INT_PWR_REMOVED | COMPASS_INT_PWR_APPLIED)

/*
 * ADCONFIG: Analog to Digital Conversion Configuration Register (R7)
 */
#define COMPASS_ADCONFIG_AD_ENABLE			(1<<7)
#define COMPASS_ADCONFIG_CONVERSION_START		(1<<6)
#define COMPASS_ADCONFIG_END_OF_CONVERSION		(1<<5)
/* Bits 3..0 are INPUT SELECT defined below */
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN1		0x0
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN2		0x1
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN3		0x2
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN4		0x3
#define COMPASS_ADCONFIG_INPUT_SELECT_TS_PIN		0x4
#define COMPASS_ADCONFIG_INPUT_SELECT_BATTERY_CURRENT	0x5
#define COMPASS_ADCONFIG_INPUT_SELECT_AC_PIN		0x6
#define COMPASS_ADCONFIG_INPUT_SELECT_USB_PIN		0x7
#define COMPASS_ADCONFIG_INPUT_SELECT_CHARGER_INPUT	0x8
#define COMPASS_ADCONFIG_INPUT_SELECT_BAT_SENSE		0x9
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN5		0xA
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN6		0xB
#define COMPASS_ADCONFIG_INPUT_SELECT_AD_IN7		0xC
#define COMPASS_ADCONFIG_INPUT_SELECT_INVALID		0xD /* Not defined */
#define COMPASS_ADCONFIG_INPUT_SELECT_TSC		0xE
#define COMPASS_ADCONFIG_INPUT_SELECT_MAX_VALUE		0xE

/*
 * TSCMODE: Touchscreen Mode Register (R8)
 */
#define COMPASS_TSCMODE_X_POSITION	0
#define COMPASS_TSCMODE_Y_POSITION	1
#define COMPASS_TSCMODE_PRESSURE	2
#define COMPASS_TSCMODE_PLATE_X		3
#define COMPASS_TSCMODE_PLATE_Y		4
#define COMPASS_TSCMODE_TSC_STANDBY	5
#define COMPASS_TSCMODE_AD		6
#define COMPASS_TSCMODE_DISABLED	7
#define COMPASS_TSCMODE_MAX_VALUE	7

/*
 * Regulators
 */
#define COMPASS_DCDC1			0
#define COMPASS_DCDC2			1
#define COMPASS_DCDC3			2
#define COMPASS_LDO1			3
#define COMPASS_LDO2			4
#define COMPASS_NUM_REGULATOR		5

#define COMPASS_DCDC2_LO		6
#define COMPASS_DCDC3_LO		7
#define COMPASS_DCDC2_HI		COMPASS_DCDC2
#define COMPASS_DCDC3_HI		COMPASS_DCDC3

extern struct bus_type compass_pmic_bus_type;
struct compass_pmic_device;
struct compass_pmic_bus_private;

struct compass_pmic_bus {
	/* together the name and id make up the bus name (name.id) */
	const char *name;
	u32 id; /* use -1 to leave the name as is and ignore id */

	/* machine specific initialization callback (i.e., IRQ setup) */
	int (*init)(struct compass_pmic_bus *bus); /* 0 -> success */
	/* machine specific ready callback (i.e., add bus devices) */
	void (*bus_ready)(struct compass_pmic_bus *bus);

	/*** items below are initialized by the driver ***/

	/* platform device for the bus */
	struct platform_device dev;

	/* called from an IRQ handler to notify the bus of an interrupt */
	void (*notify_irq)(struct compass_pmic_bus *bus);

	/* indicates if the bus is ready for access */
	int ready;
	/* shared workqueue for all bus device drivers to use */
	struct workqueue_struct *workqueue;

	/* bus register access methods */
	void (*claim)(struct compass_pmic_device *dev);
	void (*release)(struct compass_pmic_device *dev);
	int (*read)(struct compass_pmic_device *dev, u8 reg, u8 *val);
	int (*read16)(struct compass_pmic_device *dev, u8 reg, u16 *val);
	int (*write)(struct compass_pmic_device *dev, u8 reg, u8 val);
	int (*clear_bits)(struct compass_pmic_device *dev, u8 reg, u8 mask);
	int (*set_bits)(struct compass_pmic_device *dev, u8 reg, u8 mask);
	int (*disable_irq)(struct compass_pmic_device *dev, unsigned int irq);
	int (*enable_irq)(struct compass_pmic_device *dev, unsigned int irq);

	/* private bus data */
	struct compass_pmic_bus_private *private;
};
#define to_compass_pmic_bus(x) \
	container_of((x), struct compass_pmic_bus, dev)

struct compass_pmic_device {
	struct device		dev;
	const char		*name;
	u32			id;
	struct compass_pmic_bus	*bus;	/* bus specific data */
	void			*data;  /* driver data */

	/* private device specific data */
	u8 irq_mask;
	void *private;
	void (*irq_handler)(struct compass_pmic_device *dev, u8 data);
};
#define to_compass_pmic_device(x) \
	container_of((x), struct compass_pmic_device, dev)

struct compass_pmic_driver {
	struct device_driver driver;

	int (*probe)(struct compass_pmic_device *);
	int (*remove)(struct compass_pmic_device *);
	void (*shutdown)(struct compass_pmic_device *);
	int (*suspend)(struct compass_pmic_device *, pm_message_t state);
	int (*resume)(struct compass_pmic_device *);
};
#define to_compass_pmic_driver(x) \
	container_of((x), struct compass_pmic_driver, driver)

static inline int compass_pmic_bus_register(struct compass_pmic_bus *bus)
{
	bus->dev.name = bus->name;
	bus->dev.id = bus->id;
	return platform_device_register(&bus->dev);
}

int compass_pmic_driver_register(struct compass_pmic_driver *driver);
void compass_pmic_driver_unregister(struct compass_pmic_driver *driver);
int compass_pmic_device_register(struct compass_pmic_bus *bus,
		struct compass_pmic_device *pdev);
void compass_pmic_device_unregister(struct compass_pmic_device *pdev);

struct compass_ts_device_data {
	int use_interrupt;	/* 0 - poll device, 1 - use interrupt */
	u16 normal_rate;	/* Hz - rate to check for touches */
	u16 fast_rate;		/* Hz - rate to check when dragging */
	u16 min_pressure;	/* Minimum amount of pressure for touch */
#define COMPASS_TS_MAX_SAMPLES 20
	int x_sample;		/* Number of samples to take for x */
	int y_sample;		/* Number of samples to take for y */
	int p_sample;		/* Number of samples to take for pressure */
#ifdef CONFIG_PM
	int interrupts_in_suspend;	/* Allow interrupts when suspended */
#endif
};

struct compass_ts_touch_raw_data {
	u16 x;
	u16 y;
	u16 pressure;
};

int compass_ts_read_input(struct compass_pmic_device *dev,
		unsigned int tscmode);
int compass_ts_read_raw_data(struct compass_pmic_device *dev,
		struct compass_ts_touch_raw_data *data);
int compass_ts_pressed(struct compass_pmic_device *dev);

#define COMPASS_BL_FREQ_100HZ	0
#define COMPASS_BL_FREQ_200HZ	1
#define COMPASS_BL_FREQ_500HZ	2
#define COMPASS_BL_FREQ_1000HZ	3
#define COMPASS_BL_FREQ_MAX	COMPASS_BL_FREQ_1000HZ

#define COMPASS_BL_CUR_LEVEL_LO	0
#define COMPASS_BL_CUR_LEVEL_HI	1

struct fb_info;

struct compass_bl_device_data {
	unsigned freq:2;		/* see backlight freq options above */
	unsigned cur_level:1;		/* 0 - low, 1 - high */
	unsigned skip_init:1;		/* 1 - skip power on and brightness */
	unsigned enable:1;		/* initially powered and on */
	unsigned int brightness;	/* initial brightness */

	/*
	 * Allow machine specific mapping of brightness to actual hardware
	 * values for the PWM duty cylce and current level. This can be used
	 * to adjust the setting based on temperature or battery level or
	 * any other special case. If this is NULL a one-to-one mapping
	 * between the brightness and PWM duty cycle is used and the current
	 * level is not adjusted from the initial setting.
	 *	brightness: 0-100 percent with 100 percent being the brightest
	 *	intensity: return 0-100 PWM duty cycle percentage
	 *	level: return 0 for low current and 1 for high current
	 *	return: 0 for success
	 */
	int (*get_mach_intensity)(unsigned int brightness,
		unsigned int *intensity, unsigned int *level);
	/*
	 * Check if given framebuffer device is the one bound to this
	 * backlight; return 0 if not, !=0 if it is. If NULL, backlight
	 * always matches the fb.
	 */
	int (*check_fb)(struct fb_info *);
};

int compass_bl_set_brightness(struct compass_pmic_device *dev,
		unsigned int brightness);
int compass_bl_set_power(struct compass_pmic_device *dev, int enable);

enum {
	COMPASS_ADC_CHNL_AD_IN1 =	0,
	COMPASS_ADC_CHNL_AD_IN2 =	1,
	COMPASS_ADC_CHNL_AD_IN3 =	2,
	COMPASS_ADC_CHNL_AD_IN4 =	3,
	COMPASS_ADC_CHNL_TS =		4,
	COMPASS_ADC_CHNL_BAT_CURRENT =	5,
	COMPASS_ADC_CHNL_AC =		6,
	COMPASS_ADC_CHNL_USB =		7,
	COMPASS_ADC_CHNL_CHARGER =	8,
	COMPASS_ADC_CHNL_BAT_SENSE =	9,
	COMPASS_ADC_CHNL_AD_IN5 =	10,
	COMPASS_ADC_CHNL_AD_IN6 =	11,
	COMPASS_ADC_CHNL_AD_IN7 =	12,
	COMPASS_ADC_CHNL_TOUCH_SCREEN =	14,

	/* First custom channel defined by the platform */
	COMPASS_ADC_CHNL_CUSTOM_START =	15,
};

struct compass_adc_device_data {
	/* required value of the resistor connected to ISET (Pin 9) in Ohms */
	unsigned int r_iset;
	/* optional value to use for KISET, defaults to 750 */
	unsigned int k_iset;

	/*
	 * Callback to multiplex ADC custom channels. Return the real
	 * ADC channel to sample and optionally setup any external
	 * circuitry to read the custom channel. If an error occurs return
	 * a negative error value. Note that this callback is prevented from
	 * re-entry by a mutex until after the ADC value has been read.
	 */
	int (*mux_custom)(int custom_chnl);
	/*
	 * Callback for converting the raw ADC data to a meaningful
	 * value (i.e., volts, amps, coordinates). Return 0 on success,
	 * otherwise a negative error value. The value to be converted is
	 * passed in through value and is returned in value to the caller.
	 */
	int (*convert_value)(int custom_chnl, int *value);
	struct adc_channel *custom_channels;
	int num_custom_channels;
};

int compass_adc_read_channel(struct compass_pmic_device *dev, int chnl,
		int *value);

struct compass_power_device_data {
	int (*resume)(struct compass_pmic_device *dev);
};

int compass_set_voltage(struct compass_pmic_device *dev, int regulator,
		int uV);
int compass_start_change_dcdc23(struct compass_pmic_device *dev);

int compass_power_usb_valid(struct compass_pmic_device *dev);
int compass_power_ac_valid(struct compass_pmic_device *dev);
int compass_power_usb_enabled(struct compass_pmic_device *dev);
int compass_power_ac_enabled(struct compass_pmic_device *dev);
int compass_power_enable_usb(struct compass_pmic_device *dev, int enable);
int compass_power_enable_ac(struct compass_pmic_device *dev, int enable);
int compass_power_usb_cur_max(struct compass_pmic_device *dev);
int compass_power_ac_cur_max(struct compass_pmic_device *dev);
int compass_power_set_usb_cur_max(struct compass_pmic_device *dev, int mamps);
int compass_power_set_ac_cur_max(struct compass_pmic_device *dev, int mamps);

#ifdef CONFIG_COMPASS_POWER_CHARGER
int compass_power_enable_charger(struct compass_pmic_device *dev, int enable);
int compass_power_charger_enable(struct compass_pmic_device *dev);
int compass_power_charger_active(struct compass_pmic_device *dev);
#endif /* ifdef CONFIG_COMPASS_POWER_CHARGER */

#ifdef CONFIG_COMPASS_POWER_REGULATOR
int compass_power_set_dcdc1(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_dcdc1(struct compass_pmic_device *dev);
int compass_power_set_dcdc2_low(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_dcdc2_low(struct compass_pmic_device *dev);
int compass_power_set_dcdc2_high(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_dcdc2_high(struct compass_pmic_device *dev);
int compass_power_set_dcdc3_low(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_dcdc3_low(struct compass_pmic_device *dev);
int compass_power_set_dcdc3_high(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_dcdc3_high(struct compass_pmic_device *dev);
int compass_power_set_ldo1(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_ldo1(struct compass_pmic_device *dev);
int compass_power_set_ldo2(struct compass_pmic_device *dev, int mvolts);
int compass_power_get_ldo2(struct compass_pmic_device *dev);
int compass_power_set_slew_go(struct compass_pmic_device *dev);
#endif /* ifdef CONFIG_COMPASS_POWER_REGULATOR */

#endif	/* __COMPASS_PMIC_H__ */
