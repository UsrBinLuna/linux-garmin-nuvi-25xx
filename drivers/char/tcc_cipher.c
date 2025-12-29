/*
 * linux/drivers/serial/tcc_sc.c
 *
 * Author:  <linux@telechips.com>
 * Created: March 18, 2010
 * Description: TCC SmartCard driver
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
#include <linux/cpufreq.h>
#ifdef CONFIG_PM
#include <linux/pm.h>
#endif
#ifdef CONFIG_HAS_EARLYSUSPEND
#include <linux/earlysuspend.h>
#endif

#include <asm/io.h>
#include <asm/uaccess.h>
#include <asm/div64.h>
#include <asm/mach/map.h>

#include <mach/bsp.h>
#include <mach/tca_ckc.h>
#include <mach/globals.h>

#if defined(CONFIG_ARCH_TCC93XX)
#include <mach/TCC93x_Structures.h>
#else
#include <mach/TCC92x_Structures.h>
#endif
#include <mach/tcc_pca953x.h>
#include <mach/gpio.h>
#include <mach/tcc_cipher_ioctl.h>

#include <mach/tcc_used_mem.h>


#define DEVICE_NAME		"cipher"
#define MAJOR_ID		250
#define MINOR_ID		0

static int debug = 0;
#define dprintk(msg...)	if(debug) { printk( "tcc_cipher: " msg); }

static int iIrqCipher;
static int iDoneIrqHandled = FALSE;
static int iPacketIrqHandled = FALSE;

static dma_addr_t SrcDma;	/* physical */
static u_char *pSrcCpu;		/* virtual */
static dma_addr_t DstDma;	/* physical */
static u_char *pDstCpu;		/* virtual */
	
	
void tcc_cipher_dma_enable(unsigned uEnable, unsigned uEndian, unsigned uAddrModeTx, unsigned uAddrModeRx)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s\n", __func__);

	if(uEnable)
	{
		/* Set the Byte Endian Mode */
		if(uEndian == TCC_CHIPHER_DMA_ENDIAN_LITTLE)
			BITCLR(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_ByteEndian);
		else
			BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_ByteEndian);

		/* Set the Addressing Mode */
		BITCSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_AddrModeTx_Mask, HwCHIPHER_DMACTR_AddrModeTx(uAddrModeTx));
		BITCSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_AddrModeRx_Mask, HwCHIPHER_DMACTR_AddrModeRx(uAddrModeRx));

		/* DMA Enable */
		BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_Enable);

		/* Clear Done Interrupt Flag */
		iDoneIrqHandled = 0;
	}
	else
	{
		/* DMA Disable */
		BITCLR(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_Enable);
	}
}

void tcc_cipher_dma_enable_request(unsigned uEnable)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s, Enable=%d\n", __func__, uEnable);

	/* Clear TX/RX packet counter */
	BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_ClearPacketCount);

	/* DMA Request Enable/Disable */
	if(uEnable)
		BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_RequestEnable);
	else
		BITCLR(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_RequestEnable);
}

void tcc_cipher_interrupt_config(unsigned uTxSel, unsigned uDoneIrq, unsigned uPacketIrq)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	
	dprintk("%s\n", __func__);

	/* IRQ Select Direction */
	if(uTxSel)
		BITCLR(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_SelectIrq);
	else
		BITSET(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_SelectIrq);

	/* Enable for "Done" Interrupt */
	if(uDoneIrq)
		BITSET(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_EnableDoneIrq);
	else
		BITCLR(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_EnableDoneIrq);

	/* Enable for "Packet" Interrupt */
	if(uPacketIrq)
		BITSET(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_EnablePacketIrq);
	else
		BITCLR(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_EnablePacketIrq);
}

void tcc_cipher_interrupt_enable(unsigned uEnable)
{
	PPIC pHwPIC = (volatile PPIC)tcc_p2v(HwVPIC_BASE);
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	
	dprintk("%s, Enabel=%d\n", __func__, uEnable);

	if(uEnable)
	{
		BITSET(pHwPIC->CLR1, HwINT1_CIPHER);
		BITSET(pHwPIC->SEL1, HwINT1_CIPHER);
		BITCLR(pHwPIC->POL1, HwINT1_CIPHER);
		BITCLR(pHwPIC->MODE1, HwINT1_CIPHER);
		BITSET(pHwPIC->INTMSK1, HwINT1_CIPHER);
		BITSET(pHwPIC->IEN1, HwINT1_CIPHER);
	}
	else
	{
		BITCLR(pHwPIC->INTMSK1, HwINT1_CIPHER);
		BITCLR(pHwPIC->IEN1, HwINT1_CIPHER);
	}
}

