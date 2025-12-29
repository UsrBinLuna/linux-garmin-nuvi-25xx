/****************************************************************************
 *	 TCC Version 0.6
 *	 Copyright (c) telechips, Inc.
 *	 ALL RIGHTS RESERVED
 *
****************************************************************************/
#define MEM_PHYS_OFFSET						(0x40000000)
#if defined(CONFIG_TCC_MEM_256MB) || defined(TCC_MEM_256MB)
#define TOTAL_SDRAM_SIZE					(256*1024*1024)
#elif defined(CONFIG_TCC_MEM_512MB) || defined(TCC_MEM_512MB)
#define TOTAL_SDRAM_SIZE					(512*1024*1024)
#endif

#if defined(CONFIG_MACH_TCC8900) || defined(_TCC8900_)
	#if defined(CONFIG_TCC_HDMI_UI_SIZE_1280_720) || defined(TCC_HDMI_UI_SIZE_1280_720)
		#include "tcc_used_mem_tcc8900st.h"
	#elif defined(CONFIG_USE_TCC_LAYER)
		#include "tcc_used_mem_tcc8900tl.h"
	#else
		#include "tcc_used_mem_tcc8900.h"
	#endif
#else
#include "tcc_used_mem_tcc92xx.h"
#endif
