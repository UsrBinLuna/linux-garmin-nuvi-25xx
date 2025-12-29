/*
 * linux/drivers/video/tcc_composite.c
 *
 * Author:  <linux@telechips.com>
 * Created: March 18, 2010
 * Description: TCC Component TV-Out Driver
 *
 * Copyright (C) 20010-2011 Telechips 
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see the file COPYING, or write
 * to the Free Software Foundation, Inc.,
 * 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/fb.h>
#include <linux/init.h>
#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/workqueue.h>
#include <linux/wait.h>
#include <linux/platform_device.h>
#include <linux/clk.h>
#include <linux/gpio.h>
#include <linux/cpufreq.h>
#include <asm/io.h>
#include <asm/uaccess.h>
#include <asm/div64.h>
#include <asm/mach/map.h>
#ifdef CONFIG_PM
#include <linux/pm.h>
#endif
#include <mach/bsp.h>
#include <mach/tca_ckc.h>
#ifdef CONFIG_HAS_EARLYSUSPEND
#include <linux/earlysuspend.h>
#endif
#include "tcc_composite.h"
#include "tcc_composite_internal.h"
#include <mach/tcc_composite_ioctl.h>
#include <mach/board-tccleo.h>
#include "tcc92xxfb.h"
#include <mach/tcc92xxfb_ioctrl.h>
#include <mach/tca_fb_output.h>


/*****************************************************************************

 VARIABLES

******************************************************************************/

extern char fb_power_state;
/* Debugging stuff */
#define LEO_DEBUG 0
#if LEO_DEBUG
#define dprintk(msg...)	printk( "tcc_composite: " msg);
#define dbg(format, arg...) printk("[LEO]tcc_composite: (%s:%d): " format "\n", __FUNCTION__, __LINE__, ## arg)
#define FN_IN dbg("Entry")
#define FN_OUT dbg("Exit")
#else
#define dprintk(msg...)
#define dbg(format, arg...)
#define FN_IN
#define FN_OUT
#endif
#define TCC_LCDC1_USE

static int		Composite_LCDC_Num = -1;
static PLCDC		pComposite_HwLCDC = NULL;
static PLCDC_CHANNEL	pComposite_HwLCDC_CH = NULL;
static int		count=0;
#define DEVICE_NAME		"composite"
#define MAJOR_ID		205
#define MINOR_ID		1

static struct clk *composite_lcdc0_clk;
static struct clk *composite_lcdc1_clk;
static struct clk *composite_dac_clk;

static TCC_COMPOSITE_MODE_TYPE tcc_composite_mode;

#if defined(CONFIG_CPU_FREQ_TCC92X) || defined (CONFIG_CPU_FREQ_TCC93XX)
extern struct tcc_freq_table_t gtTvClockLimitTable;
#endif

char tcc_composite_power_state = 0;

/*****************************************************************************

 FUNCTIONS

******************************************************************************/

extern char TCC_FB_LCDC_NumSet(char NumLcdc);

/*****************************************************************************
 Function Name : tcc_composite_set_lcdc()
******************************************************************************/
int tcc_composite_set_lcdc(int lcdc_num)
{
	dprintk("%s  new_mode:%d , before_mode:%d \n",__func__, lcdc_num, Composite_LCDC_Num);

	if(lcdc_num == Composite_LCDC_Num)
		return FALSE;
	
	if(lcdc_num)
	{
		Composite_LCDC_Num = 1;
		pComposite_HwLCDC = (volatile PLCDC)tcc_p2v(HwLCDC1_BASE);
		pComposite_HwLCDC_CH = (volatile PLCDC_CHANNEL)tcc_p2v(pComposite_HwLCDC->LI2C);
	}
	else
	{
		Composite_LCDC_Num = 0;
		pComposite_HwLCDC = (volatile PLCDC)tcc_p2v(HwLCDC0_BASE);
		pComposite_HwLCDC_CH = (volatile PLCDC_CHANNEL)tcc_p2v(pComposite_HwLCDC->LI0C);
	}
	FN_OUT;
	return TRUE;
}

/*****************************************************************************
 Function Name : tcc_composite_connect_lcdc()
******************************************************************************/
int tcc_composite_connect_lcdc(int lcdc_num)
{
	PDDICONFIG pHwDDICFG = (volatile PDDICONFIG)tcc_p2v(HwDDI_CONFIG_BASE);
	
	if(lcdc_num)
	{
		pHwDDICFG->NTSCPAL_SEL |= Hw0;	// LCDC1	- default
	}
	else
	{
		pHwDDICFG->NTSCPAL_SEL &= ~Hw0;	// LCDC0
	}
	FN_OUT;
}

