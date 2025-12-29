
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


/*****************************************************************************
*
* APIs
*
******************************************************************************/
void	tca_serial_intrinit(void);
void	tca_serial_intrdone(void);
void	tca_serial_portinit(int nPort);
int		tca_uart_channelselect(int channel, int mode);
void tca_dma_setconfig(    unsigned uCH,	void *pSRT, 	
					   unsigned uSPARAM,	void *pDST, 	
					   unsigned uDPARAM,	unsigned	uCHCTRL,	
					   unsigned uSize,	unsigned channel,	
					   unsigned mode);
int     tca_dma_ctrl(int m_DmaNumber);
unsigned int tca_serial_dmaclrinterrupt(unsigned nDmanum);

#ifdef __cplusplus
}
#endif
