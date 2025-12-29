#include <linux/module.h>
#include <linux/init.h>
#include <linux/delay.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/err.h>
#include <linux/platform_device.h>
#include <asm/uaccess.h>
#include <mach/hardware.h>
#include <mach/bsp.h>
#include <linux/miscdevice.h>

#define CONFIG_MT3329_DEBUG

#ifdef  CONFIG_MT3329_DEBUG
        #define mt3329_dbg(format, arg...) printk( "[DBG]MT3329:"format"\n", ##arg)
#else
        #define mt3329_dbg(format, arg...) do {} while(0)
#endif

#define GPS_GPIO_DEV_MAJOR      249
#define PWR_ON                  1
#define PWR_OFF                 0

volatile PGPIO pGPIO = (volatile PGPIO)tcc_p2v(HwGPIO_BASE);

static void mt3329_power(int enable)
{
	if ( enable == PWR_ON )
	{
		/* Set GPIO function and direction */
		BITCSET(HwGPIOF->GPFN1, HwPORTCFG_GPFN7_MASK, HwPORTCFG_GPFN7(0)); /* Gerenal gpio */
		BITCSET(HwGPIOF->GPFN2, HwPORTCFG_GPFN0_MASK, HwPORTCFG_GPFN0(0)); /* Gerenal gpio */
		BITSET(HwGPIOF->GPEN, Hw15|Hw16); /* Output */

		/* Set GPIOF[15]: GPS_ON to high */
		BITSET(HwGPIOF->GPDAT, Hw15);

		mdelay(100);

		/* Set GPIOF[16]: GPS_RESET to low */
		BITCLR(HwGPIOF->GPDAT, Hw16);

		/* Delay */
		mdelay(100);

	} else if ( enable == PWR_OFF )
	{
		/* Set GPIOF[16]: GPS_RESET to high */
		BITSET(HwGPIOF->GPDAT, Hw16);

		/* Set GPIOF[15]: GPS_ON to low */
		BITCLR(HwGPIOF->GPDAT, Hw15);

		mdelay(100);
	}
}

ssize_t show_power(struct device *dev, struct device_attribute *attr, char *buf)
{
	ssize_t count = 0;
	char    state_glob[4];

	if ( HwGPIOF->GPDAT & Hw15 )
		strcpy(state_glob, "1");
	else
		strcpy(state_glob, "0");

	count += sprintf(buf, state_glob);
	buf[count++] = '\n';
	buf[count++] = '\0';

	return count;
}

ssize_t store_power(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
	if (strncmp(buf, "1", 1) == 0)
	{
		mt3329_power(PWR_ON);
		mt3329_dbg("power on");
        }else if (strncmp(buf, "0", 1) == 0)
	{
		mt3329_power(PWR_OFF);
		mt3329_dbg("power off");
	}

	return size;
}

enum
{
	RESET_ON,
	RESET_OFF
};

static void mt3329_reset(int enable)
{
	if ( enable == RESET_ON )
	{
		/* Set GPIOF[16]: GPS_RESET to high */
		BITSET(HwGPIOF->GPDAT, Hw16);
		mdelay(2);
		BITCLR(HwGPIOF->GPDAT, Hw16);
		mdelay(1);
	}
	else if ( enable == RESET_OFF )
	{
		/* Set GPIOF[16]: GPS_RESET to low */
		BITCLR(HwGPIOF->GPDAT, Hw16);
	}
}

ssize_t show_reset(struct device *dev, struct device_attribute *attr, char *buf)
{
	ssize_t count = 0;
	char	state_glob[4];

	if ( HwGPIOF->GPDAT & Hw16 )
		strcpy(state_glob, "1");
	else
		strcpy(state_glob, "0");

	count += sprintf(buf, state_glob);
	buf[count++] = '\n';
	buf[count++] = '\0';

	return count;
}

ssize_t store_reset(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
	if (strncmp(buf, "1", 1) == 0)
	{
		mt3329_reset(RESET_ON);
		mt3329_dbg("reset on");
	}
	else if (strncmp(buf, "0", 1) == 0)
	{
		mt3329_reset(RESET_OFF);
		mt3329_dbg("reset off");
	}

	return size;
}

static struct device_attribute mt3329_attr = {
	.attr	= {
		.name	= "mt3329_power",
		.mode	= S_IRUGO | S_IWUGO,
		.owner	= THIS_MODULE
	},
	.show	= &show_power,
	.store	= &store_power,
};

static struct device_attribute mt3329_reset_attr = {
	.attr	= {
		.name	= "mt3329_reset",
		.mode	= S_IRUGO | S_IWUGO,
		.owner  = THIS_MODULE
	},
	.show	= &show_reset,
	.store  = &store_reset,
};

static struct miscdevice mt3329_misc_device =
{
	.minor	= GPS_GPIO_DEV_MAJOR,
	.name	= "mt3329",
};

static int __init mt3329_init(void)
{
	if (misc_register(&mt3329_misc_device))
	{
		printk("Couldn't register MT3329 power device.\n");
		return -1;
	}else
	{
		/* create sysfs */
		device_create_file( mt3329_misc_device.this_device, &mt3329_attr);
		device_create_file( mt3329_misc_device.this_device, &mt3329_reset_attr);
		printk("MT3329 power device registered.\n");
		return 0;
	}
}

static void __exit mt3329_exit(void)
{
	device_remove_file(mt3329_misc_device.this_device, &mt3329_attr);
	device_remove_file(mt3329_misc_device.this_device, &mt3329_reset_attr);
	misc_deregister(&mt3329_misc_device);
	printk("MT3329 power device removed.\n");
}

module_init(mt3329_init);
module_exit(mt3329_exit);