/*****************************************************************************
 Function Name : tcc_composite_get_spec()
******************************************************************************/
void tcc_composite_get_spec(COMPOSITE_MODE_TYPE mode, COMPOSITE_SPEC_TYPE *spec)
{
	FN_IN;
	switch(mode)
	{
		case NTSC_M:
		case NTSC_M_J:
		case PAL_M:
		case NTSC_443:
		case PSEUDO_PAL:
			spec->composite_clk = 270000;
			spec->composite_bus_width = 8;
			spec->composite_lcd_width = 720;
			spec->composite_lcd_height = 480;
		#ifdef TCC_COMPOSITE_CCIR656
			spec->composite_LPW = 224 - 1; 					// line pulse width
			spec->composite_LPC = 720 * 2 - 1; 				// line pulse count (active horizontal pixel - 1)
			spec->composite_LSWC = 20 - 1;					// line start wait clock (the number of dummy pixel clock - 1)
			spec->composite_LEWC = 32 - 1;					// line end wait clock (the number of dummy pixel clock - 1)
		#else
			spec->composite_LPW = 212 - 1; 					// line pulse width
			spec->composite_LPC = 720 * 2 - 1; 				// line pulse count (active horizontal pixel - 1)
			spec->composite_LSWC = 32 - 1;					// line start wait clock (the number of dummy pixel clock - 1)
			spec->composite_LEWC = 32 - 1;					// line end wait clock (the number of dummy pixel clock - 1)
		#endif

			spec->composite_VDB = 0; 						// Back porch Vsync delay
			spec->composite_VDF = 0; 						// front porch of Vsync delay

			spec->composite_FPW1 = 1 - 1;					// TFT/TV : Frame pulse width is the pulse width of frmae clock
			spec->composite_FLC1 = 480 - 1;					// frmae line count is the number of lines in each frmae on the screen
			spec->composite_FSWC1 = 37 - 1;					// frmae start wait cycle is the number of lines to insert at the end each frame
			spec->composite_FEWC1 = 7 - 1;					// frame start wait cycle is the number of lines to insert at the begining each frame
			spec->composite_FPW2 = 1 - 1;					// TFT/TV : Frame pulse width is the pulse width of frmae clock
			spec->composite_FLC2 = 480 - 1;					// frmae line count is the number of lines in each frmae on the screen
			spec->composite_FSWC2 = 38 - 1;					// frmae start wait cycle is the number of lines to insert at the end each frame
			spec->composite_FEWC2 = 6 - 1; 					// frame start wait cycle is the number of lines to insert at the begining each frame
			break;

		case NTSC_N:
		case NTSC_N_J:
		case PAL_N:
		case PAL_B:
		case PAL_G:
		case PAL_H:
		case PAL_I:
		case PSEUDO_NTSC:		
			spec->composite_clk = 270000;
			spec->composite_bus_width = 8;
			spec->composite_lcd_width = 720;
			spec->composite_lcd_height = 576;
			spec->composite_LPW = 128 - 1; 					// line pulse width
			spec->composite_LPC = 720 * 2 - 1; 				// line pulse count (active horizontal pixel - 1)
			spec->composite_LSWC = 138 - 1;					// line start wait clock (the number of dummy pixel clock - 1)
			spec->composite_LEWC = 22 - 1;					// line end wait clock (the number of dummy pixel clock - 1)

			spec->composite_VDB = 0; 						// Back porch Vsync delay
			spec->composite_VDF = 0; 						// front porch of Vsync delay
				
			spec->composite_FPW1 = 1 - 1;					// TFT/TV : Frame pulse width is the pulse width of frmae clock
			spec->composite_FLC1 = 576 - 1;					// frmae line count is the number of lines in each frmae on the screen
			spec->composite_FSWC1 = 43 -1;					// frmae start wait cycle is the number of lines to insert at the end each frame
			spec->composite_FEWC1 = 5 - 1;					// frame start wait cycle is the number of lines to insert at the begining each frame
			spec->composite_FPW2 = 1 - 1;					// TFT/TV : Frame pulse width is the pulse width of frmae clock
			spec->composite_FLC2 = 576 - 1;					// frmae line count is the number of lines in each frmae on the screen
			spec->composite_FSWC2 = 44 - 1;					// frmae start wait cycle is the number of lines to insert at the end each frame
			spec->composite_FEWC2 = 4 - 1; 					// frame start wait cycle is the number of lines to insert at the begining each frame
			break;
	}
}

