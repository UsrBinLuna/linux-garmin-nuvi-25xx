/* lnux/arch/arm/mach-tcc92x/board-tccleo.c
 *
 * Author:  <linuxplatformattaiwan@garmin.com>
 * Created: 8th Apr, 2010
 * Description:
 *
 * Copyright (C) Garmin, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/delay.h>

#include <linux/spi/spi.h>
#include <linux/i2c.h>
#include <asm/mach-types.h>
#include <asm/mach/arch.h>
#include <asm/mach/map.h>
#include <asm/mach/flash.h>
#include <mach/gpio.h>

#include <mach/bsp.h>
#include <mach/common.h>

#include <linux/mfd/compass_pmic.h>

extern struct compass_pmic_bus compass_pmic_bus;

#ifdef CONFIG_I2C_BOARDINFO
static struct i2c_board_info __initdata tccleo_i2c_bus0_info[] = {
};
static struct i2c_board_info __initdata tccleo_i2c_bus1_info[] = {
};
static struct i2c_board_info __initdata tccleo_i2c_bus2_info[] = {
};
static struct i2c_board_info __initdata tccleo_i2c_bus3_info[] = {
};
#endif

static void __init tccleo_init_machine(void)
{
    printk("\n\n\n--------------------LEO kernel --------------------------------------------\n\n\n");

#ifdef CONFIG_I2C_BOARDINFO
	//i2c_register_board_info(0, tccleo_i2c_bus0_info, ARRAY_SIZE(tccleo_i2c_bus0_info));
	//i2c_register_board_info(1, tccleo_i2c_bus1_info, ARRAY_SIZE(tccleo_i2c_bus1_info));
	//i2c_register_board_info(2, tccleo_i2c_bus2_info, ARRAY_SIZE(tccleo_i2c_bus2_info));
	//i2c_register_board_info(3, tccleo_i2c_bus3_info, ARRAY_SIZE(tccleo_i2c_bus3_info));
#endif
}

extern void __init tcc9200_map_common_io(void);

static void __init tccleo_map_io(void)
{
    tcc9200_map_common_io();
}

extern void __init tcc9200_irq_init(void);

static void __init tccleo_init_irq(void)
{
    tcc9200_irq_init();
}

MACHINE_START(LEO, "Garmin LEO Board")
    /* Maintainer: Linux Platform at Taiwan <linuxplatformattaiwan@garmin.com>, */
    .phys_io        = 0xf0000000,
    .io_pg_offst    = ((0xf0000000) >> 18) & 0xfffc,
    .boot_params    = PHYS_OFFSET + 0x00000100,
    .map_io         = tccleo_map_io,
    .init_irq       = tccleo_init_irq,
    .init_machine   = tccleo_init_machine,
    .timer          = &tcc9200_timer,
MACHINE_END
