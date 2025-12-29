/* clock_glitch.c: TCC9201 Clock Glitch Driver
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Herman Mao (herman.mao@garmin.com)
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
#include <linux/cpufreq.h>
#include <linux/clk.h>
#include <linux/platform_device.h>
#include <mach/TCC92x_Structures.h>
#include <mach/TCC92x_Physical.h>
#include <mach/tca_ckc.h>
#include <mach/globals.h>

static struct platform_device *clock_glitch_device;

PCKC pCLK_BASE;
PPMU pPMU_BASE;
PIOBUSCFG pIOBUSCFG_BASE;

static struct device_driver clock_glitch_drv = {
	.bus = &platform_bus_type,
	.name = "clock_glitch",
	.owner = THIS_MODULE,
};

#if 0
#define dbg(format, arg...) printk(format, ## arg)
#else
#define dbg(format, arg...)
#endif

void dump_clock_registers_content(void)
{
	unsigned int *temp;
	dbg("Enter : %s\n", __FUNCTION__);

#define VBUSC	0xF0702000
#define SDHC_SLOT0	0xF05A002C
#define SDHC_SLOT1	0xF05A012C
#define SDHC_SLOT2	0xF05A022C
#define SDHC_SLOT3	0xF05A032C
#define GRPBUS_PWRDOWN	0xF0004000
#define DDIBUS_PWDN	0xF0251030

	dbg("-----------------------------------------------------\n");
	dbg("CLKCTRL0 is 0x%08x\n", pCLK_BASE->CLK0CTRL);
	dbg("CLKCTRL1 is 0x%08x\n", pCLK_BASE->CLK1CTRL);
	dbg("CLKCTRL2 is 0x%08x\n", pCLK_BASE->CLK2CTRL);
	dbg("CLKCTRL3 is 0x%08x\n", pCLK_BASE->CLK3CTRL);
	dbg("CLKCTRL4 is 0x%08x\n", pCLK_BASE->CLK4CTRL);
	dbg("CLKCTRL5 is 0x%08x\n", pCLK_BASE->CLK5CTRL);
	dbg("CLKCTRL6 is 0x%08x\n", pCLK_BASE->CLK6CTRL);
	dbg("CLKCTRL7 is 0x%08x\n", pCLK_BASE->CLK7CTRL);
	dbg("PLL0CFG is 0x%08x\n", pCLK_BASE->PLL0CFG);
	dbg("PLL1CFG is 0x%08x\n", pCLK_BASE->PLL1CFG);
	dbg("PLL2CFG is 0x%08x\n", pCLK_BASE->PLL2CFG);
	dbg("PLL3CFG is 0x%08x\n", pCLK_BASE->PLL3CFG);
	dbg("CLKDIVC is 0x%08x\n", pCLK_BASE->CLKDIVC);
	dbg("CLKDIVC1 is 0x%08x\n", pCLK_BASE->CLKDIVC1);
	dbg("CLKDIVC2 is 0x%08x\n", pCLK_BASE->CLKDIVC2);
	dbg("CLKDIVC3 is 0x%08x\n", pCLK_BASE->CLKDIVC3);
	dbg("SWRESETPRD is 0x%08x\n", pCLK_BASE->SWRESETPRD);
	dbg("SWRESET is 0x%08x\n", pCLK_BASE->SWRESET);
	dbg("PCLK_TCX is 0x%08x\n", pCLK_BASE->PCLK_TCX);
	dbg("PCLK_TCT is 0x%08x\n", pCLK_BASE->PCLK_TCT);
	dbg("PCLK_TCZ is 0x%08x\n", pCLK_BASE->PCLK_TCZ);
	dbg("PCLK_LCD0 is 0x%08x\n", pCLK_BASE->PCLK_LCD0);
	dbg("PCLK_LCD1 is 0x%08x\n", pCLK_BASE->PCLK_LCD1);
	dbg("PCLK_LCDSI is 0x%08x\n", pCLK_BASE->PCLK_LCDSI);
	dbg("PCLK_CIFMC is 0x%08x\n", pCLK_BASE->PCLK_CIFMC);
	dbg("PCLK_CIFSC is 0x%08x\n", pCLK_BASE->PCLK_CIFSC);
	dbg("PCLK_OUT0 is 0x%08x\n", pCLK_BASE->PCLK_OUT0);
	dbg("PCLK_OUT1 is 0x%08x\n", pCLK_BASE->PCLK_OUT1);
	dbg("PCLK_HDMI is 0x%08x\n", pCLK_BASE->PCLK_HDMI);
	dbg("PCLK_USB11H is 0x%08x\n", pCLK_BASE->PCLK_USB11H);
	dbg("PCLK_SDMMC0 is 0x%08x\n", pCLK_BASE->PCLK_SDMMC0);
	dbg("PCLK_MSTICK is 0x%08x\n", pCLK_BASE->PCLK_MSTICK);
	dbg("PCLK_I2C is 0x%08x\n", pCLK_BASE->PCLK_I2C);
	dbg("PCLK_UART0 is 0x%08x\n", pCLK_BASE->PCLK_UART0);
	dbg("PCLK_UART1 is 0x%08x\n", pCLK_BASE->PCLK_UART1);
	dbg("PCLK_UART2 is 0x%08x\n", pCLK_BASE->PCLK_UART2);
	dbg("PCLK_UART3 is 0x%08x\n", pCLK_BASE->PCLK_UART3);
	dbg("PCLK_UART4 is 0x%08x\n", pCLK_BASE->PCLK_UART4);
	dbg("PCLK_UART5 is 0x%08x\n", pCLK_BASE->PCLK_UART5);
	dbg("PCLK_GPSB0 is 0x%08x\n", pCLK_BASE->PCLK_GPSB0);
	dbg("PCLK_GPSB1 is 0x%08x\n", pCLK_BASE->PCLK_GPSB1);
	dbg("PCLK_GPSB2 is 0x%08x\n", pCLK_BASE->PCLK_GPSB2);
	dbg("PCLK_GPSB3 is 0x%08x\n", pCLK_BASE->PCLK_GPSB3);
	dbg("PCLK_GPSB4 is 0x%08x\n", pCLK_BASE->PCLK_GPSB4);
	dbg("PCLK_GPSB5 is 0x%08x\n", pCLK_BASE->PCLK_GPSB5);
	dbg("PCLK_ADC is 0x%08x\n", pCLK_BASE->PCLK_ADC);
	dbg("PCLK_SPDIF is 0x%08x\n", pCLK_BASE->PCLK_SPDIF);
	dbg("PCLK_EHI0 is 0x%08x\n", pCLK_BASE->PCLK_EHI0);
	dbg("PCLK_EHI1 is 0x%08x\n", pCLK_BASE->PCLK_EHI1);
	dbg("PCLK_AUD is 0x%08x\n", pCLK_BASE->PCLK_AUD);
	dbg("PCLK_CAN is 0x%08x\n", pCLK_BASE->PCLK_CAN);
	dbg("PCLK_SDMMC1 is 0x%08x\n", pCLK_BASE->PCLK_SDMMC1);
	dbg("PCLK_DAI is 0x%08x\n", pCLK_BASE->PCLK_DAI);
	dbg("-----------------------------------------------------\n");

	dbg("PWR_OFF is 0x%08x\n", pPMU_BASE->PWROFF);
	dbg("HCLKEN0 is 0x%08x\n", pIOBUSCFG_BASE->HCLKEN0);
	dbg("HCLKEN1 is 0x%08x\n", pIOBUSCFG_BASE->HCLKEN1);
	dbg("HRSTEN0 is 0x%08x\n", pIOBUSCFG_BASE->HRSTEN0);
	dbg("HRSTEN1 is 0x%08x\n", pIOBUSCFG_BASE->HRSTEN1);
	dbg("-----------------------------------------------------\n");

	temp = (unsigned int*)VBUSC;
	dbg("VBUS Configuration Power Down Mode is 0x%08x\n", *temp);
	dbg("-----------------------------------------------------\n");

	temp = (unsigned int*)SDHC_SLOT0;
	dbg("SDHC_SLOT0 CLK is 0x%08x\n", *temp);
	temp = (unsigned int*)SDHC_SLOT1;
	dbg("SDHC_SLOT1 CLK is 0x%08x\n", *temp);
	temp = (unsigned int*)SDHC_SLOT2;
	dbg("SDHC_SLOT2 CLK is 0x%08x\n", *temp);
	temp = (unsigned int*)SDHC_SLOT3;
	dbg("SDHC_SLOT3 CLK is 0x%08x\n", *temp);
	dbg("-----------------------------------------------------\n");

	temp = (unsigned int*)GRPBUS_PWRDOWN;
	dbg("GRPBUS_PWRDOWN CLK is 0x%08x\n", *temp);
	dbg("-----------------------------------------------------\n");

	temp = (unsigned int*)DDIBUS_PWDN;
	dbg("DDIBUS_PWDN CLK is 0x%08x\n", *temp);
	dbg("-----------------------------------------------------\n");

	return;
}

static void turn_off_unused_internal_phy(void)
{
	int ret;

	/* Turn off bit1(HDMI), bit2(LVDS), bit4(SATA) in PWROFF register */
	ret = tca_ckc_setpmupwroff(PMU_HDMIPHY, 0);
	ret = tca_ckc_setpmupwroff(PMU_LVDSPHY, 0);
	ret = tca_ckc_setpmupwroff(PMU_SATAPHY, 0);

	return;
}