/*****************************************************************************
 Function Name : tcc_composite_set_lcd2tv()
******************************************************************************/
void tcc_composite_set_lcd2tv(COMPOSITE_MODE_TYPE type)
{
	FN_IN;
	COMPOSITE_SPEC_TYPE spec;
	unsigned int lcd_ctrl = 0;
	unsigned int lcd_peri = 0;

	#define LCDC_CLK_DIV 1
	
	tcc_composite_get_spec(type, &spec);
	
	#if defined(CONFIG_CPU_FREQ_TCC92X) || defined (CONFIG_CPU_FREQ_TCC93XX)
		tcc_cpufreq_set_limit_table(&gtTvClockLimitTable, TCC_FREQ_LIMIT_TV, 1);
	#endif

	if(Composite_LCDC_Num)
		lcd_peri = PERI_LCD1;
	else
		lcd_peri = PERI_LCD0;

	#if 1//defined(CONFIG_DRAM_DDR2)
		tca_ckc_setperi(lcd_peri, ENABLE, 270000, PCDIRECTPLL2);
	#else
		tca_ckc_setperi(lcd_peri, ENABLE, 270000, PCDIRECTPLL0);
	#endif
	
	#if defined(CONFIG_ARCH_TCC92X) && defined(CONFIG_TCC_OUTPUT_STARTER)
	{
		int wait_count = 0;

		BITCLR(pComposite_HwLCDC->LCTRL, HwLCTRL_LEN);
		while(ISSET(pComposite_HwLCDC->LSTATUS, HwLSTATUS_BUSY))
		{
			msleep(1);
			wait_count++;
			if(wait_count > 100)
			{
				break;
			}
		}
	}
	#endif

//	tcc_composite_wait_signal_disable(Composite_LCDC_Num);
	
	BITCSET(pComposite_HwLCDC->LCLKDIV, 0x01FF0000, (1 << 16));
	BITCSET(pComposite_HwLCDC->LCLKDIV, 0x000001FF, (LCDC_CLK_DIV/2));

	BITCSET(pComposite_HwLCDC->LHTIME1, 0x00003FFF, spec.composite_LPC);
	BITCSET(pComposite_HwLCDC->LHTIME1, 0x01FF0000, (spec.composite_LPW << 16));
	BITCSET(pComposite_HwLCDC->LHTIME2, 0x000001FF, spec.composite_LEWC);
	BITCSET(pComposite_HwLCDC->LHTIME2, 0x01FF0000, (spec.composite_LSWC << 16));
	
	BITCSET(pComposite_HwLCDC->LVTIME1, 0x00003FFF, spec.composite_FLC1);
	BITCSET(pComposite_HwLCDC->LVTIME1, 0x003F0000, (spec.composite_FPW1 << 16));
	BITCSET(pComposite_HwLCDC->LVTIME1, 0x03C00000, (spec.composite_VDF << 22));
	BITCSET(pComposite_HwLCDC->LVTIME1, 0xF8000000, (spec.composite_VDB << 27));
	
	BITCSET(pComposite_HwLCDC->LVTIME2, 0x01FF0000, (spec.composite_FSWC1 << 16));
	BITCSET(pComposite_HwLCDC->LVTIME2, 0x000001FF, spec.composite_FEWC1);
	
	BITCSET(pComposite_HwLCDC->LVTIME3, 0x00003FFF, spec.composite_FLC2);
	BITCSET(pComposite_HwLCDC->LVTIME3, 0x003F0000, (spec.composite_FPW2 << 16));
	
	BITCSET(pComposite_HwLCDC->LVTIME4, 0x01FF0000, (spec.composite_FSWC2 << 16));
	BITCSET(pComposite_HwLCDC->LVTIME4, 0x000001FF, spec.composite_FEWC2);
	
	BITCSET(pComposite_HwLCDC->LDS, 0x0000FFFF, spec.composite_lcd_width);
	BITCSET(pComposite_HwLCDC->LDS, 0xFFFF0000, (spec.composite_lcd_height << 16));

	BITCSET(lcd_ctrl, Hw29|Hw28, Hw29|Hw28);				// R2YMD - RGB to YCbCr Conversion Option
	BITCSET(lcd_ctrl, Hw23, Hw23);							// CKG - Clock Gating Enable for Timing Generator
	BITCSET(lcd_ctrl, Hw19|Hw18|Hw17|Hw16, Hw18|Hw17);		// PXDW - Pixel Data Width
	BITCSET(lcd_ctrl, Hw14, Hw14);							// IV - Inverted Vertical Sync
	BITCSET(lcd_ctrl, Hw13, Hw13);							// IH - Inverted Horizontal Sync
	BITCSET(lcd_ctrl, Hw12, Hw12);							// IP - Inverted Pixel Clock
	BITCSET(lcd_ctrl, Hw11, Hw11);							// CLEN - Clipping Enable
	BITCSET(lcd_ctrl, Hw10, Hw10);							// R2Y - RGB to YCbCr Converter Enable for OUPUT
	BITCSET(lcd_ctrl, Hw7, Hw7);							// TV - TV mode
	BITCSET(lcd_ctrl, Hw3|Hw2|Hw1, Hw3|Hw1);				// OVP
	BITCSET(lcd_ctrl, Hw0, Hw0);							// LEN - LCD Controller Enable
#ifdef TCC_COMPOSITE_CCIR656
	BITCSET(lcd_ctrl, Hw24, Hw24);							// 656 - CCIR 656 Mode
	BITCSET(lcd_ctrl, Hw19|Hw18|Hw17|Hw16, Hw19);			// PXDW - Pixel Data Width
	BITCSET(lcd_ctrl, Hw9, Hw9);							// DP - Double Pixel Data
#else
	BITCSET(lcd_ctrl, Hw19|Hw18|Hw17|Hw16, Hw18|Hw17);		// PXDW - Pixel Data Width
#endif

	BITCSET(pComposite_HwLCDC->LCTRL, 0xFFFFFFFF, lcd_ctrl);
}

/*****************************************************************************
 Function Name : tcc_composite_get_lcdsize()
******************************************************************************/
void tcc_composite_get_lcdsize(unsigned int *width, unsigned int *height)
{
	FN_IN;
	unsigned int lcdsize;
		
	lcdsize = pComposite_HwLCDC->LDS;

	*width = lcdsize & 0x0000FFFF;
	*height = lcdsize >>16;
	FN_OUT;
}

