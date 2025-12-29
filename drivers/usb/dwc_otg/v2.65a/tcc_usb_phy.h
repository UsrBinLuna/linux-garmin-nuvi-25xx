/*
 *
 */
#ifndef __TCC_USB_PHY_H__
#define __TCC_USB_PHY_H__

#include "tcc_usb_def.h"
#include "dwc_otg_cil.h"

typedef enum {
	USBPHY_MODE_RESET,
	USBPHY_MODE_OTG,
	USBPHY_MODE_ON,
	USBPHY_MODE_OFF,
	USBPHY_MODE_DEVICE_DETACH
} USBPHY_MODE_T;

extern const unsigned char * USBPHY_GetVersion(void);
//extern void USBPHY_EnableClock(void);
USBPHY_MODE_T USBPHY_SetMode(dwc_otg_core_if_t *_core_if, USBPHY_MODE_T mode);
#if defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_TCC9200S) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
extern void USBPHY_SetID(unsigned int ID);
#endif
void TCC_DVBUS_Control(dwc_otg_core_if_t *_core_if,int on);
void OTGCORE_Init(dwc_otg_core_if_t *_core_if);
int USBPHY_Power(dwc_otg_core_if_t *_core_if, int power);
#endif /*__TCC_USB_PHY_H__*/