irqreturn_t tcc_cipher_interrupt_handler(int irq, void *dev_id)
{
	PPIC pHwPIC = (volatile PPIC)tcc_p2v(HwVPIC_BASE);
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	//dprintk("%s\n", __func__);

dprintk("%s, RXPCNT=%d, TXPCNT=%d\n", __func__, (pHwCIPHER->DMASTR & 0xFF00)>>16, (pHwCIPHER->DMASTR & 0xFF));

	if(pHwCIPHER->IRQCTR & HwCHIPHER_IRQCTR_DoneIrqStatus)
	{
		dprintk("%s, Done Interrupt\n", __func__);

		/* Clear IRQ Status */
		BITSET(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_DoneIrqStatus);

		/* Set Done Interrupt Flag */
		iDoneIrqHandled = TRUE;
	}
	else if(pHwCIPHER->IRQCTR & HwCHIPHER_IRQCTR_PacketIrqStatus)
	{
		dprintk("%s, Packet Interrupt\n", __func__);

		/* Clear IRQ Status */
		BITSET(pHwCIPHER->IRQCTR, HwCHIPHER_IRQCTR_PacketIrqStatus);
	}
	else
	{
		dprintk("%s, No Cipher Interrupt\n", __func__);
	}
	
    return IRQ_HANDLED;
}

void tcc_cipher_set_opmode(unsigned uOpMode)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s, Operation Mode: %d\n", __func__, uOpMode);
	
	switch(uOpMode)
	{
		case TCC_CHIPHER_OPMODE_ECB:
			BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_OperationMode_Mask, HwCHIPHER_CTRL_OperationMode_ECB);
			break;
		case TCC_CHIPHER_OPMODE_CBC:
			BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_OperationMode_Mask, HwCHIPHER_CTRL_OperationMode_CBC);
			break;
		case TCC_CHIPHER_OPMODE_CFB:
			BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_OperationMode_Mask, HwCHIPHER_CTRL_OperationMode_CFB);
			break;
		case TCC_CHIPHER_OPMODE_OFB:
			BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_OperationMode_Mask, HwCHIPHER_CTRL_OperationMode_OFB);
			break;
		case TCC_CHIPHER_OPMODE_CTR:
		case TCC_CHIPHER_OPMODE_CTR_1:
		case TCC_CHIPHER_OPMODE_CTR_2:
		case TCC_CHIPHER_OPMODE_CTR_3:
			BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_OperationMode_Mask, HwCHIPHER_CTRL_OperationMode_CTR);
			break;

		default:
			dprintk("%s, Err: Invalid Operation Mode\n", __func__);
			break;
	}
}

void tcc_cipher_set_algorithm(unsigned uAlgorithm, unsigned uArg1, unsigned uArg2)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	
	dprintk("%s, Algorithm: %d\n", __func__, uAlgorithm);
	
	switch(uAlgorithm)
	{
		case TCC_CHIPHER_ALGORITM_AES:
			{
				/* uArg1: The Key Length in AES */
				/* uArg2: None                  */
				BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_Algorithm_Mask, HwCHIPHER_CTRL_Algorithm_AES);
				BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_KeyLength_Mask, HwCHIPHER_CTRL_KeyLength(uArg1));
			}
			break;

		case TCC_CHIPHER_ALGORITM_DES:
			{
				/* uArg1: The Mode in DES     */
				/* uArg2: Parity Bit Location */
				BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_Algorithm_Mask, HwCHIPHER_CTRL_Algorithm_DES);
				BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_DESMode_Mask, HwCHIPHER_CTRL_DESMode(uArg1));
				if(uArg2)
					BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_ParityBit);
				else
					BITCLR(pHwCIPHER->CTRL, HwCHIPHER_CTRL_ParityBit);
			}
			break;

		case TCC_CHIPHER_ALGORITM_MULTI2:
		case TCC_CHIPHER_ALGORITM_MULTI2_1:
			{
				/* uArg1: Round in Multi2 */
				/* uArg2: None */
				BITCSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_Algorithm_Mask, HwCHIPHER_CTRL_Algorithm_MULTI2);
				pHwCIPHER->ROUND = uArg1;
			}
			break;

		default:
			dprintk("%s, Err: Invalid Algorithm\n", __func__);
			break;
	}
}

