#
# Synopsys DWC OTG Controller Drivers
#       for Telechips System-on-Chips
#

obj-$(CONFIG_TCC_DWC_OTG) += tcc_dwc_otg.o

tcc_dwc_otg-objs	:= dwc_otg_driver.o
tcc_dwc_otg-objs	+= dwc_otg_cil.o dwc_otg_cil_intr.o
tcc_dwc_otg-objs	+= dwc_otg_pcd.o dwc_otg_pcd_intr.o
tcc_dwc_otg-objs	+= dwc_otg_hcd.o dwc_otg_hcd_intr.o dwc_otg_hcd_queue.o
tcc_dwc_otg-objs	+= tcc_usb_phy.o

#dwc_otg-objs	+= dwc_otg_attr.o
EXTRA_CFLAGS	+= -DDWC_LINUX -Dlinux -DDEBUG

# 
# OTG Mode
#
ifeq ($(CONFIG_TCC_DWC_OTG_DUAL_ROLE),y)
	EXTRA_CFLAGS += -DDWC_DUAL_ROLE
endif
ifeq ($(CONFIG_TCC_DWC_OTG_DEVICE_ONLY),y)
	EXTRA_CFLAGS += -DDWC_DEVICE_ONLY -DDEBUG
endif
ifeq ($(CONFIG_TCC_DWC_OTG_HOST_ONLY),y)
	EXTRA_CFLAGS += -DDWC_HOST_ONLY
endif

#
# Debugging
#
ifeq ($(CONFIG_TCC_DWC_OTG_DEBUG),y)
	EXTRA_CFLAGS += -DDEBUG -DLINUX
	EXTRA_CFLAGS += -DDWC_HS_ELECT_TST
endif

