/* linux/include/asm-arm/arch-tcc83x/debug-macro.S
 *
 * Debugging macro include header
 *
 *  Copyright (C) 1994-1999 Russell King
 *  Moved from linux/arch/arm/kernel/debug.S by Ben Dooks
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
*/

		.macro	addruart,rx
		mrc	p15, 0, \rx, c1, c0
		tst	\rx, #1					@ MMU enabled?
		moveq	\rx, #0x90000000	@ physical base address
		movne	\rx, #0x90000000	@ virtual base
		orr	\rx, \rx, #0x0000A000	@ UART3 debug port
		.endm

		.macro	senduart,rd,rx
		strb	\rd, [\rx]
		.endm

		.macro	busyuart,rd,rx
		.endm

		.macro	waituart,rd,rx
1001:
		ldr \rd, [\rx, #0x14]
		tst \rd, #0x20
		
		beq 1001b
		.endm