void tcc_cipher_set_baseaddr(unsigned uTxRx, unsigned char *pBaseAddr)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s\n", __func__);

	if(uTxRx == TCC_CHIPHER_BASEADDR_TX)
		pHwCIPHER->TXBASE = pBaseAddr;
	else
		pHwCIPHER->RXBASE = pBaseAddr;
}

void tcc_cipher_set_packet(unsigned uCount, unsigned uSize)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s, Count: %d, Size: %d\n", __func__, uCount, uSize);

	if(uCount)
		uCount -= 1;

	pHwCIPHER->PACKET = ((uCount & 0xFF) << 16) | (uSize & 0xFF);
}

void tcc_cipher_set_key(unsigned char *pucData, unsigned uLength, unsigned uOption)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	unsigned long ulAlgorthm, ulAESKeyLength, ulDESMode;
	unsigned long *pulKeyData = (unsigned long *)pucData;

	dprintk("%s, Lenth: %d, Option: %d\n", __func__, uLength, uOption);

	ulAlgorthm = pHwCIPHER->CTRL & HwCHIPHER_CTRL_Algorithm_Mask;

	/* Write Key Data */
	switch(ulAlgorthm)
	{
		case HwCHIPHER_CTRL_Algorithm_AES:
			{
				dprintk("%s, AES Key Setting\n", __func__);

				ulAESKeyLength = pHwCIPHER->CTRL & HwCHIPHER_CTRL_KeyLength_Mask;

				if(ulAESKeyLength == HwCHIPHER_CTRL_keyLength_128)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
				}
				else if(ulAESKeyLength == HwCHIPHER_CTRL_keyLength_128)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
					pHwCIPHER->KEY4 = *pulKeyData++;
					pHwCIPHER->KEY5 = *pulKeyData++;
				}
				else if(ulAESKeyLength == HwCHIPHER_CTRL_keyLength_128)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
					pHwCIPHER->KEY4 = *pulKeyData++;
					pHwCIPHER->KEY5 = *pulKeyData++;
					pHwCIPHER->KEY6 = *pulKeyData++;
					pHwCIPHER->KEY7 = *pulKeyData++;
				}
			}
			break;

		case HwCHIPHER_CTRL_Algorithm_DES:
			{
				dprintk("%s, DES Key Setting\n", __func__);

				ulDESMode = pHwCIPHER->CTRL & HwCHIPHER_CTRL_DESMode_Mask;

				if(ulDESMode == HwCHIPHER_CTRL_DESMode_SingleDES)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
				}
				else if(ulDESMode == HwCHIPHER_CTRL_DESMode_DoubleDES)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
				}
				else if(ulDESMode == HwCHIPHER_CTRL_DESMode_TripleDES2)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
				}
				else if(ulDESMode == HwCHIPHER_CTRL_DESMode_TripleDES3)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
					pHwCIPHER->KEY4 = *pulKeyData++;
					pHwCIPHER->KEY5 = *pulKeyData++;
				}
			}
			break;

		case HwCHIPHER_CTRL_Algorithm_MULTI2:
			{
				dprintk("%s, MULTI2 Key Setting\n", __func__);

				if(uOption == TCC_CHIPHER_KEY_MULTI2_DATA)
				{
					pHwCIPHER->KEY0 = *pulKeyData++;
					pHwCIPHER->KEY1 = *pulKeyData++;
				}
				else
				{
					pHwCIPHER->KEY2 = *pulKeyData++;
					pHwCIPHER->KEY3 = *pulKeyData++;
					pHwCIPHER->KEY4 = *pulKeyData++;
					pHwCIPHER->KEY5 = *pulKeyData++;
					pHwCIPHER->KEY6 = *pulKeyData++;
					pHwCIPHER->KEY7 = *pulKeyData++;
					pHwCIPHER->KEY8 = *pulKeyData++;
					pHwCIPHER->KEY9 = *pulKeyData++;
				}
			}
			break;
			
		default:
			break;
	}

	/* Load Key Data */
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_KeyDataLoad);
}