/*****************************************************************************
 Function Name : tcc_composite_change_formattype()
******************************************************************************/
COMPOSITE_LCDC_IMG_FMT_TYPE tcc_composite_change_formattype(TCC_COMPOSITE_FORMAT_TYPE g2d_format)
{
	COMPOSITE_LCDC_IMG_FMT_TYPE LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_MAX;

	switch(g2d_format)
	{
		case GE_YUV444_sp:
			break;

		case GE_YUV440_sp:
			break;
				
		case GE_YUV422_sp: 
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_YUV422SP;
			break;
				
		case GE_YUV420_sp:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_YUV420SP;
			break;

		case GE_YUV411_sp:
		case GE_YUV410_sp:
			break;

		case GE_YUV422_in:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_YUV422ITL0;
			break;

		case GE_YUV420_in:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_YUV420ITL0;
			break;

		case GE_YUV444_sq:
			break;
		case GE_YUV422_sq:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_YUV422SQ;
			break;

		case GE_RGB332:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB332;
			break;
				
		case GE_RGB444:
		case GE_ARGB4444:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB444;
			break;

		case GE_RGB454:
		case GE_ARGB3454:
			break;

		case GE_RGB555:
		case GE_ARGB1555:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB555;
			break;
		case GE_RGB565:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB565;
			break;
			
		case GE_RGB666:
		case GE_ARGB4666:
		case GE_ARGB6666:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB666;
			break;

		case GE_RGB888:
		case GE_ARGB4888:
		case GE_ARGB8888:
			LCDC_fmt = COMPOSITE_LCDC_IMG_FMT_RGB888;
			break;
	}
	FN_OUT;

	return LCDC_fmt;
}

/*****************************************************************************
 Function Name: tcc_composite_set_imagebase()
 Parameters
		: nType		: IMG_CH0, IMG_CH1, IMG_CH2
		: nBase0	: Base Address for Y Channel or RGB Channel
					: Valid for 3 Channel
		: nBase1	: Base Address for Cb(U)
					: Valid for IMG_CH0
		: nBase2	: Base Address for Cb(U) Channel
					: Valid for IMG_CH0
******************************************************************************/
void tcc_composite_set_imagebase(unsigned int type, unsigned int base0, unsigned int base1, unsigned int base2)
{
	FN_IN;
	switch (type) 
	{
		case	IMG_CH0 :
			BITCSET(pComposite_HwLCDC->LI0BA0, 0xFFFFFFFF, base0);
			BITCSET(pComposite_HwLCDC->LI0BA1, 0xFFFFFFFF, base1);
			BITCSET(pComposite_HwLCDC->LI0BA2, 0xFFFFFFFF, base2);			
			break;

		case	IMG_CH1 :
			BITCSET(pComposite_HwLCDC->LI1BA0, 0xFFFFFFFF, base0);
			break;

		case	IMG_CH2 :
			BITCSET(pComposite_HwLCDC->LI2BA0, 0xFFFFFFFF, base0);
			break;

		default	:
			break;
	}
	FN_OUT;
}

/*****************************************************************************
 Function Name : tcc_composite_get_offset()
******************************************************************************/
void tcc_composite_get_offset(COMPOSITE_LCDC_IMG_FMT_TYPE fmt, unsigned int width, unsigned int *offset0, unsigned int *offset1)
{
	FN_IN;
	switch(fmt)
	{
		case COMPOSITE_LCDC_IMG_FMT_1BPP:
		case COMPOSITE_LCDC_IMG_FMT_2BPP:
		case COMPOSITE_LCDC_IMG_FMT_4BPP:
		case COMPOSITE_LCDC_IMG_FMT_8BPP:
		case COMPOSITE_LCDC_IMG_FMT_RGB332:
			*offset0 = width;
			*offset1 = 0;
			break;
			
		case COMPOSITE_LCDC_IMG_FMT_RGB444:
		case COMPOSITE_LCDC_IMG_FMT_RGB565:
		case COMPOSITE_LCDC_IMG_FMT_RGB555:
			*offset0 = width * 2;
			*offset1 = 0;
			break;

		case COMPOSITE_LCDC_IMG_FMT_RGB888:
		case COMPOSITE_LCDC_IMG_FMT_RGB666:
			*offset0 = width * 4;
			*offset1 = 0;
			break;

		case COMPOSITE_LCDC_IMG_FMT_YUV420SP:
		case COMPOSITE_LCDC_IMG_FMT_YUV422SP:
			*offset0 = width;
			*offset1 = width/2;
			break;

		case COMPOSITE_LCDC_IMG_FMT_YUV422SQ:
			*offset0 = width * 2;
			*offset1 = 0;
			break;

		case COMPOSITE_LCDC_IMG_FMT_YUV420ITL0:
		case COMPOSITE_LCDC_IMG_FMT_YUV420ITL1:
		case COMPOSITE_LCDC_IMG_FMT_YUV422ITL0:
		case COMPOSITE_LCDC_IMG_FMT_YUV422ITL1:
			*offset0 = width;
			*offset1 = width;
			break;
	}
	FN_OUT;
}

