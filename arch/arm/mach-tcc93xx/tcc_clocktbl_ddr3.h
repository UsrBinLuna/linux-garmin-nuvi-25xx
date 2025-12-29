/*
 * arch/arm/mach-tcc93xx/tcc_clocktbl_ddr3.h
 *
 * TCC93xx cpufreq driver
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
	{  180000, DIRECTPLL2},		// PLL2/36
	{  240000, DIRECTPLL1},		// PLL1/32
	{  270000, DIRECTPLL2},
	{  320000, DIRECTPLL1},
	{  360000, DIRECTPLL2},
	{  480000, DIRECTPLL1},
	{  540000, DIRECTPLL2},
	{  648000, DIRECTPLL2},
	{  768000, DIRECTPLL1},
	{  810000, DIRECTPLL2},
	{  960000, DIRECTPLL1},
	{ 1080000, DIRECTPLL2},
	{ 1280000, DIRECTPLL1},
	{ 1450000, DIRECTPLL5},		// PLL5/4
	{ 1620000, DIRECTPLL2},
	{ 1920000, DIRECTPLL1},
	{ 2160000, DIRECTPLL2},		// PLL2/3
	{ 2500000, DIRECTPLL4},		// PLL4/2
	{ 2900000, DIRECTPLL5},		// PLL5/2
	{ 3240000, DIRECTPLL2},
	{ 3840000, DIRECTPLL1},
};
#endif

#ifdef CALLED_BY_CPUFREQ_C_FILE

static struct tcc_freq_table_t gtClockLimitTable[] = {
	/*  CPU  /   DDI  /   MEM /   GPU  /   IO   /  VBUS  /  VCOD  /   SMU */
	{  36000, 1080000, 125000,  960000,  160000,  960000,  960000,  360000 },
	{  54000, 1080000, 125000,  960000,  240000,  960000,  960000,  360000 },
	{  72000, 1080000, 125000,  960000,  384000,  960000,  960000,  360000 },
//	{  90000, 1080000, 125000,  960000,  480000,  960000,  960000,  360000 },
//	{ 108000, 1080000, 125000,  960000,  553000,  960000,  960000,  360000 },
	{ 126000, 1080000, 125000,  960000,  640000,  960000,  960000,  360000 },
	{ 144000, 1440000, 125000,  960000,  960000,  960000,  960000,  360000 },
	{ 200000, 1440000, 125000, 1280000, 1280000,  960000,  960000,  750000 },
	{ 300000, 1920000, 166000, 1440000, 1280000,  960000,  960000, 1215000 },
	{ 400000, 1920000, 198000, 1920000, 1440000,  960000,  960000, 1215000 },
	{ 500000, 1920000, 240000, 1920000, 1440000,  960000,  960000, 1250000 },
	{ 600000, 2560000, 300000, 2560000, 1920000,  960000,  960000, 1500000 },
	{ 700000, 3240000, 350000, 2560000, 1920000,  960000,  960000, 1750000 },
	{ 800000, 3840000, 400000, 2560000, 1920000,  960000,  960000, 2000000 },
};

const struct tcc_freq_table_t gtCameraClockLimitTable[] =
{
	{ 144000, 1440000, 166000, 1440000,       0,       0,       0,       0 },
	{ 144000, 1440000, 166000, 1440000,       0,       0,       0,       0 }
};

const struct tcc_freq_table_t gtVpuHighClockLimitTable[] = {
	{ 144000, 1920000, 125000, 1440000,       0, 1440000, 1280000,       0 },	//D1,		// 720 x 480
	{ 294000, 1920000, 198000, 1920000,       0, 1920000, 1440000,       0 },	//HD720P,	// 1280 x 720
	{ 600000, 3300000, 330000, 2160000,       0, 3300000, 2200000,       0 }, 	//HD1080P,	// 1920 x 1080
};

const struct tcc_freq_table_t gtVpuNormalClockLimitTable[] =
{
	{ 144000, 1440000, 125000, 1440000,       0, 1440000, 1280000,       0 },	//D1,		// 720 x 480
	{ 294000, 1920000, 198000, 1920000,       0, 1920000, 1440000,       0 },	//HD720P,	// 1280 x 720
	{ 600000, 3300000, 330000, 2160000,       0, 3300000, 2200000,       0 }, 	//HD1080P,	// 1920 x 1080
};

const struct tcc_freq_table_t gtJpegClockLimitTable[]= {
	{      0, 1660000, 166000, 1440000,       0,  830000, 1080000,       0 }, //D1,	
	{      0, 1660000, 166000, 1440000,       0, 1080000, 1080000,       0 }  //HD720P
};

const struct tcc_freq_table_t gtJpegMaxClockLimitTable = {
	  600000, 3300000, 330000, 2160000, 	  0, 3300000, 2200000, 		0		   	
};

const struct tcc_freq_table_t gtHdmiClockLimitTable = {
	  800000, 3840000, 400000,       0,       0,       0,       0,       0
};

const struct tcc_freq_table_t gtMaliClockLimitTable = {
	  144000,       0, 198000, 2160000,       0,       0,       0,       0
};

const struct tcc_freq_table_t stFBClockLimitTable = {
//	       0, 1080000, 125000,  960000,  960000,       0,       0,       0 	// RGB565
	       0, 1080000, 125000,  960000,  960000,       0,       0,       0 	// RGB888
};

const struct tcc_freq_table_t gtTvClockLimitTable = {
	  294000, 3600000, 360000,            0,       0,           0,            0,       0
};

const struct tcc_freq_table_t gtEthernetClockLimitTable = {
	  720000, 3600000, 360000, 2160000, 	  1920000, 0, 0,		 1800000
};

const struct tcc_freq_table_t gtBtClockLimitTable = {
	  500000,       0, 166000,       0,       0,       0,       0,       0
};

const struct tcc_freq_table_t gtUSBClockLimitTable = {
	  720000,       0, 360000,       0, 1920000,       0,       0,       0
};

const struct tcc_freq_table_t gtAppClockLimitTable = {
	  720000,       0, 360000,       0,       0,       0,       0,       0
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

#endif

