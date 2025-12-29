/*
 * arch/arm/mach-tcc92x/tcc_clocktbl_ddr2.h
 *
 * TCC92xx cpufreq driver
 *
 * Copyright (C) 2009 Telechips, Inc.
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

#ifdef CALLED_BY_CLOCK_C_FILE
static struct freqclk_table clk_table[] = {
	{   40000, DIRECTXIN},
	{   60000, DIRECTXIN},
	{  160000, DIRECTPLL1}, // PLL1/24
	{  240000, DIRECTPLL1}, // PLL1/16
	{  320000, DIRECTPLL1}, // PLL1/12
	{  360000, DIRECTPLL2}, // PLL3/12
	{  480000, DIRECTPLL1}, // PLL1/8
	{  540000, DIRECTPLL2}, // PLL2/8
	{  640000, DIRECTPLL1}, // PLL1/6
	{  720000, DIRECTPLL2}, // PLL2/6
	{  864000, DIRECTPLL2}, // PLL2/5  <= GRP/MEM Bus must not use.!!
	{  960000, DIRECTPLL1}, // PLL1/6
	{ 1080000, DIRECTPLL2}, // PLL3/4
	{ 1280000, DIRECTPLL1}, // PLL1/3  <= GRP/MEM Bus must not use.!!
	{ 1440000, DIRECTPLL2}, // PLL2/3  <= GRP/MEM Bus must not use.!!
	{ 1920000, DIRECTPLL1}, // PLL1/2
	{ 2160000, DIRECTPLL2}, // PLL3/2
	#if defined(CONFIG_TCC_CLK_720_330) || defined(CONFIG_TCC_CLK_720_360)
	{ 2200000, DIRECTPLL3}, // PLL3/2
	{ 3300000, DIRECTPLL3}, // PLL3/2
	#endif
	#if defined(CONFIG_TCC_CLK_720_360)
	{ 3600000, DIRECTPLL3}, // PLL3/2
	#endif
};
#endif

#ifdef CALLED_BY_CPUFREQ_C_FILE

#ifdef CONFIG_COMPASS_CPU_ADJUSTER
static struct tcc_freq_table_t gtPerformaceClockLimitTable[] = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	{ 720000, 3600000, 360000, 2160000, 1920000, 3300000, 2200000, 1800000 },
	{ 720000, 3300000, 330000, 2160000, 1920000, 2880000, 2160000, 1800000 },
	{ 600000, 2900000, 290000, 2160000, 1920000, 2160000, 2160000, 1800000 },
	{ 500000, 2400000, 240000, 1920000, 1440000, 2160000, 1660000, 1250000 },
};
#else
static struct tcc_freq_table_t gtPerformaceClockLimitTable = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 1000000)
	 1000000, 3600000, 360000, 2160000, 1920000, 3300000, 2200000, 1800000
	#elif (TCC_CPU_FREQ_ONDEMAND_MAX >= 720000)
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000, 3600000, 360000, 2160000, 1920000, 3300000, 2200000, 1800000
	#else
	  720000, 3300000, 330000, 2160000, 1920000, 3300000, 2200000, 1800000
	#endif
	#elif (TCC_CPU_FREQ_ONDEMAND_MAX >= 600000)
	  600000, 2900000, 290000, 2160000, 1920000, 2160000, 1920000, 1500000
	#else
	  500000, 2400000, 240000, 1920000, 1440000, 2160000, 1660000, 1250000
	#endif
};
#endif

static struct tcc_freq_table_t gtClockLimitTable[] = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	{  36000, 1080000, 125000,  960000,  160000,  960000,  960000,  360000 },	// 1050
	{  54000, 1080000, 125000,  960000,  240000,  960000,  960000,  360000 },	// 1050
	{  72000, 1080000, 125000,  960000,  384000,  960000,  960000,  360000 },	// 1050
//	{  90000, 1080000, 125000,  960000,  480000,  960000,  960000,  360000 },	// 1050
//	{ 108000, 1080000, 125000,  960000,  553000,  960000,  960000,  360000 },	// 1050
	{ 126000, 1080000, 125000,  960000,  640000,  960000,  960000,  360000 },	// 1050
	{ 144000, 1440000, 125000,  960000,  960000,  960000,  960000,  360000 },	// 1050
	{ 294000, 1440000, 125000, 1280000, 1280000,  960000,  960000,  750000 },	// 1100
	{ 364500, 1920000, 166000, 1440000, 1280000,  960000,  960000, 1215000 },	// 1100
	{ 425250, 1920000, 198000, 1920000, 1440000,  960000,  960000, 1215000 },	// 1150
	{ 500000, 1920000, 240000, 1920000, 1440000,  960000,  960000, 1250000 },	// 1200
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 600000)
	#if defined(CONFIG_MACH_LEO)
	{ 600000, 2900000, 290000, 2160000, 1920000, 2160000, 2160000, 1800000 },   // 1300
	#else
	{ 600000, 2160000, 290000, 1920000, 1920000, 2160000, 1920000, 1500000 },   // 1300
	#endif
	#endif
	#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	#if (TCC_CPU_FREQ_NORMAL_MAX == 660000)
	{ 660000, 3300000, 330000, 2160000, 1920000, 2160000, 1920000, 1650000 },   // 1360
	#endif
	#endif
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 720000)
	#ifdef CONFIG_TCC_CLK_720_360
	#if defined(CONFIG_MACH_LEO)
	{ 720000, 3600000, 360000, 2160000, 1920000, 3300000, 2200000, 1800000 },   // 1420
	#else
	{ 720000, 3600000, 360000, 2160000, 1920000, 3600000, 2400000, 1800000 },   // 1420
	#endif
	#else
	{ 720000, 3300000, 330000, 2160000, 1920000, 3300000, 2200000, 1800000 },   // 1420
	#endif
	#endif
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 800000)
	{ 800000, 3300000, 330000, 2160000, 1920000, 3300000, 2200000, 2000000 },   // 1500
	#endif
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 900000)
	{ 900000, 3300000, 330000, 2160000, 1920000, 3300000, 2200000, 2250000 },   // 1600
	#endif
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 1000000)
	{1000000, 3300000, 330000, 2160000, 1920000, 3300000, 2200000, 2500000 },   // 1700
	#endif
};

//sync with gtJpegClockLimitTable
const struct tcc_freq_table_t gtCameraClockLimitTable[] =
{
	{ 144000, 1440000, 166000, 1440000,       0,       0,       0,       0 },
	{ 294000, 1920000, 198000, 1920000,       0,       0,       0,       0 }
};

const struct tcc_freq_table_t gtVpuHighClockLimitTable[] = {
	{ 144000, 1920000, 125000, 1440000,       0, 1440000, 1280000,       0 },	//D1,		// 720 x 480
	{ 294000, 1920000, 198000, 1920000,       0, 1920000, 1440000,       0 },	//HD720P,	// 1280 x 720
#if defined(CONFIG_MACH_TCC8900)
	{ 600000, 3300000, 330000, 2160000,       0, 3300000, 2200000,       0 }, 	//HD1080P,	// 1920 x 1080
#endif
};

const struct tcc_freq_table_t gtVpuNormalClockLimitTable[] =
{
	{ 144000, 1440000, 125000, 1440000,       0, 1440000, 1280000,       0 },	//D1,		// 720 x 480
	{ 294000, 1920000, 198000, 1920000,       0, 1920000, 1440000,       0 },	//HD720P,	// 1280 x 720
	#if defined(CONFIG_MACH_TCC8900)
	{ 600000, 3300000, 330000, 2160000,       0, 3300000, 2200000,       0 }, 	//HD1080P,	// 1920 x 1080
	#endif
};

//sync with gtCameraClockLimitTable
const struct tcc_freq_table_t gtJpegClockLimitTable[]= {
	{      0, 1440000, 166000, 1440000,       0, 1440000, 1280000,       0 }, //D1,	
	{      0, 1920000, 198000, 1920000,       0, 1920000, 1440000,       0 }  //HD720P
};

const struct tcc_freq_table_t gtJpegMaxClockLimitTable = {
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 720000)
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000, 3600000, 360000, 2160000,       0, 3300000, 2200000,       0
	#else
	  720000, 3300000, 330000, 2160000,       0, 3300000, 2200000,       0
	#endif
	#elif (TCC_CPU_FREQ_ONDEMAND_MAX >= 600000)
	  600000, 2900000, 290000, 2160000,       0, 2160000, 1920000,       0
	#else
	  500000, 2400000, 240000, 1920000,       0, 2160000, 1660000,       0
	#endif
};

const struct tcc_freq_table_t gtHdmiClockLimitTable = {
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000, 3600000, 360000,       0,       0,       0,       0,       0
	#elif defined(CONFIG_TCC_CLK_720_330)
 	  720000, 3300000, 330000,       0,       0,       0,       0,       0
	#elif defined(CONFIG_TCC_CLK_600_300)
 	  600000, 2900000, 290000,       0,       0,       0,       0,       0
	#else
 	  500000, 2400000, 240000,       0,       0,       0,       0,       0
	#endif
};

const struct tcc_freq_table_t gtMaliClockLimitTable = {
	#if defined(CONFIG_TCC_CLK_720_360)
	  144000,       0, 198000, 2160000,       0,       0,       0,       0
	#elif defined(CONFIG_TCC_CLK_720_330)
	  144000,       0, 198000, 2160000,       0,       0,       0,       0
	#elif defined(CONFIG_TCC_CLK_600_300)
	  144000,       0, 198000, 2160000,       0,       0,       0,       0
	#else
	  144000,       0, 198000, 1920000,       0,       0,       0,       0
	#endif
};

const struct tcc_freq_table_t stFBClockLimitTable = {
//	       0, 1080000, 125000,  960000,  960000,       0,       0,       0 	// RGB565
	       0, 1080000, 125000,  960000,  960000,       0,       0,       0 	// RGB888
};

const struct tcc_freq_table_t gtTvClockLimitTable = {
	#if defined(CONFIG_TCC_CLK_720_360)
	  294000, 3600000, 360000,            0,       0,           0,            0,       0
	#elif defined(CONFIG_TCC_CLK_720_330)
	  294000, 3300000, 330000,            0,       0,           0,            0,       0
	#elif defined(CONFIG_TCC_CLK_600_300)
	  294000, 2900000, 290000,            0,       0,           0,            0,       0
	#else
	  294000, 2400000, 240000, 1920000,       0, 2160000, 1440000,       0
	#endif
};

const struct tcc_freq_table_t gtEthernetClockLimitTable = {
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000, 3600000, 360000, 2160000, 	  1920000, 0, 0,		 1800000
	#elif defined(CONFIG_TCC_CLK_720_330)
	  720000, 3300000, 330000, 2160000, 	  1920000, 0, 0,		 1800000
	#elif defined(CONFIG_TCC_CLK_600_300)
	  600000, 2900000, 290000, 2160000, 	  1920000, 0, 0,		 1500000
	#else
	  500000, 2400000, 240000, 1920000, 	  1440000, 0, 0,		 1250000
	#endif
};

const struct tcc_freq_table_t gtBtClockLimitTable = {
//	  500000,       0, 166000,       0,       0,       0,       0,       0
	 500000,       0,  240000,      0, 1440000,       0,       0, 1250000
};

const struct tcc_freq_table_t gtUSBClockLimitTable = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 720000)
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000, 0, 360000, 0, 1920000, 0, 0, 0
	#else
	  720000, 0, 330000, 0, 1920000, 0, 0, 0 
	#endif
	#elif (TCC_CPU_FREQ_ONDEMAND_MAX >= 600000)
	  600000, 0, 290000, 0, 1920000, 0, 0, 0 
	#else
	  500000, 0, 240000, 0, 1440000, 0, 0, 0
	#endif
};

const struct tcc_freq_table_t gtAppClockLimitTable = {
	#if (TCC_CPU_FREQ_ONDEMAND_MAX >= 720000)
	#if defined(CONFIG_TCC_CLK_720_360)
	  720000,       0, 360000,       0,       0,       0,       0,       0
	#else
	  720000,       0, 330000,       0,       0,       0,       0,       0
	#endif
	#elif (TCC_CPU_FREQ_ONDEMAND_MAX >= 600000)
	  600000,       0, 290000,       0,       0,       0,       0,       0
	#else
	  500000,       0, 240000,       0,       0,       0,       0,       0
	#endif
};

const struct tcc_freq_table_t gtRemoconClockLimitTable = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	        0,       0,      0,     0, 1920000,      0,       0,       0
};

//EXPORT_SYMBOL(gtPerformaceClockLimitTable);
//EXPORT_SYMBOL(gtClockLimitTable);
EXPORT_SYMBOL(gtCameraClockLimitTable);
EXPORT_SYMBOL(gtVpuHighClockLimitTable);
EXPORT_SYMBOL(gtVpuNormalClockLimitTable);
EXPORT_SYMBOL(gtJpegClockLimitTable);
EXPORT_SYMBOL(gtJpegMaxClockLimitTable);
EXPORT_SYMBOL(gtHdmiClockLimitTable);
EXPORT_SYMBOL(gtMaliClockLimitTable);
EXPORT_SYMBOL(stFBClockLimitTable);
EXPORT_SYMBOL(gtTvClockLimitTable);
EXPORT_SYMBOL(gtEthernetClockLimitTable);
EXPORT_SYMBOL(gtBtClockLimitTable);
EXPORT_SYMBOL(gtAppClockLimitTable);
EXPORT_SYMBOL(gtUSBClockLimitTable);
EXPORT_SYMBOL(gtRemoconClockLimitTable);
#endif