/*****************************************************************************
 Function Name: tcc_composite_set_imageinfo()
 Parameters
		: nType		: IMG_CH0, IMG_CH1, IMG_CH2
		: nHPos		: Horizontal Position
		: nVPos		: Vertical Position
		: nOffset0	: Horizontal Pixel Offset for Y Channel or RGB Channel
		: nOffset1	: Horizontal Pixel Offset for UV Channel
					: Valid for IMG_CH0
		: nHScale	: Horizontal Scale Factor
		: nVScale	: Vertical Scale Factor
		: nFormat	: Endian / YUV / BPP Setting
					: [3:0]	: BPP Information
					: [6:4]	: YUV Format Information
					: [7]		: Endian Information
******************************************************************************/
unsigned int tcc_composite_set_imageinfo (unsigned int flag, unsigned int type, unsigned int width, unsigned int height, unsigned int hpos, unsigned int vpos, unsigned int hoffset0, unsigned int hoffset1, unsigned int hscale, unsigned int vscale)
{
	FN_IN;
	unsigned int uiCH0Position = 0;
	
	switch (type) 
	{
		case IMG_CH0 :
			if(flag & SET_IMAGE_SIZE)
			{
				BITCSET(pComposite_HwLCDC->LI0S, 0xFFFF0000, (height << 16));
				BITCSET(pComposite_HwLCDC->LI0S, 0x0000FFFF, width);
			}

			if(flag & READ_IMAGE_POSITION)
			{
				uiCH0Position = (unsigned int)pComposite_HwLCDC->LI0P;
			}

			if(flag & SET_IMAGE_POSITION)
			{
				BITCSET(pComposite_HwLCDC->LI0P, 0x0000FFFF, hpos);
				BITCSET(pComposite_HwLCDC->LI0P, 0xFFFF0000, (vpos << 16));
			}	

			if(flag & SET_IMAGE_OFFSET)
			{
				BITCSET(pComposite_HwLCDC->LI0O, 0x0000FFFF, hoffset0);
				BITCSET(pComposite_HwLCDC->LI0O, 0xFFFF0000, (hoffset1 << 16));
			}	

			if(flag & SET_IMAGE_SCALE)
			{
				BITCSET(pComposite_HwLCDC->LI0SR, HwLISCALE_X, hscale);
				BITCSET(pComposite_HwLCDC->LI0SR, HwLISCALE_Y, (vscale << 4));
			}
			break;
			
		case IMG_CH1 :
			if(flag & SET_IMAGE_SIZE)
			{
				BITCSET(pComposite_HwLCDC->LI1S, 0xFFFF0000, (height << 16));
				BITCSET(pComposite_HwLCDC->LI1S, 0x0000FFFF, width);
			}	

			if(flag & SET_IMAGE_POSITION)
			{
				BITCSET(pComposite_HwLCDC->LI1P, 0x0000FFFF, hpos);
				BITCSET(pComposite_HwLCDC->LI1P, 0xFFFF0000, (vpos << 16));
			}	

			if(flag & SET_IMAGE_OFFSET)
			{
				BITCSET(pComposite_HwLCDC->LI1O, 0x0000FFFF, hoffset0);
			}	

			if(flag & SET_IMAGE_SCALE)
			{
				BITCSET(pComposite_HwLCDC->LI1SR, 0x0000000F, hscale);
				BITCSET(pComposite_HwLCDC->LI1SR, 0x000000F0, (vscale << 4));
			}	
			break;
			
		case IMG_CH2 :
			if(flag & SET_IMAGE_SIZE)
			{
				BITCSET(pComposite_HwLCDC->LI2S, 0xFFFF0000, (height << 16));
				BITCSET(pComposite_HwLCDC->LI2S, 0x0000FFFF, width);
			}

			if(flag & SET_IMAGE_POSITION)
			{
				BITCSET(pComposite_HwLCDC->LI2P, 0x0000FFFF, hpos);
				BITCSET(pComposite_HwLCDC->LI2P, 0xFFFF0000, (vpos << 16));
			}

			if(flag & SET_IMAGE_OFFSET)
			{
				BITCSET(pComposite_HwLCDC->LI2O, 0x0000FFFF, hoffset0);
			}

			if(flag & SET_IMAGE_SCALE)
			{
				BITCSET(pComposite_HwLCDC->LI2SR, 0x0000000F, hscale);
				BITCSET(pComposite_HwLCDC->LI2SR, 0x000000F0, (vscale << 4));
			}
			break;

		default	:
			break;
	}
	FN_OUT;
	return uiCH0Position;
}

