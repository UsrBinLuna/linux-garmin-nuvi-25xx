#
# Makefile for the linux kernel.
#
# Common support

ifeq ($(TARGET_BUILD_VARIANT), $(filter $(TARGET_BUILD_VARIANT), eng userdebug))
        EXTRA_CFLAGS            += -DANDROID_ENG_BUILD
else
        EXTRA_CFLAGS            += -DANDROID_USER_BUILD
endif

obj-$(CONFIG_ARCH_TCC92X) += io.o irq.o devices.o time.o \
	tca_ckc.o pm.o gpio.o nand_partitions.o tcc_display.o

obj-$(CONFIG_TCC_EHI) += IO_EHI.o IO_IPC.o ipc_tty.o

ifeq ($(CONFIG_PM),y)
obj-$(CONFIG_ARCH_TCC92X)	+= tcc_asm.o
obj-$(CONFIG_ARCH_TCC92X)	+= tcc_power.o
obj-$(CONFIG_ARCH_TCC92X)	+= tcc_wakeup.o
obj-$(CONFIG_DRAM_MDDR)		+= tcc_lpddr.o
obj-$(CONFIG_DRAM_DDR2)		+= tcc_ddr2.o
obj-$(CONFIG_ARCH_TCC92X)	+= clock.o
endif

# Specific board support

obj-$(CONFIG_ARCH_TCC92X)	+= idle.o
obj-$(CONFIG_ARCH_TCC92X)	+= tca_adconv.o tcc_adconv.o tcc_adc.o

obj-$(CONFIG_CPU_FREQ_TCC92X)	+= cpufreq.o

obj-$(CONFIG_MACH_TCC9200S)	+= board-tcc9200s.o board-tcc9200s-gpio.o
obj-$(CONFIG_MACH_TCC9200S)	+= board-tcc9200s-keypad.o

obj-$(CONFIG_MACH_TCC9200)	+= board-tcc9200.o board-tcc9200-gpio.o
obj-$(CONFIG_MACH_TCC9200)	+= board-tcc9200-keypad.o

obj-$(CONFIG_MACH_TCC9201)	+= board-tcc9201.o board-tcc9201-gpio.o
obj-$(CONFIG_MACH_TCC9201)	+= board-tcc9201-keypad.o

obj-$(CONFIG_MACH_TCC8900)	+= board-tcc8900.o board-tcc8900-gpio.o
obj-$(CONFIG_MACH_TCC8900)	+= board-tcc8900-keypad.o

obj-$(CONFIG_MACH_LEO)		+= board-tccleo.o board-tccleo-gpio.o
obj-$(CONFIG_MACH_LEO)		+= board-tccleo-keypad.o
obj-$(CONFIG_MACH_LEO)		+= board-tccleo-pmic.o board-tccleo-info.o
