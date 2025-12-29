/*
 * leo_hsmmc.c: SD/MMC Host Controller Driver for Telechips 9201
 *
 * Copyright 2010 by Garmin Ltd. or its subsidiaries.
 *
 * Author: Tim Lin (tim.lin@garmin.com)
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License version 2 as
 *  published by the Free Software Foundation.
 *
 */

#include <linux/fcntl.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/ioport.h>
#include <linux/platform_device.h>
#include <linux/interrupt.h>
#include <linux/highmem.h>
#include <linux/dma-mapping.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include <linux/timer.h>
#include <linux/mmc/host.h>
#include <linux/mmc/mmc.h>
#include <linux/mmc/sdio.h>
#include <linux/mmc/card.h>
#include <linux/clk.h>

#include <linux/pci.h>

#include <asm/io.h>
#include <asm/irq.h>
#include <asm/scatterlist.h>
#include <asm/mach-types.h>

#include <mach/hardware.h>
#include <mach/irqs.h>
#include <mach/bsp.h>
#include <mach/tca_ckc.h>
#include <linux/gpio.h>

#define DRIVER_NAME             "tcc-mmc"

extern int bootdev;
static int get_bootdev;

struct mmc_leo_host {
        struct   device         *dev;
        struct   mmc_host       *mmc;
        struct   mmc_request    *mrq;
        struct   mmc_command    *cmd;
        struct   mmc_data       *data;
        struct   clk            *fclk;
	unsigned long 		peri_clk;
        struct   clk            *dbclk;
        struct   semaphore      sem;
        struct   work_struct    mmc_carddetect_work;
        void     __iomem        *base;
        resource_size_t         mapbase;
        unsigned int            id;
        unsigned int            dma_len;
        unsigned int            dma_dir;
        unsigned char           bus_mode;
        unsigned char           datadir;
        u32                     *buffer;
        u32                     bytesleft;
        int                     suspended;
        int                     irq;
        int                     carddetect;
        int                     use_dma;
	int			dma_ch;
        int                     initstr;
        int                     slot_id;
        int                     dbclk_enabled;
	PSDHOST    		pSDMMCHS_RegBase;
	struct tasklet_struct   finish_tasklet;
	int			external;
};

#if defined(CONFIG_TCC_EVB)
	#define CONFIG_TCC_EVB_PCA953x
	#include <mach/tcc_pca953x.h>
#endif

#define CONFIG_LEO_MMC_DMA
#define CONFIG_LEO_MMC_SDMA

#define GPIO_nSD_DETECT		158	/* GPIOF20, Get the define from board-tccleo.h */
#define SD_IRQ_NO		INT_EI8
#define TCC_ENABLE_BIT(X)	(1 << (X))

#define LEO_CLK_ON		1
#define LEO_CLK_OFF		0

#define MMC_TIMEOUT_MS		20
#define MMC_DATADIR_NONE   	0
#define MMC_DATADIR_READ   	1
#define MMC_DATADIR_WRITE  	2

#define MMC_NODMA		0
#define MMC_ADMA		1
#define MMC_ADMA2		2
#define MMC_SDMA		3

#if (CONFIG_HZ == 1000)
#define TIMEOUT_JIFFIES		10
#else
#define TIMEOUT_JIFFIES		1
#endif

#define CARD_INSERT		1
#define CARD_REMOVE		0

#ifdef  CONFIG_LEO_MMC_DEBUG
        #define mmc_dbg(format, arg...) printk( "[DBG]HSMMC:"format"\n", ##arg)
#else
        #define mmc_dbg(format, arg...) do {} while(0)
#endif

static int   First_INIT	= 1;
PSDCHCTRL    pSDCHCTRL	= HwSDCHCTRL;

static void mmc_leo_cmd_done(struct mmc_leo_host *host, struct mmc_command *cmd);
static void mmc_tasklet_finish(unsigned long param);