/*****************************************************************************
 Function Name : tcc_composite_set_imagectrl()
******************************************************************************/
void tcc_composite_set_imagectrl(unsigned int flag, unsigned int type, COMPOSITE_LCDC_IMG_CTRL_TYPE *imgctrl)
{
	FN_IN;
	unsigned int IMG_Ctrl_reg;
	
	switch (type) 
	{
		case IMG_CH0:
			IMG_Ctrl_reg = pComposite_HwLCDC->LI0C;
			break;

		case IMG_CH1:
			IMG_Ctrl_reg = pComposite_HwLCDC->LI1C;
			break;

		case IMG_CH2:
			IMG_Ctrl_reg = pComposite_HwLCDC->LI2C;
			break;

		default:
			return;
	}

	if(flag & SET_IMAGE_INTL)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_INTL, (imgctrl->INTL<<31));
	}
	if(flag & SET_IMAGE_AEN)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_AEN, (imgctrl->AEN<<30));
	}
	if(flag & SET_IMAGE_CEN)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_CEN, (imgctrl->CEN<<29));
	}
	if(flag & SET_IMAGE_IEN)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_IEN, (imgctrl->IEN<<28));
	}
	if(flag & SET_IMAGE_SRC)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_SRC, (imgctrl->SRC<<27));
	}			
	if(flag & SET_IMAGE_AOPT)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_AOPT, (imgctrl->AOPT<<25));
	}
	if(flag & SET_IMAGE_ASEL)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_ASEL, (imgctrl->ASEL<<24));
	}
	if(flag & SET_IMAGE_UPD)
	{
		#if defined(CONFIG_ARCH_TCC93XX)
		BITCSET(IMG_Ctrl_reg, HwLIC_UPD, (imgctrl->UPD<<16));
		#endif
	}
	if(flag & SET_IMAGE_PD)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_PD, (imgctrl->PD<<15));
	}
	if(flag & SET_IMAGE_Y2RMD)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_Y2RMD, (imgctrl->Y2RMD<<9));
	}
	if(flag & SET_IMAGE_Y2R)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_Y2R, (imgctrl->Y2R<<8));
	}
	if(flag & SET_IMAGE_BR)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_BR, (imgctrl->BR<<7));
	}
	if(flag & SET_IMAGE_FMT)
	{
		BITCSET(IMG_Ctrl_reg, HwLIC_FMT, (imgctrl->FMT));
	}

	switch (type) 
	{
		case IMG_CH0:
			pComposite_HwLCDC->LI0C = IMG_Ctrl_reg;
			break;

		case IMG_CH1:
			pComposite_HwLCDC->LI1C = IMG_Ctrl_reg;
			break;

		case IMG_CH2:
			pComposite_HwLCDC->LI2C = IMG_Ctrl_reg;
			break;

		default:
			return;
	}
	FN_OUT;
}

/*****************************************************************************
 Function Name : tcc_composite_update()
******************************************************************************/
void tcc_composite_update(TCC_COMPOSITE_DISPLAY_TYPE* update)
{
	dprintk("%s\n", __func__);

	COMPOSITE_LCDC_IMG_CTRL_TYPE ImgCtrl;
	unsigned int Y_offset, UV_offset;
	unsigned int img_widht = 0, img_height = 0, win_offset_x = 0, win_offset_y = 0;
	unsigned int lcd_w = 0, lcd_h =0;
	unsigned int lcd_ctrl_flag;
	
	tcc_composite_get_lcdsize(&lcd_w, &lcd_h);

	//printk("lcd_w : %d, lcd_h %d \n", lcd_w, lcd_h);
	//printk("update_set->pbuffY : %x, update_set->pbuffU : %x, update_set->pbuffV  : %x \n",update_set->pbuffY, update_set->pbuffU, update_set->pbuffV );

	// Set LCD Image channel 0 
	memset((void*)&ImgCtrl, NULL, sizeof(COMPOSITE_LCDC_IMG_CTRL_TYPE));

	ImgCtrl.INTL = TRUE;
	ImgCtrl.IEN = update->enable;
	ImgCtrl.FMT = tcc_composite_change_formattype(update->fmt);

	if(ImgCtrl.FMT >= COMPOSITE_LCDC_IMG_FMT_YUV420SP)
		ImgCtrl.Y2R = TRUE;
	else
		ImgCtrl.Y2R = FALSE;

	ImgCtrl.UPD = TRUE;
	
	tcc_composite_set_imagebase(IMG_CH0, (unsigned int)update->pbuffY, (unsigned int)update->pbuffU, (unsigned int)update->pbuffV);
	tcc_composite_get_offset(ImgCtrl.FMT, update->frame_pix_width, &Y_offset, &UV_offset);

	if(update->img_pix_width > lcd_w)
	{
		win_offset_x = 0;
		img_widht = lcd_w;
	}
	else
	{
		img_widht = update->img_pix_width;
		win_offset_x = (lcd_w - img_widht)/2;
	}

	if(update->img_pix_height > lcd_h)
	{
		win_offset_y = 0;
		img_height = lcd_h;
	}
	else
	{
		img_height = update->img_pix_height;
		win_offset_y = (lcd_h - img_height)/2; 
	}
		
	if(update->src_off_sx)
		win_offset_x = update->src_off_sx;

	if(update->src_off_sy)
		win_offset_y =  update->src_off_sy; 
	
	if(ImgCtrl.INTL)
		win_offset_y = win_offset_y/2;

	dprintk("%s, img_widht:%d, img_height:%d, win_offset_x:%d, win_offset_y:%d\n", __func__, img_widht, img_height, win_offset_x, win_offset_y);
	
	lcd_ctrl_flag = SET_IMAGE_INTL |
					SET_IMAGE_UPD |
					SET_IMAGE_IEN |
					SET_IMAGE_Y2R |
					SET_IMAGE_FMT |
					SET_IMAGE_CEN |
					SET_IMAGE_AEN |
					SET_IMAGE_ASEL;

	tcc_composite_set_imageinfo(SET_IMAGE_ALL, IMG_CH0, img_widht, img_height, win_offset_x, win_offset_y, Y_offset, UV_offset, 0, 0);
	tcc_composite_set_imagectrl(lcd_ctrl_flag, IMG_CH0, &ImgCtrl);

	BITCSET(pComposite_HwLCDC->LCTRL, HwLCTRL_LEN, HwLCTRL_LEN);
}