void tcc_cipher_set_vector(unsigned char *pucData, unsigned uLength)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	unsigned long ulAlgorthm;
	unsigned long *pulVectorData = (unsigned long *)pucData;

	dprintk("%s, Length: %d\n", __func__, uLength);

	ulAlgorthm = pHwCIPHER->CTRL & HwCHIPHER_CTRL_Algorithm_Mask;

	/* Write Initial Vector */
	switch(ulAlgorthm)
	{
		case HwCHIPHER_CTRL_Algorithm_AES:
			{
				dprintk("%s, AES Initial Vector Setting\n", __func__);
				pHwCIPHER->IV0 = *pulVectorData++;
				pHwCIPHER->IV1 = *pulVectorData++;
				pHwCIPHER->IV2 = *pulVectorData++;
				pHwCIPHER->IV3 = *pulVectorData++;
			}
			break;

		case HwCHIPHER_CTRL_Algorithm_DES:
			{
				dprintk("%s, DES Initial Vector Setting\n", __func__);
				pHwCIPHER->IV0 = *pulVectorData++;
				pHwCIPHER->IV1 = *pulVectorData++;
			}
			break;

		case HwCHIPHER_CTRL_Algorithm_MULTI2:
			{
				dprintk("%s, MULTI2 Initial Vector Setting\n", __func__);
				pHwCIPHER->IV0 = *pulVectorData++;
				pHwCIPHER->IV1 = *pulVectorData++;
			}
			break;

		default:
			break;
	}

	/* Load Initial Vector */
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_InitVectorLoad);
}

int tcc_cipher_get_packetcount(unsigned uTxRx)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);
	int iPacketCount;

	dprintk("%s\n", __func__);

	if(uTxRx == TCC_CHIPHER_PACKETCOUNT_TX)
		iPacketCount = (pHwCIPHER->DMASTR & 0x00FF);
	else
		iPacketCount = (pHwCIPHER->DMASTR & 0xFF00) >> 16;

	return iPacketCount;
}

int tcc_cipher_get_blocknum(void)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s\n", __func__);
	
	return pHwCIPHER->BLKNUM;
}

void tcc_cipher_clear_counter(unsigned uIndex)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s, Index: 0x%02x\n", __func__, uIndex);
	
	/* Clear Transmit FIFO Counter */
	if(uIndex & TCC_CHIPHER_CLEARCOUNTER_TX)
		BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_ClearTxFIFO);	
	/* Clear Receive FIFO Counter */
	if(uIndex & TCC_CHIPHER_CLEARCOUNTER_RX)
		BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_ClearRxFIFO);	
	/* Clear Block Counter */
	if(uIndex & TCC_CHIPHER_CLEARCOUNTER_BLOCK)
		BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_ClearBlkCount);	
}

void tcc_cipher_ctrl_clock(unsigned uEnable)
{
	dprintk("%s, Enable=%d\n", __func__, uEnable);
	
	if(uEnable)
	{
		tca_ckc_sethsiobus(6, TRUE);
	}
	else
	{
		tca_ckc_sethsiobus(6, FALSE);
	}
}

void tcc_cipher_swreset(void)
{
	dprintk("%s\n", __func__);
	
	tca_ckc_sethsiobusswreset(6, TRUE);
	tca_ckc_sethsiobusswreset(6, FALSE);
}

void tcc_cipher_wait_done(void)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s\n", __func__);

	/* Wait for Done Interrupt */
	while(1)
	{
		if(iDoneIrqHandled)
		{
			dprintk("Receive Done IRQ Handled\n");
			/* Clear Done IRQ Flag */
			iDoneIrqHandled = FALSE;
			break;
		}

		msleep(1);
	}

	/* Wait for DMA to be Disabled */
	while(1)
	{
		if(!(pHwCIPHER->DMACTR & HwCHIPHER_DMACTR_Enable))
		{
			dprintk("DMA Disabled\n");
			break;
		}

		msleep(1);
	}
}