static void mmc_reg_dump(struct mmc_leo_host *host)
{
	printk("mmc%d: host->pSDMMCHS_RegBase->SDMA    :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->SDMA);
	printk("mmc%d: host->pSDMMCHS_RegBase->BSIZE   :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->BSIZE);
	printk("mmc%d: host->pSDMMCHS_RegBase->BCNT    :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->BCNT);
	printk("mmc%d: host->pSDMMCHS_RegBase->ARG     :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->ARG);
	printk("mmc%d: host->pSDMMCHS_RegBase->CTMODE  :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->CTMODE);
	printk("mmc%d: host->pSDMMCHS_RegBase->RESP1_0 :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->RESP1_0);
	printk("mmc%d: host->pSDMMCHS_RegBase->RESP3_2 :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->RESP3_2);
	printk("mmc%d: host->pSDMMCHS_RegBase->RESP5_4 :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->RESP5_4);
	printk("mmc%d: host->pSDMMCHS_RegBase->RESP7_6 :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->RESP7_6);
	printk("mmc%d: host->pSDMMCHS_RegBase->DATAL   :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->DATAL);
	printk("mmc%d: host->pSDMMCHS_RegBase->DATAH   :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->DATAH);
	printk("mmc%d: host->pSDMMCHS_RegBase->STATE   :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->STATE);
	printk("mmc%d: host->pSDMMCHS_RegBase->CONTL   :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CONTL);
	printk("mmc%d: host->pSDMMCHS_RegBase->CONTH   :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CONTH);
	printk("mmc%d: host->pSDMMCHS_RegBase->CLK     :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CLK);
	printk("mmc%d: host->pSDMMCHS_RegBase->TIME    :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->TIME);
	printk("mmc%d: host->pSDMMCHS_RegBase->STS     :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->STS);
	printk("mmc%d: host->pSDMMCHS_RegBase->STSEN   :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->STSEN);
	printk("mmc%d: host->pSDMMCHS_RegBase->INTEN   :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->INTEN);
	printk("mmc%d: host->pSDMMCHS_RegBase->CMD12ERR:0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CMD12ERR);
	printk("mmc%d: host->pSDMMCHS_RegBase->CAP     :0x%08X\n)",host->id,host->pSDMMCHS_RegBase->CAP);
	printk("mmc%d: host->pSDMMCHS_RegBase->CURL    :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CURL);
	printk("mmc%d: host->pSDMMCHS_RegBase->CURH    :0x%04X\n)",host->id,host->pSDMMCHS_RegBase->CURH);
}

static void set_data_timeout(struct mmc_leo_host *host, struct mmc_request *req)
{
	unsigned short reg_time, reg_clk, clkd;
        unsigned int timeout, cycle_ns;
        uint32_t dto = 0;

        reg_time = host->pSDMMCHS_RegBase->TIME;
	reg_clk  = host->pSDMMCHS_RegBase->CLK;

        clkd = (reg_clk & 0xFF00) >> 8;
        if (clkd == 0)
                clkd = 1;

	/* TODO: Use host->peri_clk to replace calling clk_get_rate()
	 * 	 to get clock from host->fclk since calling clk_get_rate()
	 * 	 in this BSP will get 0 and failed.
	 *	 It may have some risk...
	 */
        cycle_ns = 1000000000 / ( host->peri_clk / clkd);

	/* TODO: Still have no idea about the way to calculate timeout value */
        timeout = req->data->timeout_ns / cycle_ns;
        timeout += req->data->timeout_clks;
	if (timeout)
	{
		while ((timeout & 0x80000000) == 0)
		{
			dto += 1;
			timeout <<= 1;
		}
		dto = 31 - dto;
		timeout <<= 1;
		if (timeout && dto)
			dto += 1;
		if (dto >= 13)
			dto -= 13;
		else
			dto = 0;
		if (dto > 14)
			dto = 14;
	}

        reg_time &= ~0x000F;
        reg_time |= dto;
	host->pSDMMCHS_RegBase->TIME = reg_time;
	host->pSDMMCHS_RegBase->CLK  = reg_clk;
}

static void mmc_leo_clock_onoff(struct mmc_leo_host *host, unsigned int on)
{
	if ( on == LEO_CLK_ON )
	{
		mmc_dbg("mmc%d:Start clock for mmc card...",host->id);
		host->pSDMMCHS_RegBase->CLK |= HwSDCLKSEL_SCK_EN;

	} else if ( on == LEO_CLK_OFF )
	{
		mmc_dbg("mmc%d:Stop clock for mmc card...",host->id);
		host->pSDMMCHS_RegBase->CLK &= ~HwSDCLKSEL_SCK_EN;
	}

	if ( host->pSDMMCHS_RegBase->CLK & HwSDCLKSEL_SCK_EN )
		mmc_dbg("mmc%d:Clock for mmc card is started.",host->id);
	else
		mmc_dbg("mmc%d:Clock for mmc card is stopped.",host->id);
}

static int mmc_leo_start_dma_transfer(struct mmc_leo_host *host, struct mmc_request *req)
{
	int count;

	host->pSDMMCHS_RegBase->CONTL &= ~HwSD_CTRL_DMA_MASK; /* Select SDMA */

        host->dma_len = dma_map_sg( mmc_dev(host->mmc),
			    req->cmd->data->sg,
			    req->cmd->data->sg_len,
			   (req->cmd->data->flags & MMC_DATA_READ) ? DMA_FROM_DEVICE:DMA_TO_DEVICE );

	host->pSDMMCHS_RegBase->SDMA = sg_dma_address(req->cmd->data->sg);

	return 0;
}

static void mmc_leo_cleanup_dma(struct mmc_leo_host *host)
{
        host->data->error = -ETIMEDOUT;

        if (host->use_dma && host->dma_ch != -1)
	{
		dma_unmap_sg( mmc_dev(host->mmc),
			      host->data->sg,
			      host->data->sg_len,
			     (host->data->flags & MMC_DATA_READ) ? DMA_FROM_DEVICE:DMA_TO_DEVICE );
                host->dma_ch = -1;
        }
        host->data    = NULL;
        host->datadir = MMC_DATADIR_NONE;
}

static int mmc_leo_prepare_data(struct mmc_leo_host *host, struct mmc_request *req)
{
        int ret;
        host->data = req->data;

        if (req->cmd->data == NULL)
	{
                host->datadir = MMC_DATADIR_NONE;
		host->pSDMMCHS_RegBase->BSIZE = 0x0;
		host->pSDMMCHS_RegBase->BCNT  = 0x0;
		host->pSDMMCHS_RegBase->SDMA  = 0x0;
        } else
	{

		/* Reset block count and block size to 0 */
		host->pSDMMCHS_RegBase->BSIZE = 0x0;
		host->pSDMMCHS_RegBase->BCNT  = 0x0;

		if ( req->cmd->data->blksz > 0x0FFF )
		{
			host->pSDMMCHS_RegBase->BSIZE |= (((req->cmd->data->blksz) & 0x0FFF) | (0x1 << 15));
		} else
		{
			host->pSDMMCHS_RegBase->BSIZE |= req->cmd->data->blksz;
		}

		if ( host->use_dma == MMC_SDMA )
			host->pSDMMCHS_RegBase->BSIZE |= (0x07 << 12); /* Set SDMA Buffer size as 512KB */

		if ( req->data->blocks < 0x10000 )
			host->pSDMMCHS_RegBase->BCNT |= req->cmd->data->blocks;

		set_data_timeout(host, req);

		host->datadir = (req->cmd->data->flags & MMC_DATA_WRITE) ? MMC_DATADIR_WRITE : MMC_DATADIR_READ;

		if ( host->use_dma == MMC_SDMA )
		{
			host->dma_ch = host->id;
			ret = mmc_leo_start_dma_transfer(host, req);
			if (ret != 0)
			{
				mmc_dbg("mmc%d:MMC start dma failure",host->id);
				return ret;
			}
		}
	}

	return 0;
}

static void mmc_leo_start_command(struct mmc_leo_host *host, struct mmc_command *cmd, struct mmc_data *data)
{
	int cmdreg = 0, resptype = 0, cmdtype = 0;
	unsigned int mask = HwSD_STATE_NOCMD;
	unsigned long timeout = jiffies + TIMEOUT_JIFFIES;

	host->cmd = cmd;

	//mmc_dbg("%s: CMD%d, argument 0x%08x\n", mmc_hostname(host->mmc), cmd->opcode, cmd->arg);

	if ((cmd->data != NULL) || (cmd->flags & MMC_RSP_BUSY))
                mask |= HwSD_STATE_NODAT;

	while ( host->pSDMMCHS_RegBase->STATE & mask)
	{
		if (time_is_after_jiffies(timeout))
		{
			mmc_dbg("mmc%d:CMD line is busy always!!",host->id);
                        cmd->error = -EIO;
                        mmc_leo_cmd_done(host, cmd);
                        return;
                }
        }

	switch (mmc_resp_type(cmd)) {
                case MMC_RSP_NONE:
                        resptype = 0;
                        break;
                case MMC_RSP_R1:
                        resptype = 2;
                        break;
                case MMC_RSP_R1B:
                        resptype = 3;
                        break;
                case MMC_RSP_R2:
                        resptype = 1;
                        break;
                default:
                        resptype = 2;
                        break;
        }

	if (cmd->flags & MMC_RSP_PRESENT)
	{
                if (cmd->flags & MMC_RSP_136)
		{
                        resptype = 0x1;
                } else
		{
			resptype = 0x2;
			switch (mmc_resp_type(cmd))
			{
				case MMC_RSP_NONE:
					resptype = 0x0;
					break;
				case MMC_RSP_R2:
					resptype = 0x1;
					break;
				case MMC_RSP_R1B:
					resptype = 0x3;
					break;
				case MMC_RSP_R1:
				default:
					resptype = 0x2;
					break;
			}
		}
        }

	/* If it's requested stop by CMD12 or CMD52, use the command: Abort */
	if (cmd == host->mrq->stop)
                cmdtype = 0x3;

	cmdreg = (cmd->opcode << 24) | (resptype << 16) | (cmdtype << 22);

	if (cmd->data)
	{
		host->data = cmd->data;

                cmdreg |= HwSD_COM_TRANS_DATSEL;

		if ( data->blocks > 1 )
		{
			cmdreg |= HwSD_COM_TRANS_MS | HwSD_COM_TRANS_BCNTEN;

			if(cmd->opcode !=SD_IO_RW_EXTENDED)
                                cmdreg |= HwSD_COM_TRANS_ACMD12;
		}

                if (data->flags & MMC_DATA_READ)
                        cmdreg |= HwSD_COM_TRANS_DIR;
                else
                        cmdreg &= ~(HwSD_COM_TRANS_DIR);
	}

	if (host->use_dma)
		cmdreg |= HwSD_COM_TRANS_DMAEN;

	host->pSDMMCHS_RegBase->ARG    = cmd->arg;
	host->pSDMMCHS_RegBase->CTMODE = cmdreg;
}

static void mmc_leo_cmd_done(struct mmc_leo_host *host, struct mmc_command *cmd)
{
        host->cmd = NULL;

	//mmc_dbg("mmc%d:mmc_leo_cmd_done",host->id);

        if (cmd->flags & MMC_RSP_PRESENT)
        {
                if (cmd->flags & MMC_RSP_136)
                {
                        /* response type 2 */
                        cmd->resp[0] = host->pSDMMCHS_RegBase->RESP7_6;
                        cmd->resp[1] = host->pSDMMCHS_RegBase->RESP5_4;
                        cmd->resp[2] = host->pSDMMCHS_RegBase->RESP3_2;
                        cmd->resp[3] = host->pSDMMCHS_RegBase->RESP1_0;

                        cmd->resp[0] = (cmd->resp[0] << 8) | ((cmd->resp[1] & 0xFF000000) >> 24);
                        cmd->resp[1] = (cmd->resp[1] << 8) | ((cmd->resp[2] & 0xFF000000) >> 24);
                        cmd->resp[2] = (cmd->resp[2] << 8) | ((cmd->resp[3] & 0xFF000000) >> 24);
                        cmd->resp[3] =  cmd->resp[3] << 8;
                } else
                {
                        /* response types 1, 1b, 3, 4, 5, 6 */
                        cmd->resp[0] = host->pSDMMCHS_RegBase->RESP1_0;
                }
        }

        if (host->data == NULL || cmd->error)
        {
		if(cmd->error)
			mmc_dbg("mmc%d:cmd->err",host->id);
		host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTCMD; /* Reset CMD Line */
                host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTDAT; /* Reset DAT Line */
                host->mrq = NULL;
                mmc_request_done(host->mmc, cmd->mrq);
        }
}

static void mmc_leo_xfer_done(struct mmc_leo_host *host, struct mmc_data *data)
{
	u16 blocks;
	struct mmc_data *data_xfer;

	//mmc_dbg("mmc%d:mmc_leo_xfer_done",host->id);

	if ( host->data == NULL )
		return;

	data_xfer = host->data;
        host->data = NULL;

        if (host->use_dma && host->dma_ch != -1)
        {
                dma_unmap_sg( mmc_dev(host->mmc),
                              data_xfer->sg,
                              data_xfer->sg_len,
                             (data_xfer->flags & MMC_DATA_READ) ? DMA_FROM_DEVICE:DMA_TO_DEVICE );
        }

        host->datadir = MMC_DATADIR_NONE;

        if (!data_xfer->error)
	{
		data_xfer->bytes_xfered += data_xfer->blocks * (data_xfer->blksz);

        } else
	{
                data_xfer->bytes_xfered = 0;
	}

        if (!data_xfer->stop)
	{
		host->mrq = NULL;
                mmc_request_done(host->mmc, data_xfer->mrq);
        } else
	{
		if (data->error)
		{
			if(data->error)
				mmc_dbg("mmc%d:data->error",host->id);
                        host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTCMD; /* Reset CMD Line */
                        host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTDAT; /* Reset DAT Line */
			mmc_leo_start_command(host, data_xfer->stop, NULL);
                } else {
			host->mrq = NULL;
			mmc_request_done(host->mmc, data_xfer->mrq);
		}
	}
}

static int mmc_leo_cd_status(struct mmc_leo_host *host)
{
	//printk("mmc_leo_cd_status\n");
	msleep(1); /* Make sure the GPIO status of card detection changed */

	if ( HwGPIOF->GPDAT & (0x100000)) {
		mmc_dbg("SD card removed\n");
		host->carddetect = CARD_REMOVE;
	} else if ( !(HwGPIOF->GPDAT & (0x100000)) ) {
		host->carddetect = CARD_INSERT;
		mmc_dbg("SD card inserted\n");
	}
	return host->carddetect;
}

static void mmc_leo_detect(struct work_struct *work)
{
        struct mmc_leo_host *host = container_of(work, struct mmc_leo_host,
                                                mmc_carddetect_work);
	int insert_time = 0, timer = 0;

	if ( host->carddetect == CARD_INSERT ) {
		//printk("previous host->carddetect == CARD_INSERT\n");
		if ( mmc_leo_cd_status(host) == CARD_REMOVE ) {
		//	printk("new host->carddetect == CARD_REMOVE\n");
			sysfs_notify(&host->mmc->class_dev.kobj, NULL, "cover_switch");
			/* Software reset DAT line of controller */
			host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTDAT; /* Reset DAT Line */
			while ( host->pSDMMCHS_RegBase->TIME & HwSD_TIME_RSTDAT ); /* Wait until reset done */
			mmc_detect_change(host->mmc, msecs_to_jiffies(500));
		}//else
		//	printk("new host->carddetect == CARD_INSERT\n");
	} else if ( host->carddetect == CARD_REMOVE ) {
		//printk("previous host->carddetect == CARD_REMOVE\n");
		if ( mmc_leo_cd_status(host) == CARD_INSERT ) {
		//	printk("new host->carddetect == CARD_INSERT\n");
			/* Detect the connection of Card for 2 sec. */
			for (timer=0;timer<50;timer++) {
				if ( !(HwGPIOF->GPDAT & (0x100000)) ) {
					insert_time++;
					msleep(40);
				} else
					return;
			}
			sysfs_notify(&host->mmc->class_dev.kobj, NULL, "cover_switch");
			mmc_detect_change(host->mmc, 50);
		}//else
		//	printk("new host->carddetect == CARD_INSERT\n");
        }
}

static void leo_mmc_request(struct mmc_host *mmc, struct mmc_request *req)
{
	struct mmc_leo_host *host = mmc_priv(mmc);

        host->mrq = req;
        mmc_leo_prepare_data(host, req);
        mmc_leo_start_command(host, req->cmd, req->cmd->data);
}

static void leo_mmc_set_ios(struct mmc_host *mmc, struct mmc_ios *ios)
{
	struct mmc_leo_host *host = mmc_priv(mmc);
	long   dwMaxClockRate     = host->peri_clk;
	unsigned short reg_control = host->pSDMMCHS_RegBase->CONTL;
	unsigned short reg_clock   = host->pSDMMCHS_RegBase->CLK;
	unsigned int   clk_div = 0;
	unsigned long  timeout;
	int    i = 0;

	/* Set Power Mode */
	switch (ios->power_mode)
	{
		case MMC_POWER_OFF:
			mmc_dbg("mmc%d:Set MMC_POWER_OFF",host->id);
			#if defined(CONFIG_TCC_EVB_PCA953x)
			if ( host->id == 0 )
				tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD0, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);
			else if ( host->id == 1 )
				tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD1, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);
			mdelay(10);
			#endif
			break;
		case MMC_POWER_UP:
			mmc_dbg("mmc%d:Set MMC_POWER_UP",host->id);
			#if defined(CONFIG_TCC_EVB_PCA953x)
                        if ( host->id == 0 )
			{
				tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD0, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);
				mdelay(300);
                                tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD0, OUTPUT, ON, SET_DIRECTION|SET_VALUE);

                        } else if ( host->id == 1 )
			{
				tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD1, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);
				mdelay(300);
                                tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD1, OUTPUT, ON, SET_DIRECTION|SET_VALUE);
			}
                        mdelay(10);
                        #endif
			break;
        }

	/* Set the Data Bus Width */
	switch (mmc->ios.bus_width)
	{
		case MMC_BUS_WIDTH_8:
			mmc_dbg("mmc%d:Set MMC_BUS_WIDTH_8",host->id);
			host->pSDMMCHS_RegBase->CONTL &= ~(HwSD_POWER_SD4 | HwSD_POWER_SD8);
                        host->pSDMMCHS_RegBase->CONTH &= ~Hw3;
                        host->pSDMMCHS_RegBase->CONTL |= HwSD_POWER_SD8;
			break;
		case MMC_BUS_WIDTH_4:
			mmc_dbg("mmc%d:Set MMC_BUS_WIDTH_4",host->id);
			host->pSDMMCHS_RegBase->CONTL &= ~(HwSD_POWER_SD4 | HwSD_POWER_SD8);
			host->pSDMMCHS_RegBase->CONTH &= ~Hw3;
			host->pSDMMCHS_RegBase->CONTL |= HwSD_POWER_SD4;
			host->pSDMMCHS_RegBase->CONTH |= Hw3; /* Interrupt At Block Gap is only available on 4-Bit mode */
			break;
		case MMC_BUS_WIDTH_1:
			mmc_dbg("mmc%d:Set MMC_BUS_WIDTH_1",host->id);
			host->pSDMMCHS_RegBase->CONTL &= ~(HwSD_POWER_SD4 | HwSD_POWER_SD8);
                        host->pSDMMCHS_RegBase->CONTH &= ~Hw3;
			break;
		default:
			mmc_dbg("mmc%d:Set default BUS_WIDTH",host->id);
			break;
        }

	if (ios->clock)
	{
		reg_control = host->pSDMMCHS_RegBase->CONTL;
		reg_clock   = host->pSDMMCHS_RegBase->CLK;

		//mmc_dbg("Before, reg_control: 0x%04X, reg_clock: 0x%04X", reg_control, reg_clock);

		/* Clear the HIGHSPEED setting */
		reg_control &= ~HwSD_POWER_HS;

		//mmc_dbg("ios->clock is %d, dwMaxClockRate is %ld", ios->clock, dwMaxClockRate);
		while ( (ios->clock < dwMaxClockRate) && (i < 8) )
		{
			dwMaxClockRate = dwMaxClockRate >> 1;
			i++;
			//mmc_dbg("(i:%d)dwMaxClockRate: %ld", i, dwMaxClockRate);
                }

		if( i==0 )
			clk_div = 0;
		else
			clk_div = 1<<(i-1);

		reg_clock &= ~0xFF00 ;
		reg_clock |= (clk_div << 8);

		//mmc_dbg("After, reg_control: 0x%04X, reg_clock: 0x%04X", reg_control, reg_clock);
	}

	/* Stop clock before setting SD/MMC Host controller */
	mmc_leo_clock_onoff(host,LEO_CLK_OFF);

	/* If the speed requested is high speed mode, set HIGHSPEED mode of host controller */
	if ( ios->timing == MMC_TIMING_SD_HS )
		reg_control |= HwSD_POWER_HS;
	else
		reg_control &= ~HwSD_POWER_HS;

	host->pSDMMCHS_RegBase->CONTL  = reg_control;
	host->pSDMMCHS_RegBase->CLK    = reg_clock;
	host->pSDMMCHS_RegBase->CLK   |= HwSDCLKSEL_INCLK_EN;

	timeout = jiffies + msecs_to_jiffies(MMC_TIMEOUT_MS);
        //while ( ((host->pSDMMCHS_RegBase->CLK & HwSDCLKSEL_INCLK_STABLE) != 0x2) && time_before(jiffies, timeout) )
        while ( (host->pSDMMCHS_RegBase->CLK & HwSDCLKSEL_INCLK_STABLE) != 0x2)
		msleep(1);

	//mmc_dbg("mmc%d:Wait finished(host->pSDMMCHS_RegBase->CLK:0x%04X)",host->id,host->pSDMMCHS_RegBase->CLK);

	/* Start clock before setting SD/MMC Host controller */
	mmc_leo_clock_onoff(host,LEO_CLK_ON);
}

static int leo_mmc_get_cd(struct mmc_host *mmc)
{
        struct mmc_leo_host *host = mmc_priv(mmc);

	if ( host->external == 0 )
	{
		return 1; /* Always return true for internal iNAND */

	} else if ( host->external == 1 )
	{
		/* Return the status of external SD card */
                mmc_dbg("host->carddetect: %d",host->carddetect);
                //printk("host->carddetect = %d",host->carddetect);
        }

        return host->carddetect;
}

static struct mmc_host_ops mmc_leo_ops = {
        .request = leo_mmc_request,
        .set_ios = leo_mmc_set_ios,
	.get_cd  = leo_mmc_get_cd,
};

static irqreturn_t leo_mmc_irq(int irq, void *dev_id)
{
	struct   mmc_leo_host *host  = (struct mmc_leo_host *)dev_id;
	struct   mmc_data     *data;
	unsigned int      irq_status = host->pSDMMCHS_RegBase->STS;
	unsigned int      end_cmd    = 0;
	unsigned int      end_trans  = 0;
	unsigned short	  cmd12_err = 0;

	/* Get the status of interrupt */
	irq_status = host->pSDMMCHS_RegBase->STS;

	/* Clear the interrupt status */
        host->pSDMMCHS_RegBase->STS |= irq_status;

	//mmc_dbg("mmc%d,leo_mmc_irq(0x%08X)", host->id, irq_status );
	//cmd12_err = host->pSDMMCHS_RegBase->CMD12ERR;
	//if ( cmd12_err )
	//	mmc_dbg("mmc%d,CMD12ERR(0x%04X)", host->id, cmd12_err );

	/* If there's no command or data requested, return immediately */
	if (host->cmd == NULL && host->data == NULL)
	{
		host->pSDMMCHS_RegBase->STS |= host->pSDMMCHS_RegBase->STS;
                return IRQ_HANDLED;
        }

	data = host->data;

	if ( irq_status & (0x00008000) ) /* If any of Error bits occurs */
	{
		/* Check Command Timeout and Command CRC error */
		if ( (irq_status & HwSDINT_STATUS_CMDTIME) || (irq_status & HwSDINT_STATUS_CMDCRC) )
		{
			if (host->cmd)
			{
				if ( irq_status & HwSDINT_STATUS_CMDTIME)
				{
					host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTCMD; /* Reset CMD Line */
					while ( host->pSDMMCHS_RegBase->TIME & HwSD_TIME_RSTCMD ); /* Wait until reset done */
					host->cmd->error = -ETIMEDOUT;

				} else
				{
					host->cmd->error = -EILSEQ;
				}
				end_cmd = 1;
			}
			if (host->data)
				mmc_leo_cleanup_dma(host);
		}

		/* Check Data Timeout and Data CRC error */
		if ( (irq_status & HwSDINT_STATUS_DATTIME) || (irq_status & HwSDINT_STATUS_DATCRC) )
		{
                        if (host->data)
			{
                                if (irq_status & HwSDINT_STATUS_DATTIME)
					mmc_leo_cleanup_dma(host);
                                else
					host->data->error = -EILSEQ;

				host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTDAT; /* Reset DAT Line */
				while ( host->pSDMMCHS_RegBase->TIME & HwSD_TIME_RSTDAT ); /* Wait until reset done */
                                end_trans = 1;
                        }
                }
	}

	if ( irq_status & HwSDINT_STATUS_DMA )
		host->pSDMMCHS_RegBase->SDMA = host->pSDMMCHS_RegBase->SDMA;

	/* Check if the command end */
	if (end_cmd || (irq_status & HwSDINT_STATUS_CDONE)) {
		u32 opcode = host->cmd->opcode;
                mmc_leo_cmd_done(host, host->cmd);
		if (unlikely(opcode == MMC_SWITCH))
			return IRQ_HANDLED;
	}

	/* Check if the transfer end */
        if (end_trans || (irq_status & HwSDINT_STATUS_TDONE))
                mmc_leo_xfer_done(host, data);

	return IRQ_HANDLED;
}

static irqreturn_t leo_mmc_cd_irq(int irq, void *dev_id)
{
	struct mmc_leo_host *host = (struct mmc_leo_host *)dev_id;
        schedule_work(&host->mmc_carddetect_work);

	return IRQ_HANDLED;
}

static int __init leo_mmc_probe(struct platform_device *pdev)
{
	struct mmc_host *mmc;
        struct mmc_leo_host *host = NULL;
        struct resource *res;
        int ret = 0, irq;

        mmc_dbg("leo_mmc_probe...");

        res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
        irq = platform_get_irq(pdev, 0);
        if (res == NULL || irq < 0)
                return -ENXIO;

	mmc_dbg("Mem region start:0x%08X end:0x%08X", res->start, res->end);
        res = request_mem_region(res->start, res->end - res->start + 1, pdev->name);
        if (res == NULL)
                return -EBUSY;

        mmc = mmc_alloc_host(sizeof(struct mmc_leo_host), &pdev->dev);
        if (!mmc) {
                ret = -ENOMEM;
                goto err;
        }

	host                = mmc_priv(mmc);
        host->mmc           = mmc;
        //host->pdata       = pdata;
        host->dev           = &pdev->dev;
        host->use_dma       = -1;
        host->dev->dma_mask = pdev->dev.dma_mask;
        host->dma_ch        = -1;
        host->irq           = irq;
        host->id            = pdev->id;
        host->slot_id       = 0;
        host->mapbase       = res->start;
        host->base          = ioremap(host->mapbase, SZ_4K);
	host->carddetect    = CARD_INSERT;
        mmc->ops            = &mmc_leo_ops;
        mmc->f_min          = 400000;
        mmc->f_max          = 48000000;

#if defined(CONFIG_LEO_MMC_SDMA)
	host->use_dma       = MMC_SDMA;
	host->dev->dma_mask = pdev->dev.dma_mask;
        host->dma_ch        = -1;
#elif defined(CONFIG_LEO_MMC_ADMA)
	host->use_dma       = MMC_ADMA;
	host->dev->dma_mask = pdev->dev.dma_mask;
	host->dma_ch        = -1;
#endif
	sema_init(&host->sem, 1);

	if ( get_bootdev == 0 )
	{
		if ( host->id == 0 )
			host->external = 0; /* mmc0: NAND */
		if ( host->id == 1)
			host->external = 1; /* mmc1: SD card */

	} else if ( get_bootdev == 1 )
	{
		if ( host->id == 0 )
			host->external = 1; /* mmc0: SD card */
		if ( host->id == 1 )
			host->external = 0; /* mmc1: NAND */
	}

	/* Get Register base of host controller */
	if ( host->external == 0 )
		host->pSDMMCHS_RegBase = HwSDCORE0SLOT0;
	else if ( host->external == 1 )
		host->pSDMMCHS_RegBase = HwSDCORE1SLOT0;

#if defined(CONFIG_TCC_EVB_PCA953x)
	if ( host->id == 0 )
		tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD0, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);
	else if ( host->id == 1 )
		tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, SD1, OUTPUT, OFF, SET_DIRECTION|SET_VALUE);

	mmc_leo_clock_onoff(host,LEO_CLK_OFF);

	mdelay(50);
#endif

	/* Get clock of host controller */
	if ( host->external == 0 )
	{
		host->fclk = clk_get(NULL,"sdhc0_slot0");

	} else if ( host->external == 1 )
	{
		host->fclk = clk_get(NULL,"sdhc1_slot0");
	}

	mmc_dbg("(%s)pSDMMCHS_RegBase: 0x%08X", mmc_hostname(host->mmc), (unsigned int)host->pSDMMCHS_RegBase );
	/* Check if the slot0 is mapped to port2, slot2 is mapped to port5 */
#if defined(CONFIG_TCC_EVB)
	if ( ((pSDCHCTRL->SDPORTCTRL & 0x7) != 0x2) || ((pSDCHCTRL->SDPORTCTRL & 0x700) != 0x500) )
#else
	if ( ((pSDCHCTRL->SDPORTCTRL & 0x7) != 0x5) || ((pSDCHCTRL->SDPORTCTRL & 0x700) != 0x400) )
#endif
	{
		mmc_dbg("Before:   SDCHCTRL->SDPORTCTRL: 0x%08X", pSDCHCTRL->SDPORTCTRL);
		pSDCHCTRL->SDPORTCTRL &= ~(0x707);
#if defined(CONFIG_TCC_EVB)
		pSDCHCTRL->SDPORTCTRL |= 0x502;
#else
		pSDCHCTRL->SDPORTCTRL |= 0x405;
#endif
		mmc_dbg("Modified: SDCHCTRL->SDPORTCTRL: 0x%08X", pSDCHCTRL->SDPORTCTRL);
	}
	if( First_INIT == 1 )
	{
		/* Stop SD/MMC clock of AHB and set to RESET state */
		BITCLR(HwIOBUSCFG->HCLKEN0, HwIOBUSCFG_SD);
		BITCLR(HwIOBUSCFG->HRSTEN0, HwIOBUSCFG_SD);
		mdelay(10);
		First_INIT = 0;
	}
#if defined(CONFIG_TCC_EVB)
	/* Set GPIO functionality */
	/* Set SD_D0(2), SD_D1(2), SD_D2(2), SD_D3(2) */
	BITCSET(HwGPIOE->GPFN1, ( HwPORTCFG_GPFN4_MASK |
				  HwPORTCFG_GPFN5_MASK |
				  HwPORTCFG_GPFN6_MASK |
				  HwPORTCFG_GPFN7_MASK ),
				( HwPORTCFG_GPFN4(2)   |
				  HwPORTCFG_GPFN5(2)   |
				  HwPORTCFG_GPFN6(2)   |
				  HwPORTCFG_GPFN7(2)   ));
	/* Set SD_D4(2), SD_D5(2), SD_D6(2), SD_D7(2), SD_CLK(2), SD_CMD(2) */
        BITCSET(HwGPIOE->GPFN2, ( HwPORTCFG_GPFN0_MASK |
                                  HwPORTCFG_GPFN1_MASK |
                                  HwPORTCFG_GPFN2_MASK |
                                  HwPORTCFG_GPFN3_MASK |
				  HwPORTCFG_GPFN4_MASK |
                                  HwPORTCFG_GPFN5_MASK ),
                                ( HwPORTCFG_GPFN0(2)   |
                                  HwPORTCFG_GPFN1(2)   |
				  HwPORTCFG_GPFN2(2)   |
                                  HwPORTCFG_GPFN3(2)   |
                                  HwPORTCFG_GPFN4(2)   |
                                  HwPORTCFG_GPFN5(2)   ));
	/* Set all pins of SD/MMC 2 to most strong driving strength */
	BITCSET(HwGPIOE->GPCD0, 0xFF000000, 0xFF000000); /* bit-15, bit-14, bit-13, bit-12 is all 0x3 */
	BITCSET(HwGPIOE->GPCD1, 0x00000FFF, 0x00000FFF); /* bit-21, bit-20, bit-19, bit-18, bit-17, bit-16 is 0x3 */

	/* Set GPIO for Card detect */
	BITCLR(HwGPIOA->GPFN0, Hw28-Hw24);
	BITCLR(HwGPIOA->GPEN, Hw6);             // input mode
	HwGPIOA->GPDAT &= ~Hw6;

	/* Set SD_D0(5), SD_D1(5), SD_D2(5), SD_D3(5),SD_D4(5), SD_D5(5), SD_D6(5), SD_D7(5) */
        BITCSET(HwGPIOB->GPFN0, ( HwPORTCFG_GPFN0_MASK |
                                  HwPORTCFG_GPFN1_MASK |
                                  HwPORTCFG_GPFN2_MASK |
                                  HwPORTCFG_GPFN3_MASK |
                                  HwPORTCFG_GPFN4_MASK |
                                  HwPORTCFG_GPFN5_MASK |
                                  HwPORTCFG_GPFN6_MASK |
                                  HwPORTCFG_GPFN7_MASK ),
                                ( HwPORTCFG_GPFN0(2)   |
                                  HwPORTCFG_GPFN1(2)   |
                                  HwPORTCFG_GPFN2(2)   |
                                  HwPORTCFG_GPFN3(2)   |
                                  HwPORTCFG_GPFN4(2)   |
                                  HwPORTCFG_GPFN5(2)   |
                                  HwPORTCFG_GPFN6(2)   |
                                  HwPORTCFG_GPFN7(2)   ));
	/* Set SD_CMD(5), SD_CLK(5) */
        BITCSET(HwGPIOB->GPFN1, ( HwPORTCFG_GPFN4_MASK |
                                  HwPORTCFG_GPFN5_MASK ),
                                ( HwPORTCFG_GPFN4(2)   |
                                  HwPORTCFG_GPFN5(2)   ));
	/* Set all pins of SD/MMC 5 to most strong driving strength */
	BITCSET(HwGPIOB->GPCD0, 0x0F00FFFF, 0x0F00FFFF); /* bit-13, bit-12, bit-7, bit-6,
							    bit-5, bit-4, bit-3, bit-2, bit-1, bit-0 is 0x3 */

	/* Set GPIO for Card detect */
	BITCLR(HwGPIOA->GPFN1, Hw12-Hw8);
        BITCLR(HwGPIOA->GPEN, Hw10);    // input mode
        HwGPIOA->GPDAT &= ~Hw10;
#else
	/* Set GPIO functionality */
	/* External SD/MMC */
        /* Set SD_CLK(4), SD_CMD(4) */
	if ( host->external == 1 )
	{
        	BITCSET(HwGPIOE->GPFN0, ( HwPORTCFG_GPFN6_MASK |
                	                  HwPORTCFG_GPFN7_MASK ),
                        	        ( HwPORTCFG_GPFN6(3)   |
                                	  HwPORTCFG_GPFN7(3)   ));
	        /* Set SD_D0(4), SD_D1(4), SD_D2(4), SD_D3(4) */
        	BITCSET(HwGPIOE->GPFN1, ( HwPORTCFG_GPFN0_MASK |
                	                  HwPORTCFG_GPFN1_MASK |
                        	          HwPORTCFG_GPFN2_MASK |
                                	  HwPORTCFG_GPFN3_MASK ),
	                                ( HwPORTCFG_GPFN0(3)   |
        	                          HwPORTCFG_GPFN1(3)   |
                	                  HwPORTCFG_GPFN2(3)   |
                        	          HwPORTCFG_GPFN3(3)   ));

	        /* Set all pins of SD/MMC 4 to most strong driving strength */
		BITCSET(HwGPIOE->GPCD0, 0x00FFF000, 0x00FFF000); /* bit-11, bit-10, bit-9, bit-8, bit-7, bit-6 is all 0x3 */

		/* Set GPIOF[20] for Card detect */
		BITCLR(HwGPIOF->GPFN2, Hw20-Hw16);
		BITCLR(HwGPIOF->GPEN, Hw20);	/* Set as input mode */
		HwGPIOA->GPDAT &= ~Hw20;

		/* Set the corresponding interrupt registers of GPIOF[20] */
		/* Select EI8 as GPIOF[20] */
		BITCSET(HwEINTSEL->EINTSEL2, HwEINTSEL2_EINT8_MASK, HwEINTSEL2_EINT8(SEL_GPIOF20));
		BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(SD_IRQ_NO));
		BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(SD_IRQ_NO));
		BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(SD_IRQ_NO));
		BITSET(HwPIC->MODEA0, TCC_ENABLE_BIT(SD_IRQ_NO));
		BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(SD_IRQ_NO));

		if ( HwGPIOF->GPDAT & (0x100000) )
			host->carddetect = CARD_REMOVE;

	} else if ( host->external == 0 )
        {
		/* Internal iNAND */
		/* Set SD_D0(5), SD_D1(5), SD_D2(5), SD_D3(5),SD_D4(5), SD_D5(5), SD_D6(5), SD_D7(5) */
		BITCSET(HwGPIOB->GPFN0, ( HwPORTCFG_GPFN0_MASK |
					  HwPORTCFG_GPFN1_MASK |
					  HwPORTCFG_GPFN2_MASK |
					  HwPORTCFG_GPFN3_MASK ),
					( HwPORTCFG_GPFN0(2)   |
					  HwPORTCFG_GPFN1(2)   |
					  HwPORTCFG_GPFN2(2)   |
					  HwPORTCFG_GPFN3(2)   ));

		#if defined(CONFIG_LEO_SDMMC_8BIT_INAND)
		BITCSET(HwGPIOB->GPFN0, ( HwPORTCFG_GPFN4_MASK |
					  HwPORTCFG_GPFN5_MASK |
					  HwPORTCFG_GPFN6_MASK |
					  HwPORTCFG_GPFN7_MASK ),
					( HwPORTCFG_GPFN4(2)   |
					  HwPORTCFG_GPFN5(2)   |
					  HwPORTCFG_GPFN6(2)   |
					  HwPORTCFG_GPFN7(2)   ));
		#endif

		/* Set SD_CMD(5), SD_CLK(5) */
		BITCSET(HwGPIOB->GPFN1, ( HwPORTCFG_GPFN4_MASK |
					  HwPORTCFG_GPFN5_MASK ),
					( HwPORTCFG_GPFN4(2)   |
					  HwPORTCFG_GPFN5(2)   ));
		/* Set all pins of SD/MMC 5 to most strong driving strength */
		#if defined(CONFIG_LEO_SDMMC_8BIT_INAND)
		BITCSET(HwGPIOB->GPCD0, 0x0F00FFFF, 0x0F00FFFF); /* Set to 0x3 is the top level */
		#else
		BITCSET(HwGPIOB->GPCD0, 0x0F0000FF, 0x0F0000FF); /* Set to 0x3 is the top level */
		#endif
	}
#endif

	if ( host->external == 0 )
	{
		/* Enable peripheral clock to SD/MMC core 0 form PLL */
		tca_ckc_setperi(PERI_SDMMC0,ENABLE,480000, PCDIRECTPLL1);
		host->peri_clk = tca_ckc_getperi(PERI_SDMMC0) * 100;

	} else if ( host->external == 1 )
	{
		/* Set the clock of external SD card to 24Mhz */
		mmc->f_max          = 24000000;

		/* Enable peripheral clock to SD/MMC core 1 form PLL */
		tca_ckc_setperi(PERI_SDMMC1,ENABLE,240000, PCDIRECTPLL1);
		host->peri_clk = tca_ckc_getperi(PERI_SDMMC1) * 100;
	}

	if ( First_INIT == 0 )
	{
		/* Enable SD/MMC clock of AHB */
		BITSET(HwIOBUSCFG->HCLKEN0, HwIOBUSCFG_SD);
		BITSET(HwIOBUSCFG->HRSTEN0, HwIOBUSCFG_SD);
		mdelay(10);
		First_INIT = -1;
        }

	/* Use the way of block bounce */
        mmc->max_phys_segs = 1;
        mmc->max_hw_segs   = 1;

        mmc->max_blk_size  = 512;       /* Block Length at max can be 1024 */
        mmc->max_blk_count = 0xFFFF;    /* No. of Blocks is 16 bits */
        //mmc->max_blk_count = 0x1024;    /* No. of Blocks is 16 bits */
        mmc->max_req_size  = mmc->max_blk_size * mmc->max_blk_count;
        mmc->max_seg_size  = mmc->max_req_size;
        mmc->ocr_avail     = MMC_VDD_32_33 | MMC_VDD_33_34; /* TODO: Will 1.8V be supported in future? */
        mmc->caps         |= MMC_CAP_4_BIT_DATA;

	if ( host->external == 0 )
	{
		#if defined(CONFIG_LEO_SDMMC_HIGHSPEED)
	        mmc->caps  |= MMC_CAP_MMC_HIGHSPEED | MMC_CAP_SD_HIGHSPEED;
		#endif

		/* The 8-bits data interface only available for internal iNAND */
		#if defined(CONFIG_LEO_SDMMC_8BIT_INAND)
		mmc->caps  |= MMC_CAP_8_BIT_DATA;
		#endif
	}

	/* Set SD Bus Voltage Select and Voltage support */
	if ( host-> id == 0 )
	{
		host->pSDMMCHS_RegBase->CONTL &= ~(0x00000F00);
		host->pSDMMCHS_RegBase->CONTL |= HwSD_POWER_VOL33; /* Set 3.3V TODO: 1.8V support? */
		host->pSDMMCHS_RegBase->CAP   &= ~(0x07000000);
		host->pSDMMCHS_RegBase->CAP   |= HwSD_VOL_SUPP33;  /* Support 3.3V TODO: 1.8V support? */

	}else if ( host-> id == 1 )
	{
		host->pSDMMCHS_RegBase->CONTL &= ~(0x00000F00);
		host->pSDMMCHS_RegBase->CONTL |= HwSD_POWER_VOL33; /* Set 3.3V TODO: 1.8V support? */
		host->pSDMMCHS_RegBase->CAP   &= ~(0x07000000);
                host->pSDMMCHS_RegBase->CAP   |= HwSD_VOL_SUPP33;  /* Support 3.3V TODO: 1.8V support? */
	}

	/* Set SD Bus Power bit */
	host->pSDMMCHS_RegBase->CONTL |= HwSD_POWER_POW;

	/* Request IRQ for SD/MMC Host controller */
	ret = request_irq(host->irq, leo_mmc_irq, IRQF_DISABLED, mmc_hostname(mmc), host);
        if (ret)
	{
                mmc_dbg("Unable to grab IRQ\n");
                goto irq_err;
        }

	/* Enable interrupt and set Timer of SD/MMC host controllers */
	host->pSDMMCHS_RegBase->STSEN = 0x03FF00FF;
	host->pSDMMCHS_RegBase->INTEN = 0x03FF01FF;
	host->pSDMMCHS_RegBase->CONTL &= ~(HwSD_POWER_SD4 | HwSD_POWER_SD8);
	BITCSET(host->pSDMMCHS_RegBase->TIME, 0x000F, 0x0E);

	platform_set_drvdata(pdev, host);
	tasklet_init(&host->finish_tasklet, mmc_tasklet_finish, (unsigned long)host);
	mmc_add_host(mmc);

	/* Request IRQ for external SD Card detection */
	if ( host->external == 1 )
        {
                /* Initialize the workqueue for card detection */
                INIT_WORK(&host->mmc_carddetect_work, mmc_leo_detect);

                ret = request_irq(SD_IRQ_NO,
                                  leo_mmc_cd_irq,
                                  IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING | IRQF_DISABLED,
                                  mmc_hostname(mmc),
                                  host);
                if(ret!=0)
                        printk("request_irq for card detection failed(%d)\n",ret);
        }

	printk("SD/MMC controller(%s:%d) init finished\n", DRIVER_NAME, host->id);
	return 0;

irq_err:
        mmc_dbg("Unable to configure MMC IRQs\n");
	BITCLR(HwIOBUSCFG->HCLKEN0, HwIOBUSCFG_SD);
        BITCLR(HwIOBUSCFG->HRSTEN0, HwIOBUSCFG_SD);
        clk_put(host->fclk);
err:
	mmc_dbg("Probe Failed");
        release_mem_region(res->start, res->end - res->start + 1);
        if (host)
                mmc_free_host(mmc);
        return ret;
}

static int leo_mmc_remove(struct platform_device *pdev)
{
	return 0;
}

static void mmc_tasklet_finish(unsigned long param)
{
        struct mmc_leo_host *host = (struct mmc_leo_host *)param;
        unsigned long flags;
        struct mmc_request *mrq;

        mrq = host->mrq;

        if (mrq->cmd->error || (mrq->data && (mrq->data->error || (mrq->data->stop && mrq->data->stop->error))))
	{
		host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTCMD; /* Reset CMD Line */
		host->pSDMMCHS_RegBase->TIME |= HwSD_TIME_RSTDAT; /* Reset DAT Line */
        }

        host->mrq = NULL;
        host->cmd = NULL;
        host->data = NULL;

        mmc_request_done(host->mmc, mrq);
}

/* TODO: Not yet implemented */
#ifdef CONFIG_PM
#define leo_mmc_suspend        NULL
#define leo_mmc_resume         NULL
#else
#define leo_mmc_suspend        NULL
#define leo_mmc_resume         NULL
#endif

static struct platform_driver leo_mmc_driver = {
	.probe          = leo_mmc_probe,
	.remove         = leo_mmc_remove,
	.suspend        = leo_mmc_suspend,
	.resume         = leo_mmc_resume,
	.driver         = {
		.name = DRIVER_NAME,
		.owner = THIS_MODULE,
	},
};

static int __init leo_mmc_init(void)
{
	mmc_dbg("leo_mmc_init");

	if ( bootdev )
		get_bootdev = bootdev;

	return platform_driver_register(&leo_mmc_driver);
}

static void __exit leo_mmc_exit(void)
{
	platform_driver_unregister(&leo_mmc_driver);
}

module_init(leo_mmc_init);
module_exit(leo_mmc_exit);

MODULE_DESCRIPTION("LEO SD/MMC Host Controller driver");
MODULE_LICENSE("GPL");
MODULE_ALIAS(DRIVER_NAME);
MODULE_AUTHOR("Garmin Inc. linuxplatformattaiwan@garmin.com");

