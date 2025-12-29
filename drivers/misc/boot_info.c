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

#define BOOT_INFO_DEV_MAJOR     10

extern int bootdev;

static int get_boot;

ssize_t show_sdcard(struct device *dev, struct device_attribute *attr, char *buf)
{
	ssize_t count = 0;
	char    state[8];

	if ( get_boot == 0 )
		strcpy(state, "mmcblk1");
	else if ( get_boot == 1 )
		strcpy(state, "mmcblk0");

	count += sprintf(buf, state);
	//buf[count++] = '\n';
	buf[count++] = '\0';

	return count;
}

static struct device_attribute sdcard_attr = {
	.attr	= {
		.name	= "sdcard",
		.mode	= S_IRUGO | S_IWUGO,
		.owner	= THIS_MODULE
	},
	.show	= &show_sdcard,
};

ssize_t show_nand(struct device *dev, struct device_attribute *attr, char *buf)
{
        ssize_t count = 0;
        char    state[8];

        if ( get_boot == 0 )
                strcpy(state, "mmcblk0");
        else if ( get_boot == 1 )
                strcpy(state, "mmcblk1");

        count += sprintf(buf, state);
        //buf[count++] = '\n';
        buf[count++] = '\0';

        return count;
}

static struct device_attribute nand_attr = {
	.attr	= {
		.name	= "nand",
		.mode	= S_IRUGO | S_IWUGO,
		.owner	= THIS_MODULE
	},
	.show	= &show_nand,
};

ssize_t show_bootdev(struct device *dev, struct device_attribute *attr, char *buf)
{
        ssize_t count = 0;
        char    state[9];

        if ( get_boot == 0 )
                strcpy(state, "internal");
        else if ( get_boot == 1 )
                strcpy(state, "external");

        count += sprintf(buf, state);
        //buf[count++] = '\n';
        buf[count++] = '\0';

        return count;
}

static struct device_attribute bootdev_attr = {
	.attr	= {
		.name	= "bootdev",
		.mode	= S_IRUGO | S_IWUGO,
		.owner	= THIS_MODULE
	},
	.show	= &show_bootdev,
};

static struct miscdevice boot_info_misc_device =
{
	.minor	= BOOT_INFO_DEV_MAJOR,
	.name	= "boot_info",
};

static int __init boot_info_init(void)
{
	if (misc_register(&boot_info_misc_device))
	{
		printk("Couldn't register boot_info device.\n");
		return -1;
	}else
	{
		get_boot = bootdev;

		/* create sysfs */
		device_create_file( boot_info_misc_device.this_device, &bootdev_attr);
		device_create_file( boot_info_misc_device.this_device, &sdcard_attr);
		device_create_file( boot_info_misc_device.this_device, &nand_attr);
		printk("boot info device registered.\n");
		return 0;
	}
}

static void __exit boot_info_exit(void)
{
	device_remove_file(boot_info_misc_device.this_device, &bootdev_attr);
	device_remove_file(boot_info_misc_device.this_device, &sdcard_attr);
	device_remove_file(boot_info_misc_device.this_device, &nand_attr);
	misc_deregister(&boot_info_misc_device);
	printk("boot info device removed.\n");
}

module_init(boot_info_init);
module_exit(boot_info_exit);
