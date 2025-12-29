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

#if defined(CONFIG_MACH_TCC9300) || defined(CONFIG_MACH_TCC9300CM) || defined(CONFIG_MACH_TCC9300ST) || defined(_TCC9300_)
	#if defined(CONFIG_TCC_HDMI_UI_SIZE_1280_720) || defined(TCC_HDMI_UI_SIZE_1280_720)
		#include "tcc_used_mem_tcc9300st.h"
	#else
		#include "tcc_used_mem_tcc93xx.h"
	#endif
#endif