int tcc_cipher_encrypt(unsigned char *pucSrcAddr, unsigned char *pucDstAddr, unsigned uLength)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

 	dprintk("%s, Length=%d\n", __func__, uLength);
	
	/* Allocate Physical & Virtual Address for DMA */
	pSrcCpu = dma_alloc_writecombine(0, uLength, &SrcDma, GFP_KERNEL);
	pDstCpu = dma_alloc_writecombine(0, uLength, &DstDma, GFP_KERNEL);

	/* Init Virtual Address */
	memset(pSrcCpu, 0x00, uLength);
	memset(pDstCpu, 0x00, uLength);

	/* Copy Plain Text from Source Buffer */
	memcpy(pSrcCpu, pucSrcAddr, uLength);
	
 	/* Clear All Conunters */
	tcc_cipher_clear_counter(TCC_CHIPHER_CLEARCOUNTER_ALL);

	/* Select Encryption */
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_Encrytion);

	/* Set the Base Address */
	pHwCIPHER->TXBASE = SrcDma;
	pHwCIPHER->RXBASE = DstDma;

	/* Set the Packet Information */
	tcc_cipher_set_packet(1, uLength);
	/* Configure Interrupt - Receiving */
	tcc_cipher_interrupt_config(FALSE, TRUE, FALSE);
	/* Request Enable DMA */
	tcc_cipher_dma_enable_request(TRUE);
	/* Clear Packet Counter */
	BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_ClearPacketCount);
	
	/* Load Key & InitVector Value */
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_KeyDataLoad);
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_InitVectorLoad);

	/* Enable DMA */ 
	tcc_cipher_dma_enable(TRUE, TCC_CHIPHER_DMA_ENDIAN_LITTLE, TCC_CHIPHER_DMA_ADDRMODE_MULTI, TCC_CHIPHER_DMA_ADDRMODE_MULTI);	
 
	/* Wait for DMA to be Processed */ 
	tcc_cipher_wait_done();
	
	/* Copy Cipher Text to Destination Buffer */
	memcpy(pucDstAddr, pDstCpu, uLength);

	#if 1 /* For Debugging */
	{
		int i;
		unsigned int *pDataAddr;

		pDataAddr = (unsigned int *)pHwCIPHER;
		printk("\n[ Register Setting ]\n");
		for(i=0; i<=(0x74/4); i+=4)
		{
			printk("0x%08x: 0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr + i, *(pDataAddr+i+0), *(pDataAddr+i+1), *(pDataAddr+i+2), *(pDataAddr+i+3));
		}
		
		pDataAddr = (unsigned int *)pSrcCpu;
		printk("\n[ Plain Text ]\n");
		for(i=0; i<(uLength/4); i+=4)
		{
			printk("0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr[i+0], pDataAddr[i+1], pDataAddr[i+2], pDataAddr[i+3]);
		}

		pDataAddr = (unsigned int *)pDstCpu;
		printk("\n[ Cipher Text ]\n");
		for(i=0; i<(uLength/4); i+=4)
		{
			printk("0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr[i+0], pDataAddr[i+1], pDataAddr[i+2], pDataAddr[i+3]);
		}
		printk("\n");
	}
	#endif
	
	/* Release Physical & Virtual Address for DMA */
	dma_free_writecombine(0, uLength, pSrcCpu, SrcDma);
	dma_free_writecombine(0, uLength, pDstCpu, DstDma);
	
	return 0;
}

int tcc_cipher_decrypt(unsigned char *pucSrcAddr, unsigned char *pucDstAddr, unsigned uLength)
{
	PCIPHER pHwCIPHER = (volatile PCIPHER)tcc_p2v(HwCIPHER_BASE);

	dprintk("%s, Length=%d\n", __func__, uLength);
	
	/* Allocate Physical & Virtual Address for DMA */
	pSrcCpu = dma_alloc_writecombine(0, uLength, &SrcDma, GFP_KERNEL);
	pDstCpu = dma_alloc_writecombine(0, uLength, &DstDma, GFP_KERNEL);

	/* Init Virtual Address */
	memset(pSrcCpu, 0x00, uLength);
	memset(pDstCpu, 0x00, uLength);

	/* Copy Cipher Text from Source Buffer */
	memcpy(pSrcCpu, pucSrcAddr, uLength);
	
 	/* Clear All Conunters */
	tcc_cipher_clear_counter(TCC_CHIPHER_CLEARCOUNTER_ALL);

	/* Select Decryption */
	BITCLR(pHwCIPHER->CTRL, HwCHIPHER_CTRL_Encrytion);

	/* Set the Base Address */
	pHwCIPHER->TXBASE = SrcDma;
	pHwCIPHER->RXBASE = DstDma;

	/* Set the Packet Information */
	tcc_cipher_set_packet(1, uLength);
	/* Configure Interrupt - Receiving */
	tcc_cipher_interrupt_config(FALSE, TRUE, FALSE);
	/* Request Enable DMA */
	tcc_cipher_dma_enable_request(TRUE);
	/* Clear Packet Counter */
	BITSET(pHwCIPHER->DMACTR, HwCHIPHER_DMACTR_ClearPacketCount);
	
	/* Load Key & InitVector Value */
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_KeyDataLoad);
	BITSET(pHwCIPHER->CTRL, HwCHIPHER_CTRL_InitVectorLoad);

	/* Enable DMA */ 
	tcc_cipher_dma_enable(TRUE, TCC_CHIPHER_DMA_ENDIAN_LITTLE, TCC_CHIPHER_DMA_ADDRMODE_MULTI, TCC_CHIPHER_DMA_ADDRMODE_MULTI);	
 
	/* Wait for DMA to be Processed */ 
	tcc_cipher_wait_done();
	
	/* Copy Plain Text to Destination Buffer */
	memcpy(pucDstAddr, pDstCpu, uLength);
	
	#if 1 /* For Debugging */
	{
		int i;
		unsigned int *pDataAddr;

		pDataAddr = (unsigned int *)pHwCIPHER;
		printk("\n[ Register Setting ]\n");
		for(i=0; i<=(0x74/4); i+=4)
		{
			printk("0x%08x: 0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr + i, *(pDataAddr+i+0), *(pDataAddr+i+1), *(pDataAddr+i+2), *(pDataAddr+i+3));
		}
		
		pDataAddr = (unsigned int *)pSrcCpu;
		printk("\n[ Cipher Text ]\n");
		for(i=0; i<(uLength/4); i+=4)
		{
			printk("0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr[i+0], pDataAddr[i+1], pDataAddr[i+2], pDataAddr[i+3]);
		}

		pDataAddr = (unsigned int *)pDstCpu;
		printk("\n[ Plain Text ]\n");
		for(i=0; i<(uLength/4); i+=4)
		{
			printk("0x%08x 0x%08x 0x%08x 0x%08x\n", pDataAddr[i+0], pDataAddr[i+1], pDataAddr[i+2], pDataAddr[i+3]);
		}
		printk("\n");
	}
	#endif
	
	/* Release Physical & Virtual Address for DMA */
	dma_free_writecombine(0, uLength, pSrcCpu, SrcDma);
	dma_free_writecombine(0, uLength, pDstCpu, DstDma);
	
	return 0;
}

static int tcc_cipher_read(struct file *filp, unsigned int *buf, size_t count, loff_t *f_pos)
{
	dprintk("%s\n", __func__);
	return 0;
}

static int tcc_cipher_write(struct file *filp, unsigned int *buf, size_t count, loff_t *f_pos)
{
	dprintk("%s\n", __func__);
	return 0;
}

static int tcc_cipher_ioctl(struct inode *inode, struct file *file, unsigned int cmd, void *arg)
{
	dprintk("%s, cmd=%d\n", __func__, cmd);
	
	switch(cmd)
	{
		case TCC_CHIPHER_IOCTL_SET_ALGORITHM:
			{
				stCIPHER_ALGORITHM stAlgorithm;

				copy_from_user((void *)&stAlgorithm, (const void *)arg, sizeof(stCIPHER_ALGORITHM));
				tcc_cipher_set_opmode(stAlgorithm.uOperationMode);
				tcc_cipher_set_algorithm(stAlgorithm.uAlgorithm, stAlgorithm.uArgument1, stAlgorithm.uArgument1);
			}
			break;

		case TCC_CHIPHER_IOCTL_SET_KEY:
			{
				stCIPHER_KEY stKeyInfo;

				copy_from_user((void *)&stKeyInfo, (const void *)arg, sizeof(stCIPHER_KEY));
				tcc_cipher_set_key(stKeyInfo.pucData, stKeyInfo.uLength, stKeyInfo.uOption);
			}
			break;
			
		case TCC_CHIPHER_IOCTL_SET_VECTOR:
			{
				stCIPHER_VECTOR stVectorInfo;

				copy_from_user((void *)&stVectorInfo, (const void *)arg, sizeof(stCIPHER_VECTOR));
				tcc_cipher_set_vector(stVectorInfo.pucData, stVectorInfo.uLength);
			}
			break;
			
		case TCC_CHIPHER_IOCTL_ENCRYPT:
			{
				stCIPHER_ENCRYPTION stEncryptInfo;

				copy_from_user((void *)&stEncryptInfo, (const void *)arg, sizeof(stCIPHER_ENCRYPTION));
				tcc_cipher_encrypt(stEncryptInfo.pucSrcAddr, stEncryptInfo.pucDstAddr, stEncryptInfo.uLength);
			}
			break;
			
		case TCC_CHIPHER_IOCTL_DECRYPT:
			{
				stCIPHER_DECRYPTION stDecryptInfo;

				copy_from_user((void *)&stDecryptInfo, (const void *)arg, sizeof(stCIPHER_DECRYPTION));
				tcc_cipher_decrypt(stDecryptInfo.pucSrcAddr, stDecryptInfo.pucDstAddr, stDecryptInfo.uLength);
			}
			break;
			
		default:
			printk("err: unkown command(%d)\n", cmd);
			return -1;
	}

	return 0;
}

static int tcc_cipher_open(struct inode *inode, struct file *filp)
{
	dprintk("%s\n", __func__);
	
	/* Reset cipher block */
	tcc_cipher_swreset();
	/* Enable clock */
	tcc_cipher_ctrl_clock(TRUE);

	/* Enable Cipher Interrupt */
	tcc_cipher_interrupt_enable(TRUE);
	
	/* Set the Interrupt Handler */
	request_irq(IRQ_GPS2, tcc_cipher_interrupt_handler, IRQF_SHARED, "tcc_cipher", &iIrqCipher);
	
	return 0;
}

static int tcc_cipher_release(struct inode *inode, struct file *file)
{
	dprintk("%s\n", __func__);
	
	/* Release the Interrupt Handler */
	free_irq(IRQ_GPS2, &iIrqCipher);
	
	/* Enable Cipher Interrupt */
	tcc_cipher_interrupt_enable(FALSE);
	
	/* Disalbe clock */
	tcc_cipher_ctrl_clock(FALSE);
	/* Reset cipher block */
	tcc_cipher_swreset();
	
	return 0;
}

static struct file_operations tcc_cipher_fops = 
{
	.owner		= THIS_MODULE,
	.open		= tcc_cipher_open,
	.read		= tcc_cipher_read,
	.write		= tcc_cipher_write,
	.ioctl		= tcc_cipher_ioctl,
	.release	= tcc_cipher_release,	
};

static struct class *tcc_cipher_class;

static int __init tcc_cipher_init(void)
{
	dprintk("%s\n", __func__);
	
	tca_ckc_setfbusctrl(CLKCTRL8, ENABLE, 0, 2000000, DIRECTPLL3);

	register_chrdev(MAJOR_ID, DEVICE_NAME, &tcc_cipher_fops);	
	tcc_cipher_class = class_create(THIS_MODULE, DEVICE_NAME);
	device_create(tcc_cipher_class, NULL, MKDEV(MAJOR_ID, MINOR_ID), NULL, DEVICE_NAME);

	return 0;
}

static void __exit tcc_cipher_exit(void)
{
	dprintk("%s\n", __func__);
	
	unregister_chrdev(MAJOR_ID, DEVICE_NAME);
	
	return;
}

module_init(tcc_cipher_init);
module_exit(tcc_cipher_exit);

MODULE_AUTHOR("linux <linux@telechips.com>");
MODULE_DESCRIPTION("Telechips TCC CIPHER driver");
MODULE_LICENSE("GPL");
