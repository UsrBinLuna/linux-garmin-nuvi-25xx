/*
 *
 */
#ifndef __TCC_USB_DEF_H__
#define __TCC_USB_DEF_H__

#include <bsp.h>
#include <asm/io.h>

//===================================================================
//
//		DRIVER SIGNATURE
//
//===================================================================
#define SIGBYAHONG				'S','I','G','B','Y','A','H','O','N','G','_'

#if defined(_WINCE_)
#define SIGN_OS					'W','I','N','C','E','_'
#elif defined(_LINUX_)
#define SIGN_OS					'L','I','N','U','X','_'
#else
#define SIGN_OS					'N','U','_'
#endif

#if defined(TCC77X)
#define SIGN_CHIPSET			'T','C','C','7','7','X','X','_'
#elif defined(TCC78X)
#define SIGN_CHIPSET			'T','C','C','7','8','X','X','_'
#elif defined(TCC79X)
#define SIGN_CHIPSET			'T','C','C','7','9','X','X','_'
#elif defined(TCC81XX)
#define SIGN_CHIPSET			'T','C','C','8','1','X','X','_'
#elif defined(TCC82XX)
#define SIGN_CHIPSET			'T','C','C','8','2','X','X','_'
#elif defined(TCC83XX)
#define SIGN_CHIPSET			'T','C','C','8','3','X','X','_'
#elif defined(TCC87XX)
#define SIGN_CHIPSET			'T','C','C','8','7','X','X','_'
#elif defined(CONFIG_MACH_TCC8900)
#define SIGN_CHIPSET			'T','C','C','8','9','X','X','_'
#elif defined(TCC91XX)
#define SIGN_CHIPSET			'T','C','C','9','1','X','X','_'
#elif defined(CONFIG_MACH_TCC9200)
#define SIGN_CHIPSET			'T','C','C','9','2','0','0','_'
#elif defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
#define SIGN_CHIPSET			'T','C','C','9','2','0','1','_'
#elif defined(CONFIG_MACH_TCC9200S)
#define SIGN_CHIPSET			'T','C','C','9','2','X','X','_'
#elif defined(CONFIG_MACH_TCC9300)
#define SIGN_CHIPSET			'T','C','C','9','3','X','X','_'
#elif defined(CONFIG_MACH_TCC9300CM)
#define SIGN_CHIPSET			'T','C','C','9','3','X','X','_'
#elif defined(CONFIG_MACH_TCC9300ST)
#define SIGN_CHIPSET			'T','C','C','9','3','X','X','_'
#else
#error
#endif


typedef enum {
	USB_MODE_NONE,
	USB_MODE_HOST,
	USB_MODE_DEVICE
} USB_MODE_T;


//#define pUSBPHYCFG		((PUSBPHYCFG)tcc_p2v(HwUSBPHYCFG_BASE))
//#define pUSBOTGCFG		((PUSBOTGCFG)tcc_p2v(HwUSBOTGCFG_BASE))
//#define pUSB20OTG		((PUSB20OTG)tcc_p2v(HwUSB20OTG_BASE))

#endif /*__TCC_USB_DEF_H__*/
