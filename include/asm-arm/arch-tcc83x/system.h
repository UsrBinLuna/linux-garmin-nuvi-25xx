/*
 * Copied from linux/include/asm-arm/arch-sa1100/system.h
 * Copyright (c) 1999 Nicolas Pitre <nico@cam.org>
 */
#ifndef __ASM_ARCH_SYSTEM_H
#define __ASM_ARCH_SYSTEM_H
#include <linux/clk.h>

#include <asm/mach-types.h>
#include <asm/hardware.h>

static inline void arch_idle(void)
{
	cpu_do_idle();
}

static inline void tcc83x_arch_reset(char mode)
{
#if 0
	tcc83x_writew(1, ARM_RSTCT1);
#else
	printk("%s: Not Implements\n", __func__);
#endif
}

static inline void arch_reset(char mode)
{
	tcc83x_arch_reset(mode);
}

#endif
