
/****************************************************************************
 *   FileName    : tca_tccserial.h
 *   Description : 
 ****************************************************************************
 *
 *   TCC Version 1.0
 *   Copyright (c) Telechips, Inc.
 *   ALL RIGHTS RESERVED
 *
 ****************************************************************************/

#ifdef __cplusplus
extern "C" {
#endif


/*****************************************************************************
*
* Defines
*
******************************************************************************/
#define HwPIC_BASE  HwVPIC_BASE

	
/*****************************************************************************
*
* APIs
*
******************************************************************************/

	
int	tca_uart_channelselect(int channel, int mode);
void tca_serial_gpio_setting(int nCh, int nPort, unsigned long* pvGpioAddr, unsigned long* pvPortMuxAddr);
void tca_serial_gpio_default(int nCh, int nPort, unsigned long* pvGpioAddr, unsigned long* pvPortMuxAddr);
void tca_serial_portinit(int nCh, int nPort, unsigned long* pvGpioAddr, unsigned long* pvPortMuxAddr);

int	tca_dma_ctrl(int m_DmaNumber, unsigned long* pVirtualDmaAddr);
int	tca_dma_dmacurrentaddress(int m_DmaNumber, unsigned long* pVirtualDmaAddr);
int tca_dma_dmadeststartaddress(int m_DmaNumber,unsigned long* pVirtualDmaAddr);
int tca_dma_clrien(int m_DmaNumber, unsigned long* pVirtualDmaAddr);
int tca_dma_setien(int m_DmaNumber, unsigned long* pVirtualDmaAddr);
unsigned int tca_serial_dmaclrinterrupt(unsigned nDmanum, unsigned long* pVirtualDmaAddr);
void tca_dma_setconfig( unsigned uCH,	void* pSRT, 	
					   unsigned uSPARAM,	void* pDST, 	
					   unsigned uDPARAM,	unsigned	uCHCTRL,	
					   unsigned uSize,	unsigned channel,	
					   unsigned mode, unsigned long* pVirtualDmaAddr);


#ifdef __cplusplus
}
#endif
