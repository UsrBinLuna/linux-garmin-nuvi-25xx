#
# Makefile for the linux kernel.
#
# Common support
#obj-$(CONFIG_ARCH_TCC93XX) += io.o irq.o devices.o time.o tca_ckc.o idle.o gpio.o tca_adconv.o tcc_adc.o tcc_display.o pm.o

obj-$(CONFIG_ARCH_TCC93XX) += io.o irq.o devices.o time.o tca_ckc.o idle.o gpio.o tcc_display.o pm.o
obj-$(CONFIG_ARCH_TCC93XX)	+= tcc_asm.o
obj-$(CONFIG_ARCH_TCC93XX)	+= tcc_power.o
#obj-$(CONFIG_DRAM_DDR2)		+= tcc_ddr2.o
obj-$(CONFIG_DDR2_PL341)	+= tcc_ddr2.o
obj-$(CONFIG_DDR2_LPCON)	+= tcc_ddr.o
obj-$(CONFIG_DRAM_DDR3)		+= tcc_ddr.o
obj-$(CONFIG_ARCH_TCC93XX) += clock.o
obj-$(CONFIG_ARCH_TCC93XX) += tca_adconv.o tcc_adc.o

obj-$(CONFIG_CPU_FREQ_TCC93XX)	+= cpufreq.o

obj-$(CONFIG_MACH_TCC9300) += board-tcc9300.o board-tcc9300-gpio.o
obj-$(CONFIG_MACH_TCC9300) += board-tcc9300-keypad.o
obj-$(CONFIG_MACH_TCC9300ST) += board-tcc9300.o board-tcc9300-gpio.o
obj-$(CONFIG_MACH_TCC9300CM) += board-tcc9300.o board-tcc9300-gpio.o
obj-$(CONFIG_MACH_TCC9300CM) += board-tcc9300-keypad.o

#obj-$(CONFIG_ARCH_TCC) += tcc_ckc_ctrl.o
obj-$(CONFIG_ARCH_TCC) += arm_ioctlutil.o

#obj-$(CONFIG_TCC_PM) += pm.o pm_asm.o