/*****************************************************************************
 Function Name : tcc_composite_set_interrupt()
******************************************************************************/
void tcc_composite_set_interrupt(unsigned int onoff, unsigned int lcdc)
{	 
	FN_IN;
	unsigned int LCDC_INTbit;
	volatile PPIC pHwPIC = (volatile PPIC)tcc_p2v(HwPIC_BASE);

	dprintk("%s, onoff=%d, lcdc=%d\n", __func__, onoff, lcdc);

	if(lcdc)
		LCDC_INTbit = HwINT0_LCD1;
	else
		LCDC_INTbit = HwINT0_LCD0;

	if(onoff == 1)
	{
		if(pComposite_HwLCDC)
			BITCSET(pComposite_HwLCDC->LIM, 0xFFFFFFFF, HwLSTATUS_RU);

		BITSET(pHwPIC->POL0, LCDC_INTbit);
		BITSET(pHwPIC->SEL0, LCDC_INTbit);
		BITSET(pHwPIC->MODE0, LCDC_INTbit);
		BITSET(pHwPIC->IEN0, LCDC_INTbit);
	}
	else
	{
		BITCLR(pHwPIC->IEN0, LCDC_INTbit);
	}
}

/*****************************************************************************
 Function Name : tcc_composite_get_mode()
******************************************************************************/
TCC_COMPOSITE_MODE_TYPE tcc_composite_get_mode(void)
{
	return tcc_composite_mode;
}

/*****************************************************************************
 Function Name : tcc_composite_enabled()
******************************************************************************/
int tcc_composite_enabled(void)
{
	volatile PPMU 		pHwPMU = (volatile PPMU)tcc_p2v(HwPMU_BASE);
	volatile PNTSCPAL 	pHwTVE = (volatile PNTSCPAL)tcc_p2v(HwTVE_BASE);
	volatile PNTSCPALOP pHwTVE_VEN = (volatile PNTSCPALOP)tcc_p2v(HwTVE_VEN_BASE);
	int iEnabled = 0;
	
	#if defined(CONFIG_ARCH_TCC92X)
	if(!(pHwPMU->PWROFF & Hw0))
	#elif defined(CONFIG_ARCH_TCC93XX)
	if(pHwPMU->PWROFF & Hw0)
	#endif
	{
		if(pHwTVE_VEN->VENCON & HwTVEVENCON_EN_EN)
		{
			iEnabled = 1;
		}
	}

	return iEnabled;
}

/*****************************************************************************
 Function Name : tcc_composite_end()
******************************************************************************/
void tcc_composite_end(void)
{
	dprintk("%s, LCDC_Num = %d \n", __func__, Composite_LCDC_Num);

	tcc_composite_set_interrupt(FALSE, Composite_LCDC_Num);
	internal_tve_enable(0, 0);

	#if defined(CONFIG_CPU_FREQ_TCC92X) || defined (CONFIG_CPU_FREQ_TCC93XX)
		tcc_cpufreq_set_limit_table(&gtTvClockLimitTable, TCC_FREQ_LIMIT_TV, 0);
	#endif
}

/*****************************************************************************
 Function Name : tcc_composite_start()
******************************************************************************/
void tcc_composite_start(TCC_COMPOSITE_MODE_TYPE mode)
{
	FN_IN;
	COMPOSITE_MODE_TYPE composite_mode;

	dprintk("%s mode=%d, lcdc_num=%d\n", __func__, mode, Composite_LCDC_Num);

	tcc_composite_mode = mode;

	if(mode == COMPOSITE_NTST_M)
		composite_mode = NTSC_M;
	else
		composite_mode = PAL_B;

	tcc_composite_connect_lcdc(Composite_LCDC_Num);
	tcc_composite_set_lcd2tv(composite_mode);

	internal_tve_enable(composite_mode, 1);
}

/*****************************************************************************
 Function Name : tcc_composite_clock_onoff()
******************************************************************************/
void tcc_composite_clock_onoff(char OnOff)
{
	dprintk("%s, OnOff = %d \n", __func__, OnOff);

	//if(tcc_composite_power_state == OnOff)
	//	return;
	
	if(OnOff)
	{
		tcc_composite_power_state = 1;
		
		if(Composite_LCDC_Num)
			clk_enable(composite_lcdc1_clk);
		else
			clk_enable(composite_lcdc0_clk);
		
		clk_enable(composite_dac_clk);

	}
	else
	{
		tcc_composite_power_state = 0;
		

		if(Composite_LCDC_Num)
			clk_disable(composite_lcdc1_clk);
		else		
			clk_disable(composite_lcdc0_clk);

		clk_disable(composite_dac_clk);
	}
}

