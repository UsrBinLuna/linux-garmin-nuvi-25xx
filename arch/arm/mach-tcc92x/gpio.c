/*
 * linux/arch/arm/mach-tcc92x/gpio.c
 *
 * Copyright (C) 2009, 2010 Telechips, Inc.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/interrupt.h>
#include <linux/sysdev.h>
#include <linux/err.h>
#include <linux/clk.h>
#include <linux/io.h>

#include <mach/hardware.h>
#include <asm/irq.h>
#include <mach/irqs.h>
#include <mach/gpio.h>
#include <asm/mach/irq.h>

#include <mach/bsp.h>

static inline GPION *tcc92xx_gpio_to_reg(struct gpio_chip *chip)
{
	if (chip->base == GPIO_PORTA)
		return HwGPIOA;
	if (chip->base == GPIO_PORTB)
		return HwGPIOB;
	if (chip->base == GPIO_PORTC)
		return HwGPIOC;
	if (chip->base == GPIO_PORTD)
		return HwGPIOD;
	if (chip->base == GPIO_PORTE)
		return HwGPIOE;
	if (chip->base == GPIO_PORTF)
		return HwGPIOF;
	return 0;
}

static int tcc92xx_gpio_get(struct gpio_chip *chip, unsigned offset)
{
#if defined(CONFIG_MACH_LEO)
	if (strcmp(chip->label, "GPIO_A") == 0 )
	{
		return (HwGPIOA->GPDAT >> offset) & 1;
	}
	else if (strcmp(chip->label, "GPIO_B") == 0 )
	{
		return (HwGPIOB->GPDAT >> offset) & 1;
	}
	else if (strcmp(chip->label, "GPIO_C") == 0 )
	{
                return (HwGPIOC->GPDAT >> offset) & 1;
	}
	else if (strcmp(chip->label, "GPIO_D") == 0 )
	{
                return (HwGPIOD->GPDAT >> offset) & 1;
	}
	else if (strcmp(chip->label, "GPIO_E") == 0 )
	{
                return (HwGPIOE->GPDAT >> offset) & 1;
	}
	else if (strcmp(chip->label, "GPIO_F") == 0 )
	{
                return (HwGPIOF->GPDAT >> offset) & 1;
	}
	else
	{
		return -ENODEV;
	}
#else
	GPION *reg = tcc92xx_gpio_to_reg(chip);

	return (readl(&reg->GPDAT) >> offset) & 1;
#endif
}

static void tcc92xx_gpio_set(struct gpio_chip *chip, unsigned offset, int value)
{
#if defined(CONFIG_MACH_LEO)
	if (strcmp(chip->label ,  "GPIO_A") == 0 )
	{
		if (value)
			BITSET(HwGPIOA->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOA->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_B") == 0 )
	{
		if (value)
			BITSET(HwGPIOB->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOB->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_C") == 0 )
	{
		if (value)
			BITSET(HwGPIOC->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOC->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_D") == 0 )
	{
		if (value)
			BITSET(HwGPIOD->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOD->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_E") == 0 )
	{
		if (value)
			BITSET(HwGPIOE->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOE->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_F") == 0 )
	{
		if (value)
			BITSET(HwGPIOF->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOF->GPDAT, 1 << offset);
	}
#else
	GPION *reg = tcc92xx_gpio_to_reg(chip);

	if (value)
		writel(readl(&reg->GPDAT) | (1 << offset), &reg->GPDAT);
	else
		writel(readl(&reg->GPDAT) & ~(1 << offset), &reg->GPDAT);
#endif
}

static int tcc92xx_gpio_direction_input(struct gpio_chip *chip, unsigned offset)
{
#if defined(CONFIG_MACH_LEO)
	if (strcmp(chip->label ,  "GPIO_A") == 0 )
	{
		BITCLR(HwGPIOA->GPEN, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_B") == 0 )
	{
		BITCLR(HwGPIOB->GPEN, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_C") == 0 )
	{
                BITCLR(HwGPIOC->GPEN, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_D") == 0 )
	{
		BITCLR(HwGPIOD->GPEN, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_E") == 0 )
	{
		BITCLR(HwGPIOE->GPEN, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_F") == 0 )
	{
		BITCLR(HwGPIOF->GPEN, 1 << offset);
	}
	else
	{
		return -ENODEV;
	}
#else
	GPION *reg = tcc92xx_gpio_to_reg(chip);

	writel(readl(&reg->GPEN) & ~(1 << offset), &reg->GPEN);
#endif
	return 0;
}

static int tcc92xx_gpio_direction_output(struct gpio_chip *chip, unsigned offset, int value)
{
#if defined(CONFIG_MACH_LEO)
	if (strcmp(chip->label ,  "GPIO_A") == 0 )
	{
		BITSET(HwGPIOA->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOA->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOA->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_B") == 0 )
	{
		BITSET(HwGPIOB->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOB->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOB->GPDAT, 1 << offset);
	}
	else if (strcmp(chip->label ,  "GPIO_C") == 0 )
	{
		BITSET(HwGPIOC->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOC->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOC->GPDAT, 1 << offset);
        }
	else if (strcmp(chip->label ,  "GPIO_D") == 0 )
        {
		BITSET(HwGPIOD->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOD->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOD->GPDAT, 1 << offset);
        }
	else if (strcmp(chip->label ,  "GPIO_E") == 0 )
        {
		BITSET(HwGPIOE->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOE->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOE->GPDAT, 1 << offset);
        }
	else if (strcmp(chip->label ,  "GPIO_F") == 0 )
        {
		BITSET(HwGPIOF->GPEN, 1 << offset);
		if (value)
			BITSET(HwGPIOF->GPDAT, 1 << offset);
		else
			BITCLR(HwGPIOF->GPDAT, 1 << offset);
        }
	else
	{
		return -ENODEV;
	}
#else
	GPION *reg = tcc92xx_gpio_to_reg(chip);

	writel(readl(&reg->GPEN) | (1 << offset), &reg->GPEN);
	tcc92xx_gpio_set(chip, offset, value);
#endif
	return 0;
}

struct gpio_bank {
        struct gpio_chip chip;
};

static struct gpio_bank tcc92xx_gpio_banks[] = {
	{
		.chip = {
			.label = "GPIO_A",
			.direction_input = tcc92xx_gpio_direction_input,
			.direction_output = tcc92xx_gpio_direction_output,
			.set = tcc92xx_gpio_set,
			.get = tcc92xx_gpio_get,
			.base = GPIOA_BASE,
			.ngpio = GPIOA_NUMBER,
		},
	},
	{
                .chip = {
                        .label = "GPIO_B",
                        .direction_input = tcc92xx_gpio_direction_input,
                        .direction_output = tcc92xx_gpio_direction_output,
                        .set = tcc92xx_gpio_set,
                        .get = tcc92xx_gpio_get,
                        .base = GPIOB_BASE,
                        .ngpio = GPIOB_NUMBER,
                },
        },
	{
                .chip = {
                        .label = "GPIO_C",
                        .direction_input = tcc92xx_gpio_direction_input,
                        .direction_output = tcc92xx_gpio_direction_output,
                        .set = tcc92xx_gpio_set,
                        .get = tcc92xx_gpio_get,
                        .base = GPIOC_BASE,
                        .ngpio = GPIOC_NUMBER,
                },
        },
	{
                .chip = {
                        .label = "GPIO_D",
                        .direction_input = tcc92xx_gpio_direction_input,
                        .direction_output = tcc92xx_gpio_direction_output,
                        .set = tcc92xx_gpio_set,
                        .get = tcc92xx_gpio_get,
                        .base = GPIOD_BASE,
                        .ngpio = GPIOD_NUMBER,
                },
        },
	{
                .chip = {
                        .label = "GPIO_E",
                        .direction_input = tcc92xx_gpio_direction_input,
                        .direction_output = tcc92xx_gpio_direction_output,
                        .set = tcc92xx_gpio_set,
                        .get = tcc92xx_gpio_get,
                        .base = GPIOE_BASE,
                        .ngpio = GPIOE_NUMBER,
                },
        },
	{
                .chip = {
                        .label = "GPIO_F",
                        .direction_input = tcc92xx_gpio_direction_input,
                        .direction_output = tcc92xx_gpio_direction_output,
                        .set = tcc92xx_gpio_set,
                        .get = tcc92xx_gpio_get,
                        .base = GPIOF_BASE,
                        .ngpio = GPIOF_NUMBER,
                },
        },
};

static struct gpio_chip tcc92xx_gpio_chips[] = {
	{
		.label = "gpio_a",
		.base = GPIO_PORTA,
		.ngpio = 16,
	},
	{
		.label = "gpio_b",
		.base = GPIO_PORTB,
		.ngpio = 32,
	},
	{
		.label = "gpio_c",
		.base = GPIO_PORTC,
		.ngpio = 32,
	},
	{
		.label = "gpio_d",
		.base = GPIO_PORTD,
		.ngpio = 26,
	},
	{
		.label = "gpio_e",
		.base = GPIO_PORTE,
		.ngpio = 24,
	},
	{
		.label = "gpio_f",
		.base = GPIO_PORTF,
		.ngpio = 28,
	},
};

int __init tcc92xx_gpio_init(void)
{
	struct gpio_chip *chip;
	int i;
#if defined(CONFIG_MACH_LEO)
	struct gpio_bank *bank;

	for (i = 0; i < ARRAY_SIZE(tcc92xx_gpio_banks); i++) {
		bank = &tcc92xx_gpio_banks[i];

		gpiochip_add(&bank->chip);
	}
#else
	for (i = 0; i < ARRAY_SIZE(tcc92xx_gpio_chips); i++) {
		chip = &tcc92xx_gpio_chips[i];

		chip->direction_input = tcc92xx_gpio_direction_input;
		chip->direction_output = tcc92xx_gpio_direction_output;
		chip->set = tcc92xx_gpio_set;
		chip->get = tcc92xx_gpio_get;

		gpiochip_add(chip);
	}
#endif
	return 0;
}

postcore_initcall(tcc92xx_gpio_init);
