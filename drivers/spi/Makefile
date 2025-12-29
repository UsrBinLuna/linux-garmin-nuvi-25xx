#
# Makefile for kernel SPI drivers.
#

ifeq ($(CONFIG_SPI_DEBUG),y)
EXTRA_CFLAGS += -DDEBUG
endif

# small core, mostly translating board-specific
# config declarations into driver model code
obj-$(CONFIG_SPI_MASTER)		+= spi.o

# SPI master controller drivers (bus)
obj-$(CONFIG_SPI_ATMEL)			+= atmel_spi.o
obj-$(CONFIG_SPI_BFIN)			+= spi_bfin5xx.o
obj-$(CONFIG_SPI_BITBANG)		+= spi_bitbang.o
obj-$(CONFIG_SPI_AU1550)		+= au1550_spi.o
obj-$(CONFIG_SPI_BUTTERFLY)		+= spi_butterfly.o
obj-$(CONFIG_SPI_GPIO)			+= spi_gpio.o
obj-$(CONFIG_SPI_IMX)			+= spi_imx.o
obj-$(CONFIG_SPI_LM70_LLP)		+= spi_lm70llp.o
obj-$(CONFIG_SPI_PXA2XX)		+= pxa2xx_spi.o
obj-$(CONFIG_SPI_OMAP_UWIRE)		+= omap_uwire.o
obj-$(CONFIG_SPI_OMAP24XX)		+= omap2_mcspi.o
obj-$(CONFIG_SPI_ORION)			+= orion_spi.o
obj-$(CONFIG_SPI_MPC52xx_PSC)		+= mpc52xx_psc_spi.o
obj-$(CONFIG_SPI_MPC83xx)		+= spi_mpc83xx.o
obj-$(CONFIG_SPI_S3C24XX_GPIO)		+= spi_s3c24xx_gpio.o
obj-$(CONFIG_SPI_S3C24XX)		+= spi_s3c24xx.o
obj-$(CONFIG_SPI_TXX9)			+= spi_txx9.o
obj-$(CONFIG_SPI_XILINX)		+= xilinx_spi.o
obj-$(CONFIG_SPI_SH_SCI)		+= spi_sh_sci.o
# 	... add above this line ...
# S: telechips
obj-$(CONFIG_SPI_TCC8300)       += spi_tcc83x.o
obj-$(CONFIG_SPI_TCC8300_DMA)   += spi_tcc83x_dma.o

obj-$(CONFIG_ARCH_TCC92X) += tcc/
obj-$(CONFIG_ARCH_TCC93XX) += tcc/ 
obj-$(CONFIG_ARCH_TCC79X) += tca_spi_hwset.o

obj-$(CONFIG_SPI_TCC7901_MASTER)        += spi_tcc79x.o
obj-$(CONFIG_TSIF_TCC7901_SLAVE)        += tsif_tcc79x.o

obj-$(CONFIG_SPI_TCC9200_MASTER)        += tcc9200_spi.o

obj-$(CONFIG_SPI_TCC9200_TSIF_SLAVE)    += tsdemux/ tcc9200_tsif.o

obj-$(CONFIG_SPI_TCC9300_MASTER)        += tcc9300_spi.o
obj-$(CONFIG_SPI_TCC9300_TSIF_SLAVE)    += tsdemux/ tcc9300_tsif.o
obj-$(CONFIG_TSIF_TCC9300)              += tsdemux/ tcc9300_tsif_module.o
# E: telechips

# SPI protocol drivers (device/link on bus)
obj-$(CONFIG_SPI_SPIDEV)	+= spidev.o
obj-$(CONFIG_SPI_TLE62X0)	+= tle62x0.o
# 	... add above this line ...

# SPI slave controller drivers (upstream link)
# 	... add above this line ...

# SPI slave drivers (protocol for that link)
# 	... add above this line ...