/*****************************************************************************
 Function Name : tcc_composite_ioctl()
******************************************************************************/
static int tcc_composite_ioctl(struct inode *inode, struct file *file, unsigned int cmd, void *arg)
{
	TCC_COMPOSITE_START_TYPE start;
	TCC_COMPOSITE_MODE_TYPE type;
	TCC_COMPOSITE_DISPLAY_TYPE update;			
	
	dprintk("composite_ioctl IOCTRL[%d], lcdc_num=%d\n", cmd, Composite_LCDC_Num);

	switch(cmd)
	{
		case TCC_COMPOSITE_IOCTL_START:
			copy_from_user(&start,arg,sizeof(start));
			#if !defined(CONFIG_ARCH_TCC93XX) && !defined(CONFIG_TCC_OUTPUT_STARTER)
				if(start.lcdc == COMPOSITE_LCDC_0)
					TCC_FB_LCDC_NumSet(1);
				else
					TCC_FB_LCDC_NumSet(0);
			#endif

			TCC_OUTPUT_LCDC_OnOff(TCC_OUTPUT_COMPOSITE, start.lcdc, TRUE);

			if(start.lcdc != Composite_LCDC_Num)
			{
				tcc_composite_set_lcdc(start.lcdc);
				tcc_composite_clock_onoff(TRUE);
			}
			tcc_composite_start(start.mode);
			break;

		case TCC_COMPOSITE_IOCTL_UPDATE:
			copy_from_user(&update,arg,sizeof(update));
			tcc_composite_update(&update);									
			break;
			
		case TCC_COMPOSITE_IOCTL_END:
			#if !defined(CONFIG_ARCH_TCC93XX) && !defined(CONFIG_TCC_OUTPUT_STARTER)
				if(fb_power_state)	
					TCC_FB_LCDC_NumSet(1);
			#endif
			TCC_OUTPUT_LCDC_OnOff(TCC_OUTPUT_COMPOSITE, Composite_LCDC_Num, FALSE);			
			tcc_composite_end();
			break;

		default:
			printk(" Unsupported IOCTL!!!\n");
			break;			
	}

	FN_OUT;
	return 0;
}

/*****************************************************************************
 Function Name : tcc_composite_open()
******************************************************************************/
static int tcc_composite_open(struct inode *inode, struct file *filp)
{	
	FN_IN;
	dprintk("%s  \n", __func__);
	count = count + 1;
	gpio_set_value(GPIO_nVOUTPD,1);
	tcc_composite_clock_onoff(1);

	return 0;
}

/*****************************************************************************
 Function Name : tcc_composite_release()
******************************************************************************/
static int tcc_composite_release(struct inode *inode, struct file *file)
{
	FN_IN;
	dprintk(" %s  \n", __func__);
	count = count - 1;
	//LCD off
	#if defined(CONFIG_MACH_TCC9300ST)
	if(pComposite_HwLCDC)
		pComposite_HwLCDC->LI0C = 0 | HwLIC_UPD;
	#endif
	if(count!=0)
	{
		dprintk("some process still open device \n");
	}
	else
	{
		gpio_set_value(GPIO_nVOUTPD,0);
		tcc_composite_clock_onoff(0);
	}
	return 0;
}

static struct file_operations tcc_composite_fops = 
{
	.owner			= THIS_MODULE,
	.ioctl			= tcc_composite_ioctl,
	.open			= tcc_composite_open,
	.release		= tcc_composite_release,	
};

static struct class *tcc_composite_class;

/*****************************************************************************
 Function Name : tcc_composite_init()
******************************************************************************/
int __init tcc_composite_init(void)
{
	FN_IN;
	printk("%s  \n", __func__);

	composite_lcdc0_clk = clk_get(0, "lcdc0");
	BUG_ON(composite_lcdc0_clk == NULL);
	composite_lcdc1_clk = clk_get(0, "lcdc1");
	BUG_ON(composite_lcdc1_clk == NULL);
	composite_dac_clk = clk_get(0, "videodac");
	BUG_ON(composite_dac_clk == NULL);

	#ifdef CONFIG_TCC_HDMI_STARTER
	tcc_composite_power_state = 0;
	#endif

	register_chrdev(MAJOR_ID, DEVICE_NAME, &tcc_composite_fops);
	tcc_composite_class = class_create(THIS_MODULE, DEVICE_NAME);
	device_create(tcc_composite_class, NULL, MKDEV(MAJOR_ID, MINOR_ID), NULL, DEVICE_NAME);
	
	FN_OUT;
	return 0;
}

/*****************************************************************************
 Function Name : tcc_composite_cleanup()
******************************************************************************/
void __exit tcc_composite_cleanup(void)
{
	printk("%s LCDC:%d \n", __func__, Composite_LCDC_Num);

	unregister_chrdev(MAJOR_ID, DEVICE_NAME);

	if(composite_lcdc0_clk =! NULL)
		clk_put(composite_lcdc0_clk);
	if(composite_lcdc1_clk =! NULL)
		clk_put(composite_lcdc1_clk);
	if(composite_dac_clk =! NULL)
		clk_put(composite_dac_clk);

	return;
}

module_init(tcc_composite_init);
module_exit(tcc_composite_cleanup);

MODULE_AUTHOR("Telechps");
MODULE_DESCRIPTION("Telechips COMPOSITE Out driver");
MODULE_LICENSE("GPL");


