/*
 * include/linux/spi/tcc_tsif.h
 *
 * Author:  <linux@telechips.com>
 * Created: 1st April, 2009
 * Description: Driver for Telechips SPI (GPSB) Controllers
 *              SPI slave mode for DXB TSIF (Transport Stream Interface) modules
 *
 * Copyright (c) Telechips, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 */
#ifndef __TCC_TSIF_H__
#define __TCC_TSIF_H__

/* Select GPSB channel */
#if defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_TCC9300) || defined(CONFIG_MACH_TCC9300ST) || defined(CONFIG_MACH_TCC9300CM) || defined(CONFIG_MACH_LEO)
#define TSIF_SPI_NUM	1
#elif defined(CONFIG_MACH_TCC9200S)
#define TSIF_SPI_NUM	0
#endif

#define TSIF_DEV_MAJOR 252
#define TSIF_DEV_NAME "tcc-tsif"

#define TSIF_PACKET_SIZE 188
#define PID_MATCH_TABLE_MAX_CNT 32


struct tcc_tsif_param {
    unsigned int ts_total_packet_cnt;
    unsigned int ts_intr_packet_cnt;
    unsigned int mode;
	unsigned int dma_mode;	// DMACTR[MD]: DMA mode register
#define DMA_NORMAL_MODE		0x00
#define DMA_MPEG2TS_MODE	0x01
};

struct tcc_tsif_pid_param {
    unsigned int pid_data[PID_MATCH_TABLE_MAX_CNT];
    unsigned int valid_data_cnt;
};


#define IOCTL_TSIF_DMA_START        _IO(TSIF_DEV_MAJOR, 1)
#define IOCTL_TSIF_DMA_STOP         _IO(TSIF_DEV_MAJOR, 2)
#define IOCTL_TSIF_GET_MAX_DMA_SIZE _IO(TSIF_DEV_MAJOR, 3)
#define IOCTL_TSIF_SET_PID          _IO(TSIF_DEV_MAJOR, 4)
#define IOCTL_TSIF_DXB_POWER		_IO(TSIF_DEV_MAJOR, 5)
#define IOCTL_TSIF_SET_PCRPID		_IO(TSIF_DEV_MAJOR, 6)
#define IOCTL_TSIF_GET_STC			_IO(TSIF_DEV_MAJOR, 7)


#endif /*__TCC_TSIF_H__*/
