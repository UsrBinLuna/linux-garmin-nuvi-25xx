/* arch/arm/mach-tcc92x/board-tccleo-keypad.c
 *
 * Copyright (C) 2010 Garmin, Inc.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
*/

#include <linux/platform_device.h>
#include <linux/input.h>
#include <linux/gpio_event.h>
#include <asm/gpio.h>
#include <asm/mach-types.h>

static const struct gpio_event_direct_entry tccleo_keymap[] = {
	{ GPIO_PORTA|4,	KEY_POWER },
};

static struct gpio_event_input_info tccleo_keypad_input_info = {
	.info.func = gpio_event_input_func,
	.keymap = tccleo_keymap,
	.keymap_size = ARRAY_SIZE(tccleo_keymap),
	.poll_time.tv.nsec = 20 * NSEC_PER_MSEC,
	.debounce_time.tv.nsec = 20 * NSEC_PER_MSEC,
	.flags = 1 /*GPIOEDF_PRINT_KEYS*/,
	.type = EV_KEY,
};

static struct gpio_event_info *tccleo_keypad_info[] = {
	&tccleo_keypad_input_info.info,
};

static struct gpio_event_platform_data tccleo_keypad_data = {
	.name = "tcc9200-keypad",
	.info = tccleo_keypad_info,
	.info_count = ARRAY_SIZE(tccleo_keypad_info),
};

static struct platform_device tccleo_keypad_device = {
	.name = GPIO_EVENT_DEV_NAME,
	.id = 0,
	.dev = {
		.platform_data = &tccleo_keypad_data,
	},
};

static int __init tccleo_keypad_init(void)
{
	if (!machine_is_tccleo())
		return 0;
	return platform_device_register(&tccleo_keypad_device);
}

device_initcall(tccleo_keypad_init);
