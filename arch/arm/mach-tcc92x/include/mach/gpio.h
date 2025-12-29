/*
 * arch/arm/mach-tcc92x/include/mach/gpio.h
 *
 * Written by <linux@telechips.com>
 * Modified: March 10, 2009
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN
 * NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
 * USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#ifndef __ASM_ARCH_TCC92X_GPIO_H
#define __ASM_ARCH_TCC92X_GPIO_H

#define GPIO_PORTA	(0 << 5)
#define GPIO_PORTB	(1 << 5)
#define GPIO_PORTC	(2 << 5)
#define GPIO_PORTD	(3 << 5)
#define GPIO_PORTE	(4 << 5)
#define GPIO_PORTF	(5 << 5)

#define gpio_get_value	__gpio_get_value
#define gpio_set_value	__gpio_set_value
#define gpio_cansleep	__gpio_cansleep

#if defined(CONFIG_MACH_LEO)
#define ARCH_NR_GPIOS	256
#define GPIOA_BASE 0
#define GPIOA_NUMBER 16
#define GPIOB_BASE GPIOA_BASE+GPIOA_NUMBER
#define GPIOB_NUMBER 32
#define GPIOC_BASE GPIOB_BASE+GPIOB_NUMBER
#define GPIOC_NUMBER 32
#define GPIOD_BASE GPIOC_BASE+GPIOC_NUMBER
#define GPIOD_NUMBER 26
#define GPIOE_BASE GPIOD_BASE+GPIOD_NUMBER
#define GPIOE_NUMBER 32
#define GPIOF_BASE GPIOE_BASE+GPIOE_NUMBER
#define GPIOF_NUMBER 28
#define CURRENT_NR_GPIOS GPIOF_BASE+GPIOF_NUMBER
#else
#define ARCH_NR_GPIOS	(GPIO_PORTF|28)
#endif

int gpio_to_irq(unsigned gpio);
#include <asm-generic/gpio.h>

#endif