static void turn_off_unused_clock(void)
{
	/* Close PCLK_OUT0 */
	tca_ckc_setperi(PERI_OUT0, DISABLE, 0, PCDIRECTXIN);
	/* Close PCLK_HDMI */
	tca_ckc_setperi(PERI_HDMI, DISABLE, 0, PCUSBPHY);
	/* Close PCLK_CAN */
	tca_ckc_setperi(PERI_CAN, DISABLE, 0, PCDIRECTXIN);
	/* Close PCLK_USB11H */
	tca_ckc_setperi(PERI_USB11H, DISABLE, 0, PCDIRECTXIN);

	/* Close USB11H clock */
	tca_ckc_setiobus(RB_USB11H, 0);
	/* Close NFC Controller clock */
	tca_ckc_setiobus(RB_NFCCONTROLLER, 0);

	return;
}

static int __init clock_glitch_init(void)
{
	int err;

	clock_glitch_device = platform_device_register_simple("clock_glitch",
						 0, 0, 0);

	dbg("Platform bus : clock_glitch device!\n");

	err = driver_register(&clock_glitch_drv);

	dbg("Platform bus : clock glitch driver\n");

	pCLK_BASE = (PCKC)((unsigned int) &HwCLK_BASE);
	pPMU_BASE = (PPMU)((unsigned int) &HwPMU_BASE);
	pIOBUSCFG_BASE = (PIOBUSCFG)((unsigned int) &HwIOBUSCFG_BASE);

	/* Turn off unused clocks */
	turn_off_unused_clock();
	/* Power off unused internal phy */
	turn_off_unused_internal_phy();

	dump_clock_registers_content();
	return err;
}

static void __exit clock_glitch_exit(void)
{
	return;
}

late_initcall(clock_glitch_init);
module_exit(clock_glitch_exit);

MODULE_DESCRIPTION("TCC9201 Clock Glitch Driver");
MODULE_LICENSE("GPL");

