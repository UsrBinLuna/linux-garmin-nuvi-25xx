/*
 * linux/drivers/serial/tcc_serial.c
 *
 * Based on: drivers/serial/s3c2410.c and driver/serial/bfin_5xx.c
 * Author:  <linux@telechips.com>
 * Created: June 10, 2008
 * Description: Driver for onboard UARTs on the Telechips TCC Series
 *
 * Copyright (C) 2008-2009 Telechips 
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
#include <linux/ioport.h>
#include <linux/platform_device.h>
#include <linux/init.h>
#include <linux/sysrq.h>
#include <linux/console.h>
#include <linux/tty.h>
#include <linux/tty_flip.h>
#include <linux/serial_core.h>
#include <linux/serial.h>
#include <linux/delay.h>
#include <linux/clk.h>
#include <linux/serial_reg.h>

#include <asm/io.h>
#include <asm/irq.h>

#include <mach/hardware.h>
#include <mach/irqs.h>
#include <linux/cpufreq.h>

#if 0// def CONFIG_MACH_TCC8900
#include <bsp.h>
#include <mach/tcc_pca953x.h>
#include "tcc/tca_serial.h"
#include "tcc_serial.h"
#define DRV_NAME "tcc8900-uart"
#define CONSOLE_PORT 0
#define	CONSOLE_BASE	*(volatile unsigned long *)0xF0532000
#endif

#if defined(CONFIG_MACH_TCC9200S) || defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_LEO)
#include <bsp.h>
#if defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_LEO)
#include <mach/tcc_pca953x.h>
#endif
#include "tca_serial.h"
#include "tcc9200_serial.h"
#define DRV_NAME "tcc9200-uart"
#define CONSOLE_PORT 0
#define CONSOLE_BASE	*(volatile unsigned long *)0xF0532000
#endif

extern int tcc_bt_power_control(int on_off);
#define BAUDRATE  115200
#define UART_BT_PORT        1
#define UART_CONSOLE_PORT   0

//#define TX_RX_DATA_DEBUG      
//#define UART_AND_SLEEP_USE
//#define DMA_AND_NO_SLEEP_USE

#if defined(CONFIG_CPU_FREQ_TCC92X)
#define ENABLE_BT_UART_CPU_FREQ 	500000
#define DISABLE_BT_UART_CPU_FREQ 	0
#endif

#if defined(CONFIG_SERIAL_TCC_DMA)
//BlueZ Serial Driver Limitation [not allowed to use sleep func.]
//#define CONFIG_SERIAL_TCC_DMA_TX
#define CONFIG_SERIAL_TCC_DMA_RX

enum
{
	SERIAL_DMA_IDLE = 0,
	SERIAL_DMA_START,
	SERIAL_DMA_SENDING,
}SERIAL_DMA_STATE;

static int DMA_STATE = SERIAL_DMA_IDLE;
#endif

#if defined (CONFIG_SERIAL_TCC_DMA_TX) || defined (CONFIG_SERIAL_TCC_DMA_RX)
#include <linux/dma-mapping.h>

#define UART1           1
#define DMA_PORT	    UART1   // UART1 
#define DMA_TX_CH_NUM   0   // GDMA1-0
#define DMA_TX_INT	    INT_DMA1_CH0
#define DMA_BUF_SIZE    FIFOSIZE
#define DMA_TX_MODE     0
//#define HwGDMA_BASE     HwGDMA0_BASE  // GDMA1
#define HwGDMA_BASE     HwGDMA1_BASE  // GDMA1
//#define HwGDMA_BASE     HwGDMA2_BASE  // GDMA1
//#define HwGDMA_BASE     HwGDMA3_BASE  // GDMA1
#endif

#ifdef CONFIG_SERIAL_TCC_DMA_RX
#define DMA_CH_NUM_RX   1   // GDMA1-1
#define DMA_RX_MODE     1
#if ( CONFIG_HZ == 1000 )
#define TIME_STEP       10//(10*HZ)
#else
#define TIME_STEP       1//(1*HZ)      
#endif
#define DMA_RX_BUF_SIZE 0x1000     
#include <linux/time.h>  
#include <linux/timer.h> 
#include <linux/delay.h>   

void *dma_rx_buffer, *dma_rx_buffer_physical;
struct timer_list  *timer;
static int rx_dma_tail=0;
void *kerneltimer_timeover(void *arg );
static int timer_state=0;
static DECLARE_WORK(work_queue, kerneltimer_timeover);
static unsigned long start_value;
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_TX
#define HwGDMA_UART0_TX_BASE    HwGDMA2_BASE            /* GDMA2   */
#define DMA_TX_INT_UART0        INT_DMA2_CH0
#define DMA_TX_CH_NUM_UART0     0                       /* GDMA2-0 */

#ifdef  CONFIG_SERIAL_LEO_DMA_UART0
unsigned long isr8250_activity;
#define DMA_RX_CH_NUM_UART0	2 			/* GDMA1-2 */
#define DMA_RX_INT_UART0	INT_DMA1_CH2
#define CONFIG_SERIAL_TCC_UART_RXDMA_BUFSIZE	32768	/*	32KB	*/
#define CONFIG_SERIAL_TCC_UART_RXDMA_TIMEOUT	1	/*	1ns	*/
static void tcc_serial_start_rx_dma(struct uart_port *port);
static void tcc_serial_stop_tx_dma(struct uart_port *port);
#endif
#endif
#define TIMEOUT     jiffies_to_msecs(1000)

#define UART_IER_ELSI   UART_IER_RLSI 

/* UARTx_LCR Masks                                              */
#define WLS(x)      (((x)-5) & 0x03)    /* Word Length Select */
#define STB         0x04                /* Stop Bits            */
#define PEN         0x08                /* Parity Enable        */
#define EPS         0x10                /* Even Parity Select   */
#define SP          0x20                /* Stick Parity         */
#define SB          0x40                /* Set Break            */
#define DLAB        0x80                /* Divisor Latch Access */

/* UARTx_MCR Mask                                       */
#define AFE         0x20    /* Auto Flow Control Enable */
#define LOOP        0x10    /* Loopback Mode Enable     */
#define RTS         0x02    /* Request To Sent          */

/* UARTx_LSR Masks                                      */
#define DR          0x01    /* Data Ready               */
#define OE          0x02    /* Overrun Error            */
#define PE          0x04    /* Parity Error             */
#define FE          0x08    /* Framing Error            */
#define BI          0x10    /* Break Interrupt          */
#define THRE        0x20    /* THR Empty                */
#define TEMT        0x40    /* TSR and UART_THR Empty   */

/* UARTx_IER Masks */
#define ERXI    0x01
#define ETXI    0x02
#define ELSI    0x04

#define OFFSET_THR    0x00	/* Transmit Holding register            */
#define OFFSET_RBR    0x00	/* Receive Buffer register              */
#define OFFSET_DLL    0x00	/* Divisor Latch (Low-Byte)             */
#define OFFSET_IER    0x04	/* Interrupt Enable Register            */
#define OFFSET_DLM    0x04	/* Divisor Latch (High-Byte)            */
#define OFFSET_IIR    0x08	/* Interrupt Identification Register    */
#define OFFSET_FCR    0x08	/* FIFO Control Register                */
#define OFFSET_LCR    0x0C	/* Line Control Register                */
#define OFFSET_MCR    0x10	/* Modem Control Register               */
#define OFFSET_LSR    0x14	/* Line Status Register                 */
#define OFFSET_MSR    0x18	/* Modem Status Register                */
#define OFFSET_SCR    0x1C	/* SCR Scratch Register                 */
#define OFFSET_AFT    0x20	/* AFC Trigger Level Register           */
#define OFFSET_UCR    0x24	/* UART Control Register                */

#define portaddr(port, reg) ((port)->membase + (reg))

#define rd_regb(port, reg) (__raw_readb(portaddr(port, reg)))
#define rd_regl(port, reg) (__raw_readl(portaddr(port, reg)))

#define wr_regl(port, reg, val) \
    do { __raw_writel(val, portaddr(port, reg)); } while(0)
#define wr_regb(port, reg, val) \
    do { __raw_writeb(val, portaddr(port, reg)); } while(0)



/* structures */

struct tcc_uart_clksrc {
	const char	    *name;
	unsigned int	divisor;
	unsigned int	min_baud;
	unsigned int	max_baud;
};

struct tcc_uart_info {
	char			*name;
	unsigned int	type;
	unsigned int	fifosize;
};

struct tcc_reg_info {
	unsigned long	bDLL;
	unsigned long	bIER;
	unsigned long	bDLM;
	unsigned long	bLCR;
	unsigned long	bMCR;
	unsigned long	bSCR;
	unsigned long	bFCR;
	unsigned long	bMSR;
	unsigned long	bAFT;
	unsigned long	bUCR;
};

#ifdef CONFIG_SERIAL_TCC_DMA_TX
typedef struct _tcc_dma_buf_t {
    char *addr;
    dma_addr_t dma_addr;
    int  buf_size; // total size of DMA
} tcc_dma_buf_t;
#endif

struct uart_tcc_dma {
        int is_buf_dma_alloced;
        int rx_dma_channel;
        int tx_dma_channel;
        dma_addr_t rx_buf_dma_phys;     /* Physical adress of RX DMA buffer */
        dma_addr_t tx_buf_dma_phys;     /* Physical adress of TX DMA buffer */
        int tx_buf_size;
        int tx_dma_state;
        int rx_dma_state;
        spinlock_t rx_lock;
        spinlock_t tx_lock;
        int rx_buf_size;
        unsigned char *rx_buf;
        unsigned int prev_rx_dma_pos;
        struct timer_list rx_timer;     /* timer to poll activity on rx dma */
        int rx_timeout;
};

struct tcc_uart_port {
	unsigned char			rx_claimed;
	unsigned char			tx_claimed;

	struct tcc_uart_info	*info;
	struct tcc_uart_clksrc	*clksrc;
	struct clk				*clk;
	struct clk				*baudclk;
	struct uart_port		port;
	struct semaphore 		sem;
    wait_queue_head_t wait_q;
    int    fifosize;
    char *name;
#ifdef CONFIG_SERIAL_LEO_DMA_TX
    struct uart_tcc_dma    uart_dma;
#endif
#ifdef CONFIG_SERIAL_TCC_DMA_TX
    wait_queue_head_t wait_dma_q;
	tcc_dma_buf_t	dma_tx_buffer;
#endif
	struct tcc_reg_info		reg;	// for suspend/resume
};

/* configuration defines */

#if 1
//#define dbg(x...) printk(KERN_DEBUG "tcc uart: ");
#define dbg printk
#else /* no debug */
#define dbg(x...) do {} while(0)
#endif

/* UART name and device definitions */

#define TCC_SERIAL_NAME	"ttySAC"
#define TCC_SERIAL_MAJOR	204
#define TCC_SERIAL_MINOR	64

/* conversion functions */

#define tcc_dev_to_port(__dev) (struct uart_port *)dev_get_drvdata(__dev)

/* Number of serial ports */
#define NR_PORTS (6)

#define FIFOSIZE (16) /* defend on FCR */

#define tx_enabled(port)	((port)->unused[0])
#define rx_enabled(port)	((port)->unused[1])
#define port_used(port)		((port)->unused1)

#if defined(CONFIG_CPU_FREQ_TCC92X)
extern struct tcc_freq_table_t gtBtClockLimitTable;
#endif
static void tcc_serial_console_putchar(struct uart_port *port, int ch);
extern void tcc_serial_uart_putchar(struct uart_port *port, int ch);

int tcc_serial_init_ports(struct tcc_uart_port *ourport, struct tcc_uart_info *info, struct platform_device *pdev);

static struct uart_ops tcc_serial_ops;

static struct tcc_uart_port tcc_serial_ports[NR_PORTS] = {
	[0] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[0].port.lock),
			.iotype		= UPIO_MEM,
			.irq		= INT_UART0,
			.uartclk	= 0,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 0,
		},
        .name = "uart0"
	},
	[1] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[1].port.lock),
			.iotype		= UPIO_MEM,
			.uartclk	= 0,
			.irq		= INT_UART1,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 1,
		},
        .name = "uart1"
	},
#if defined(_EXTRAUART_)
	[2] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[2].port.lock),
			.iotype		= UPIO_MEM,
			.irq		= INT_UART2,
			.uartclk	= 0,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 2,
		},
        .name = "uart2"
	},
	[3] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[3].port.lock),
			.iotype		= UPIO_MEM,
			.irq		= INT_UART3,
			.uartclk	= 0,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 3,
		},
        .name = "uart3"
	},
	[4] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[4].port.lock),
			.iotype		= UPIO_MEM,
			.irq		= INT_UART4,
			.uartclk	= 0,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 4,
		},
        .name = "uart4"
	},
	[5] = {
		.port = {
			.lock		= __SPIN_LOCK_UNLOCKED(tcc_uart_port[5].port.lock),
			.iotype		= UPIO_MEM,
			.irq		= INT_UART5,
			.uartclk	= 0,
			.fifosize	= FIFOSIZE,
			.ops		= &tcc_serial_ops,
			.flags		= UPF_BOOT_AUTOCONF,
			.line		= 5,
		},
        .name = "uart5"
	},
#endif

};

#ifdef CONFIG_SERIAL_TCC_DMA_RX

void kerneltimer_registertimer(struct timer_list* ptimer, unsigned long timeover,struct uart_port *port )
{
     init_timer( ptimer );
     ptimer->expires  = get_jiffies_64() + timeover;
     ptimer->data     = (unsigned long)port;
     ptimer->function = (void *)kerneltimer_timeover;
     add_timer( ptimer);
}

void my_uart_rx_process(unsigned long arg)
{
    volatile int current_tail,current_head, i, rts_state;
    struct uart_port *port;
    unsigned int ch = 0;
    unsigned uerstat = 0, flag;
    struct tty_struct *tty;
    unsigned char *buffer;

    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
    int cur_addr = tca_dma_dmacurrentaddress(DMA_CH_NUM_RX, (unsigned long *)pDMA);

    port = (struct uart_port *)arg;
    buffer = (unsigned char *)dma_rx_buffer;
    current_tail = rx_dma_tail & (DMA_RX_BUF_SIZE-1);
    current_head = cur_addr & (DMA_RX_BUF_SIZE-1);

    spin_lock(port->lock);

    if (current_head != current_tail) 
    {
        if (current_head > current_tail) 
            rts_state = current_head - current_tail;
        else 
            rts_state = DMA_RX_BUF_SIZE - current_tail - current_head;

        if (rts_state > 2048) 
        {
            printk("RTS ON[0x%x : 0x%x]\n", cur_addr, current_tail);
            wr_regl(port, OFFSET_MCR, rd_regl(port, OFFSET_MCR) & ~Hw1);
        }

      tty = port->info->port.tty;

      flag = TTY_NORMAL;
      port->icount.rx++;

      if (uerstat & UART_LSR_BI) {
          port->icount.brk++;
          goto out;
      }

      if (uerstat & UART_LSR_FE)
          port->icount.frame++;
      if (uerstat & UART_LSR_OE)
          port->icount.overrun++;

      uerstat &= port->read_status_mask;

      if (uerstat & UART_LSR_BI)
          flag = TTY_BREAK;
      else if (uerstat & UART_LSR_PE)
          flag = TTY_PARITY;
      else if (uerstat & ( UART_LSR_FE | UART_LSR_OE))
          flag = TTY_FRAME;      
      
      if (current_head < current_tail)
        current_head += (DMA_RX_BUF_SIZE);

      //printk("[#### BT ####] DMA_RX size[%d] head[%d] tail[%d]\n", (current_head-current_tail), current_head, current_tail);

      for(i=current_tail;i<current_head;i++) 
      {
          if (timer_state == 0) break;
          if (i >= DMA_RX_BUF_SIZE)
            ch = buffer[i-DMA_RX_BUF_SIZE];
          else
            ch = buffer[i];

          if (uart_handle_sysrq_char(port, ch))
              goto out;
          /* put the received char into UART buffer */
          uart_insert_char(port, uerstat, UART_LSR_OE, ch, flag);
          tty_flip_buffer_push(tty);
          rx_dma_tail++;
      }

      if (rts_state > 2048) 
      {
        printk("RTS OFF\n");
        wr_regl(port, OFFSET_MCR, rd_regl(port, OFFSET_MCR) | Hw1);
      }
out:
    spin_unlock(port->lock);

    }
}

void *kerneltimer_timeover(void *arg )
{
    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
    int cur_addr = tca_dma_dmacurrentaddress(DMA_CH_NUM_RX, (unsigned long *)pDMA);

    
    if (start_value == cur_addr) 
    {
        if (start_value == 0x20000000) 
            my_uart_rx_process((unsigned long)arg);
    } 
    else 
    {
        if (start_value != 0x20000000) 
        {
            rx_dma_tail = (int) dma_rx_buffer_physical;
            start_value = 0x20000000;
        }

        my_uart_rx_process((unsigned long)arg);
    }

    if (timer_state == 1)
        kerneltimer_registertimer( timer, TIME_STEP,arg );

    return 0;
}

int kerneltimer_init(struct uart_port *port)
{
    timer= kmalloc( sizeof( struct timer_list ), GFP_KERNEL );
    if( timer== NULL ) return -ENOMEM;
    memset( timer, 0, sizeof( struct timer_list) );
    kerneltimer_registertimer( timer,TIME_STEP,port );

    return 0;
}
#endif

static inline struct tcc_uart_port *to_ourport(struct uart_port *port)
{
	return container_of(port, struct tcc_uart_port, port);
}

/* translate a port to the device name */

static inline const char *tcc_serial_portname(struct uart_port *port)
{
	return to_platform_device(port->dev)->name;
}


static void tcc_serial_stop_tx(struct uart_port *port)
{
    printk("[#### BT ####] tcc_serial_stop_tx port[%d]\n", port->line);
    
    while(!(rd_regl(port, OFFSET_LSR)) & TEMT)
        continue;

    if(tx_enabled(port)){
        disable_irq(port->irq);
#ifdef CONFIG_SERIAL_TCC_DMA_TX
       // disable_irq(DMA_TX_INT);
#endif
        tx_enabled(port) = 0;
    }
}


static int get_writable_fifo_size(struct uart_port *port)
{
    unsigned int ier; 
    struct timeval tv;

#ifdef CONFIG_SERIAL_TCC_DMA_TX
	struct circ_buf *xmit = &port->info->xmit;
    int tmp;
#else
    struct circ_buf *xmit = &port->info->xmit;
#endif

    ier = rd_regl(port, OFFSET_IER);
    wr_regl(port, OFFSET_IER, ier | Hw1);

#ifdef CONFIG_SERIAL_TCC_DMA_TX
    #ifdef UART_AND_SLEEP_USE
    if (interruptible_sleep_on_timeout(&(tcc_serial_ports[port->line].wait_q), TIMEOUT) != 0) 
    #endif
    {
        if(port->line == DMA_PORT) 
        {
            int f_size = 0;
            tmp = xmit->head - xmit->tail;
            f_size = ((tmp > 0) ? tmp : UART_XMIT_SIZE + tmp);
            
            if (f_size > FIFOSIZE) 
            {
                f_size = FIFOSIZE;
            }
            return f_size;
        } 
        else 
        {
            return FIFOSIZE;
        }
    }

    if(port->line == DMA_PORT) 
    {
        tmp = xmit->head - xmit->tail;
        return ((tmp > 0) ? tmp : UART_XMIT_SIZE + tmp);
    } 
    else if(interruptible_sleep_on_timeout(&(tcc_serial_ports[port->line].wait_q), TIMEOUT) != 0) 
    {
        return FIFOSIZE;
    }
#else
    
    #ifdef UART_AND_SLEEP_USE
    if(interruptible_sleep_on_timeout(&(tcc_serial_ports[port->line].wait_q), TIMEOUT) != 0) 
    #endif
    {
        return FIFOSIZE;
    }    
#endif
    return 0;
}


static void update_fifo_size(struct uart_port *port)
{
#ifdef CONFIG_SERIAL_TCC_DMA_TX
    if(port->line == DMA_PORT)
        tcc_serial_ports[port->line].fifosize = get_writable_fifo_size(port);
    else if (tcc_serial_ports[port->line].fifosize <= 0) 
        tcc_serial_ports[port->line].fifosize = get_writable_fifo_size(port);
#else  
    if (tcc_serial_ports[port->line].fifosize <= 0) 
    {
        tcc_serial_ports[port->line].fifosize = get_writable_fifo_size(port);
    }
#endif
}


static void tcc_serial_start_tx(struct uart_port *port)
{
	struct circ_buf *xmit = &port->info->xmit;
	unsigned long flags;
#ifdef CONFIG_SERIAL_TCC_DMA_TX
    struct tcc_uart_port *ourport;
    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
#endif

    if(!tx_enabled(port)) {
        enable_irq(port->irq);
#ifdef CONFIG_SERIAL_TCC_DMA_TX
       // enable_irq(DMA_TX_INT);
#endif
        tx_enabled(port) = 1;
    }

	local_irq_save(flags);
	if (port->x_char) {
        update_fifo_size(port);
        if (tcc_serial_ports[port->line].fifosize > 0) {

            tcc_serial_uart_putchar(port, port->x_char);
            port->icount.tx++;
            port->x_char = 0;
            tcc_serial_ports[port->line].fifosize--;
        }
	}

     if (uart_circ_empty(xmit) || uart_tx_stopped(port)) {
         tcc_serial_stop_tx(port);
         goto out;
     }

    #ifdef TX_RX_DATA_DEBUG
    if(port->line == 1)
    {
        printk("\n");
    }
    #endif

     down_interruptible(&(tcc_serial_ports[port->line].sem));
     while(!(uart_circ_empty(xmit))) 
     {               
        update_fifo_size(port);
        if (tcc_serial_ports[port->line].fifosize > 0) 
        {
#ifdef CONFIG_SERIAL_TCC_DMA_TX
            if(port->line==DMA_PORT)
            {
                ourport = &tcc_serial_ports[port->line];

                #ifdef DMA_AND_NO_SLEEP_USE
                while (!(rd_regl(port, OFFSET_LSR) & THRE))
                    barrier();                    
                #endif             

                 if(tcc_serial_ports[DMA_PORT].fifosize > 0)
                 {
                     wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) & ~Hw0);
                     memcpy(tcc_serial_ports[DMA_PORT].dma_tx_buffer.addr, (xmit->buf+xmit->tail),tcc_serial_ports[DMA_PORT].fifosize );

                     //DMA Setting
                     tca_dma_setconfig(DMA_TX_CH_NUM,
                                       (void *)tcc_serial_ports[DMA_PORT].dma_tx_buffer.dma_addr, 	
                                       0x1, /* src Param */
                                       portaddr(port, 0x0), 
                                       0x0, /* dest Param */
                                       HwCHCTRL_SYNC_EN        |
                                       //HwCHCTRL_TYPE_SL        |      //Edge
                                       HwCHCTRL_BSIZE_1        |
                                       HwCHCTRL_WSIZE_8        |
                                       HwCHCTRL_IEN_ON         |
                                       HwCHCTRL_FLAG           ,
                                       tcc_serial_ports[DMA_PORT].fifosize	,
                                       DMA_PORT, 
                                       DMA_TX_MODE, /* mode */
                                       (unsigned long *)pDMA);
 
                     wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) |Hw0);

                     DMA_STATE = SERIAL_DMA_START;

                     #ifdef DMA_AND_NO_SLEEP_USE            
                     if(tcc_serial_ports[DMA_PORT].fifosize>=8)
                        udelay(500);
                     #else
                     interruptible_sleep_on_timeout(&(tcc_serial_ports[port->line].wait_dma_q), TIMEOUT);
                     #endif
                     
                     xmit->tail = (xmit->tail + tcc_serial_ports[DMA_PORT].fifosize) & (UART_XMIT_SIZE - 1);                     
                     port->icount.tx+= tcc_serial_ports[port->line].fifosize;                     
                     tcc_serial_ports[port->line].fifosize = 0;
                 }

            }
            else
            {            
                tcc_serial_uart_putchar(port, xmit->buf[xmit->tail]);
                xmit->tail = (xmit->tail + 1) & (UART_XMIT_SIZE - 1);
                port->icount.tx++;
                tcc_serial_ports[port->line].fifosize--;
            }
#else
            #ifdef TX_RX_DATA_DEBUG
            if(port->line == 1)
            {
                printk("[T 0x%x,%d,%d]", xmit->buf[xmit->tail], xmit->head, xmit->tail);
            }
            #endif
            tcc_serial_uart_putchar(port, xmit->buf[xmit->tail]);            
            xmit->tail = (xmit->tail + 1) & (UART_XMIT_SIZE - 1);
            port->icount.tx++;
            tcc_serial_ports[port->line].fifosize--;
#endif
        }// if (tcc_serial_ports[port->line].fifosize > 0) 
    }// while(!(uart_circ_empty(xmit)))     
    
    if (uart_circ_chars_pending(xmit) < WAKEUP_CHARS)
        uart_write_wakeup(port);

out:
    up(&(tcc_serial_ports[port->line].sem));
	local_irq_restore(flags);
}


static void tcc_serial_stop_rx(struct uart_port *port)
{
	dbg("%s\n", __func__);
	printk("[#### BT ####] tcc_serial_stop_rx port[%d]\n", port->line);
    if (rx_enabled(port)) {
        disable_irq(port->irq);
#ifdef CONFIG_SERIAL_TCC_DMA_TX
       // disable_irq(DMA_TX_INT);
#endif
        rx_enabled(port) = 0;
    }

}

#ifdef CONFIG_SERIAL_LEO_DMA_UART0
static void tcc_serial_stop_rxdma(struct uart_port *port)
{
	struct tcc_uart_port *ourport = &tcc_serial_ports[port->line];
	volatile PGDMACTRL    pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	if (ourport->uart_dma.rx_dma_state) {
		del_timer(&ourport->uart_dma.rx_timer);

		/* Stop DMA channel for RX */
		tca_dma_clrien(ourport->uart_dma.rx_dma_channel, (unsigned long *)pDMA);
		tca_serial_dmaclrinterrupt(ourport->uart_dma.rx_dma_channel, (unsigned long *)pDMA);
		ourport->uart_dma.rx_dma_state = 0x0;
	}
}

static void tcc_serial_stop_rx_dma(struct uart_port *port)
{
	struct tcc_uart_port *ourport = &tcc_serial_ports[port->line];

	tcc_serial_stop_rxdma(port);
	port->read_status_mask &= ~UART_LSR_DR; /* Set Read status to not data ready */
	wr_regl(port, OFFSET_IER, (rd_regl(port, OFFSET_IER) & ~Hw2)); /* Disable Rx Line Interrupt */
}

static void tcc_serial_start_rx_dma(struct uart_port *port)
{
	struct tcc_uart_port    *ourport = &tcc_serial_ports[port->line];
	struct circ_buf         *xmit    = &port->info->xmit;
	volatile PGDMACTRL       pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	wr_regl(port, OFFSET_UCR, (rd_regl(port, OFFSET_UCR) & ~Hw1));

	tca_dma_setconfig(ourport->uart_dma.rx_dma_channel,
						portaddr(port, 0x0),
						0x0, /* src Param */
						ourport->uart_dma.rx_buf_dma_phys,
						0x1, /* dest Param */
						HwCHCTRL_SYNC_EN | HwCHCTRL_BSIZE_1 | HwCHCTRL_WSIZE_8 | HwCHCTRL_IEN_ON | HwCHCTRL_FLAG,
						ourport->uart_dma.rx_buf_size,
						port->line,
						DMA_RX_MODE, /* mode */
						(unsigned long *)pDMA);

	ourport->uart_dma.prev_rx_dma_pos = ourport->uart_dma.rx_buf_dma_phys;

	/* Enable DMA operations */
	wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) |Hw1);

	mod_timer(&ourport->uart_dma.rx_timer, jiffies +
					usecs_to_jiffies(ourport->uart_dma.rx_timeout));
	ourport->uart_dma.rx_dma_state = 1;

}

static void tcc_serial_rx_timeout(unsigned long uart_no)
{
	struct tcc_uart_port    *ourport = &tcc_serial_ports[uart_no];
	volatile PGDMACTRL	 pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
	unsigned int curr_dma_pos;

	/* Record the current destination address of DMA */
	curr_dma_pos = tca_dma_dmacurrentaddress(ourport->uart_dma.rx_dma_channel, (unsigned long *)pDMA);

	if ((curr_dma_pos == ourport->uart_dma.prev_rx_dma_pos) ||
			(curr_dma_pos == (ourport->uart_dma.rx_buf_dma_phys & 0xF0000000) )) {
		if (jiffies_to_msecs(jiffies - isr8250_activity) < 10000) {
			mod_timer(&ourport->uart_dma.rx_timer, jiffies +
				usecs_to_jiffies(ourport->uart_dma.rx_timeout));
		} else {
			del_timer(&ourport->uart_dma.rx_timer);
			tcc_serial_stop_rx_dma(&ourport->port);
			wr_regl(&ourport->port, OFFSET_IER, (rd_regl(&ourport->port, OFFSET_IER) | Hw0));
		}
		return;
	} if ( ourport->uart_dma.rx_buf_size + ourport->uart_dma.rx_buf_dma_phys == curr_dma_pos ) {
		/* Since the DMA operation reached the end of memory,
		 * we do nothing but restart timer. The data will be handled by irq handler.
		 */
		mod_timer(&ourport->uart_dma.rx_timer, jiffies +
			usecs_to_jiffies(ourport->uart_dma.rx_timeout));
		return;
	} else {
		unsigned int curr_transmitted_size = curr_dma_pos - ourport->uart_dma.prev_rx_dma_pos;
		ourport->port.icount.rx += curr_transmitted_size;
		tty_insert_flip_string(ourport->port.info->port.tty,
				ourport->uart_dma.rx_buf +
					(ourport->uart_dma.prev_rx_dma_pos -
						ourport->uart_dma.rx_buf_dma_phys),
				curr_transmitted_size);
		tty_flip_buffer_push(ourport->port.info->port.tty);
		ourport->uart_dma.prev_rx_dma_pos = curr_dma_pos;
		mod_timer(&ourport->uart_dma.rx_timer,
				jiffies + usecs_to_jiffies(ourport->uart_dma.rx_timeout));
                isr8250_activity = jiffies;
        }
}

static void transmit_chars(struct uart_port *port)
{
        struct circ_buf *xmit = &port->info->xmit;
        int count;

        if (port->x_char) {
                wr_regl(port, OFFSET_THR, port->x_char);
                port->icount.tx++;
                port->x_char = 0;
                return;
        }
        if (uart_circ_empty(xmit) || uart_tx_stopped(port)) {
                tcc_serial_stop_tx_dma(port);
                return;
        }

        count = port->fifosize / 4;

        do {
                wr_regl(port, OFFSET_THR, xmit->buf[xmit->tail]);
                xmit->tail = (xmit->tail + 1) & (UART_XMIT_SIZE - 1);
                port->icount.tx++;
                if (uart_circ_empty(xmit))
                        break;
        } while (--count > 0);

        if (uart_circ_chars_pending(xmit) < WAKEUP_CHARS)
                uart_write_wakeup(port);

        if (uart_circ_empty(xmit))
                tcc_serial_stop_tx_dma(port);
}

static irqreturn_t tcc_serial_interrupt_rx_dma(int irq, void *id)
{
	struct uart_port	*port	 = id;
	struct tcc_uart_port    *ourport = &tcc_serial_ports[port->line];
	unsigned int 		 size	 = ourport->uart_dma.rx_buf_size
						+ ourport->uart_dma.rx_buf_dma_phys
							- ourport->uart_dma.prev_rx_dma_pos;

	/* All we want to do is return the last part of buffed memory to tty and reset DMA operation */

	/* Stop DMA */
	tcc_serial_stop_rxdma(port);

	/* Return the buffed memory back to tty */
	ourport->port.icount.rx += size;
	tty_insert_flip_string(ourport->port.info->port.tty,
				ourport->uart_dma.rx_buf +
					(ourport->uart_dma.prev_rx_dma_pos -
						ourport->uart_dma.rx_buf_dma_phys),
				size);
	tty_flip_buffer_push(ourport->port.info->port.tty);

	/* Restart DMA */
	tcc_serial_start_rx_dma(port);

	return IRQ_HANDLED;
}
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_TX
static void tcc_serial_start_tx_dma(struct uart_port *port)
{
	struct tcc_uart_port	*ourport = &tcc_serial_ports[port->line];
	struct circ_buf		*xmit	 = &port->info->xmit;
	volatile PGDMACTRL	 pDMA;

	if ( port->line == CONSOLE_PORT)
		pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_UART0_TX_BASE);
	else if ( port->line == DMA_PORT )
		pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	unsigned int start = ourport->uart_dma.tx_buf_dma_phys + (xmit->tail & (UART_XMIT_SIZE - 1));

	if (uart_circ_empty(xmit) || ourport->uart_dma.tx_dma_state)
		return;

	spin_lock(&(ourport->uart_dma.tx_lock));
	ourport->uart_dma.tx_dma_state = 1;
	spin_unlock(&(ourport->uart_dma.tx_lock));

	ourport->uart_dma.tx_buf_size = uart_circ_chars_pending(xmit);

	if (start + ourport->uart_dma.tx_buf_size >= ourport->uart_dma.tx_buf_dma_phys + UART_XMIT_SIZE)
		ourport->uart_dma.tx_buf_size = (ourport->uart_dma.tx_buf_dma_phys + UART_XMIT_SIZE) - start;

	/* Config DMA channel for TX */
	tca_dma_setconfig( ourport->uart_dma.tx_dma_channel,
			   (void *)start,
			   0x1, /* src Param */
			   portaddr(port, 0x0),
			   0x0, /* dest Param */
			   HwCHCTRL_SYNC_EN | HwCHCTRL_BSIZE_1 | HwCHCTRL_WSIZE_8 | HwCHCTRL_IEN_ON | HwCHCTRL_FLAG,
			   ourport->uart_dma.tx_buf_size,
			   port->line,
			   DMA_TX_MODE, /* mode */
			   (unsigned long *)pDMA);

	/* Enable DMA operations */
	wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) |Hw0);

}

static void tcc_serial_stop_tx_dma(struct uart_port *port)
{
	struct tcc_uart_port    *ourport = &tcc_serial_ports[port->line];
	volatile PGDMACTRL       pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	if ( port->line == CONSOLE_PORT)
		pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_UART0_TX_BASE);
	else if ( port->line == DMA_PORT )
		pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	/* Stop DMA channel for TX */
	tca_dma_clrien(ourport->uart_dma.tx_dma_channel, (unsigned long *)pDMA);
        tca_serial_dmaclrinterrupt(ourport->uart_dma.tx_dma_channel, (unsigned long *)pDMA);

	if ( rd_regl(port, OFFSET_IER) & UART_IER_THRI) {
		wr_regl(port, OFFSET_IER, rd_regl(port, OFFSET_IER) & ~UART_IER_THRI);
        }
}

static void tcc_serial_continue_tx_dma(struct tcc_uart_port *ourport)
{
	struct circ_buf		*xmit	 = &ourport->port.info->xmit;
	volatile PGDMACTRL	 pDMA;

	if ( ourport->port.line == CONSOLE_PORT)
                pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_UART0_TX_BASE);
        else if ( ourport->port.line == DMA_PORT )
                pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

	int start = ourport->uart_dma.tx_buf_dma_phys + (xmit->tail & (UART_XMIT_SIZE - 1));
        if (uart_circ_empty(xmit))
                return;

        ourport->uart_dma.tx_buf_size = uart_circ_chars_pending(xmit);
	if (start + ourport->uart_dma.tx_buf_size >= ourport->uart_dma.tx_buf_dma_phys + UART_XMIT_SIZE)
		ourport->uart_dma.tx_buf_size = (ourport->uart_dma.tx_buf_dma_phys + UART_XMIT_SIZE) - start;

	/* Config DMA channel for TX */
        tca_dma_setconfig( ourport->uart_dma.tx_dma_channel,
                           (void *)start,
                           0x1, /* src Param */
                           portaddr(&ourport->port, 0x0),
                           0x0, /* dest Param */
                           HwCHCTRL_SYNC_EN | HwCHCTRL_BSIZE_1 | HwCHCTRL_WSIZE_8 | HwCHCTRL_IEN_ON | HwCHCTRL_FLAG,
                           ourport->uart_dma.tx_buf_size,
                           ourport->port.line,
                           DMA_TX_MODE, /* mode */
                           (unsigned long *)pDMA);

	/* Enable DMA operations */
        wr_regl(&ourport->port, OFFSET_UCR, rd_regl(&ourport->port, OFFSET_UCR) |Hw0);
}

static irqreturn_t tcc_serial_interrupt_tx_dma(int irq, void *id)
{
	struct uart_port	*port	 = id;
	struct tcc_uart_port	*ourport = &tcc_serial_ports[port->line];
	struct circ_buf 	*xmit 	 = &ourport->port.info->xmit;
	volatile PGDMACTRL 	 pDMA;

	if ( port->line == CONSOLE_PORT)
                pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_UART0_TX_BASE);
        else if ( port->line == DMA_PORT )
                pDMA    = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

        xmit->tail = (xmit->tail + ourport->uart_dma.tx_buf_size) & (UART_XMIT_SIZE - 1);
        ourport->port.icount.tx += ourport->uart_dma.tx_buf_size;

        if (uart_circ_chars_pending(xmit) < WAKEUP_CHARS)
                uart_write_wakeup(&ourport->port);

        if (uart_circ_empty(xmit))
	{
		/* All data is send */

                spin_lock(&(ourport->uart_dma.tx_lock));
		/* Stop TX */
                tcc_serial_stop_tx_dma(port);
                ourport->uart_dma.tx_dma_state = 0;
                spin_unlock(&(ourport->uart_dma.tx_lock));
        } else {
		/* Sending data is not finished */

		/* Stop DMA operation first */
		tca_dma_clrien(ourport->uart_dma.tx_dma_channel, (unsigned long *)pDMA);
		tca_serial_dmaclrinterrupt(ourport->uart_dma.tx_dma_channel, (unsigned long *)pDMA);

		/* Reconfigure DMA channel and continue operation for unfinished data */
                tcc_serial_continue_tx_dma(ourport);
        }
        return IRQ_HANDLED;
}
#endif

static void tcc_serial_enable_ms(struct uart_port *port)
{
	dbg("%s\n", __func__);
}

static inline struct tcc_uart_info *tcc_port_to_info(struct uart_port *port)
{
	return to_ourport(port)->info;
}

#ifdef CONFIG_SERIAL_TCC_DMA_TX
static irqreturn_t tcc_serial_interrupt_dma(int irq, void *id)
{
	struct uart_port *port = id;
    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);

    DMA_STATE = SERIAL_DMA_SENDING;
    spin_lock(&port->lock);

    if (port->line == DMA_PORT)
    {    
        /* XXX */
        //tca_dma_clrien(DMA_TX_CH_NUM, (unsigned long *)pDMA);
        //tca_serial_dmaclrinterrupt(DMA_TX_CH_NUM, (unsigned long *)pDMA);     
        #ifndef DMA_AND_NO_SLEEP_USE
        wake_up_interruptible(&(tcc_serial_ports[port->line].wait_dma_q));        
        #endif
        
        tca_dma_clrien(DMA_TX_CH_NUM, (unsigned long *)pDMA);
        tca_serial_dmaclrinterrupt(DMA_TX_CH_NUM, (unsigned long *)pDMA);
    }
    
    spin_unlock(&port->lock);
    DMA_STATE = SERIAL_DMA_IDLE;
    
	return IRQ_HANDLED;
}
#endif


static irqreturn_t tcc_serial_interrupt(int irq, void *id)
{
	unsigned int ch = 0;
	struct uart_port *port = id;
	unsigned uerstat, flag;
	struct tty_struct *tty = port->info->port.tty;
	int rx_flag = 0;
	unsigned int iir_data = 0;
	unsigned int t_ier;

	uerstat = 0;

	spin_lock(port->lock);

	iir_data = rd_regl(port, OFFSET_IIR);
	iir_data = (iir_data & 0x0E) >> 1;

	if (iir_data & 0x02 || iir_data & 0x06)
	{
		#ifdef CONFIG_SERIAL_LEO_DMA_UART0
		if (port->line == CONSOLE_PORT) {
			tcc_serial_start_rx_dma(port);
		} else
		#endif
		{
			ch = rd_regb(port, OFFSET_RBR);
			rx_flag = 1;
		}

	} else if (iir_data & 0x01) {

		t_ier = rd_regl(port, OFFSET_IER);
		wr_regl(port, OFFSET_IER, (t_ier & ~Hw1));
		#ifdef UART_AND_SLEEP_USE
		wake_up(&(tcc_serial_ports[port->line].wait_q));
		#endif
	}

	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	if(port->line != DMA_PORT) {
	#endif
		#ifdef CONFIG_SERIAL_LEO_DMA_UART0
		if (port->line != CONSOLE_PORT)
		{
		#endif
			if (rx_flag) {
				flag = TTY_NORMAL;
				port->icount.rx++;

				if (uerstat & UART_LSR_BI) {
					dbg("break!\n");
					port->icount.brk++;
					goto out;
				}

				if (uerstat & UART_LSR_FE)
					port->icount.frame++;

				if (uerstat & UART_LSR_OE)
					port->icount.overrun++;

				uerstat &= port->read_status_mask;

				if (uerstat & UART_LSR_BI)
					flag = TTY_BREAK;
				else if (uerstat & UART_LSR_PE)
					flag = TTY_PARITY;
				else if (uerstat & ( UART_LSR_FE | UART_LSR_OE))
					flag = TTY_FRAME;

				#ifdef TX_RX_DATA_DEBUG
				if (port->line == 1)
					printk("[R 0x%x,%d,%d]", ch, port->info->xmit.head, port->info->xmit.tail);
				#endif

				if (uart_handle_sysrq_char(port, ch))
					goto out;

				/* put the received char into UART buffer */
				uart_insert_char(port, uerstat, UART_LSR_OE, ch, flag);
				tty_flip_buffer_push(tty);
			}
		#ifdef CONFIG_SERIAL_LEO_DMA_UART0
		}
		if ( port->line == CONSOLE_PORT ) {
			if (( rd_regl(port, OFFSET_LSR) & UART_LSR_THRE) && (iir_data & 0x1))
				transmit_chars(port);
			isr8250_activity = jiffies;
		}
		#endif
	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	}
	#endif

out:
	spin_unlock(port->lock);
	return IRQ_HANDLED;
}

static unsigned int tcc_serial_tx_empty(struct uart_port *port)
{
	unsigned short lsr;

	lsr = rd_regl(port, OFFSET_LSR);
	if (lsr & TEMT)
		return TIOCSER_TEMT;
	else
		return 0;

}

static unsigned int tcc_serial_get_mctrl(struct uart_port *port)
{
	dbg("%s\n", __func__);
    return TIOCM_CTS | TIOCM_DSR | TIOCM_CAR;
}

static void tcc_serial_set_mctrl(struct uart_port *port, unsigned int mctrl)
{
	dbg("%s\n", __func__);
	/* todo - possibly remove AFC and do manual CTS */
}

static void tcc_serial_break_ctl(struct uart_port *port, int break_state)
{
	dbg("%s\n", __func__);
}

static void tcc_serial_shutdown(struct uart_port *port)
{

	printk("[#### BT ####] tcc_serial_shutdown port[%d]\n", port->line);

	#if defined(CONFIG_CPU_FREQ_TCC92X)
	if (port->line == 1)
		tcc_cpufreq_set_limit_table(&gtBtClockLimitTable, TCC_FREQ_LIMIT_BT, 0);
	#endif

	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	if (port->line == DMA_PORT) {
		timer_state = 0;
		mdelay(1);
		del_timer_sync(timer);
		kfree(timer);
	}
	#endif

	#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	/* Disable settings for UART-0 */
	if ( port->line == CONSOLE_PORT ) {
		wr_regl(port, OFFSET_FCR, rd_regl(port, OFFSET_MCR) & (~(Hw5|Hw1)) );	/* Disable RTS/CTS	*/
		wr_regl(port, OFFSET_LCR, rd_regl(port, OFFSET_LCR) & ~UART_LCR_SBC );	/* Disable Break	*/

		/* Clear FIFOs */
		wr_regl(port, OFFSET_FCR, UART_FCR_ENABLE_FIFO);
		wr_regl(port, OFFSET_FCR, UART_FCR_ENABLE_FIFO | UART_FCR_CLEAR_RCVR | UART_FCR_CLEAR_XMIT );
		wr_regl(port, OFFSET_FCR, 0);
		wr_regl(port, OFFSET_SCR, 0);

		rd_regl(port, OFFSET_RBR); /* Clear Data */
	}
	#endif

	wr_regl(port, OFFSET_IER, 0x0);
	free_irq(port->irq, port);

	#ifdef CONFIG_SERIAL_LEO_DMA_TX
	/* Release TX DMA related memory and settings for UART-0 and UART-1 */
	if (port->line == DMA_PORT)
	{
		if (tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced) {

			dma_free_coherent(port->dev,
					UART_XMIT_SIZE,
					port->info->xmit.buf,
					tcc_serial_ports[port->line].uart_dma.tx_buf_dma_phys);
			port->info->xmit.buf = NULL;
			tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced = 0;
		}
		free_irq(DMA_TX_INT, port);

	} else if ( port->line == CONSOLE_PORT ) {

		if (tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced) {

			dma_free_coherent(port->dev,
					UART_XMIT_SIZE,
					port->info->xmit.buf,
					tcc_serial_ports[port->line].uart_dma.tx_buf_dma_phys);
			port->info->xmit.buf = NULL;
			tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced = 0;
		}
		free_irq(DMA_TX_INT_UART0, port);
	}
	#endif

	#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	/* Release RX DMA related memory and settings for UART-0 */
	if (port->line == CONSOLE_PORT) {

		tcc_serial_stop_rx_dma(port);
		dma_free_coherent(port->dev,
				tcc_serial_ports[port->line].uart_dma.rx_buf_size,
				tcc_serial_ports[port->line].uart_dma.rx_buf,
				tcc_serial_ports[port->line].uart_dma.rx_buf_dma_phys);
		tcc_serial_ports[port->line].uart_dma.rx_buf = NULL;
		free_irq(DMA_RX_INT_UART0, port);
	}
	#endif

	#ifdef CONFIG_SERIAL_TCC_DMA_TX
	if(port->line == DMA_PORT)
		free_irq(DMA_TX_INT, port);
	#endif
	port_used(port) = 0;	// for suspend/resume
}

/* While application opening the console device, this function will invoked.
 * This function will initialize the interrupt handling.
 */
static int tcc_serial_startup(struct uart_port *port)
{
	int retval=0;
	unsigned int lcr;
	
	volatile PPIC tPIC	= (volatile PPIC)tcc_p2v(HwPIC_BASE);
	volatile PGPIO pGPIO	= (volatile PGPIO)tcc_p2v(HwGPIO_BASE);
	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	volatile PGDMACTRL pDMA	= (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
	#endif

	volatile PUARTPORTMUX pUARTPortMux = (volatile PUARTPORTMUX)tcc_p2v(HwUARTPORTMUX_BASE);
	// FIXME!  //MCC
	#if defined(CONFIG_MACH_TCC9200S)
	pUARTPortMux->CHSEL = 0x00013245;
	#else
	pUARTPortMux->CHSEL = 0x00543210;	// TCC9200
	#endif

	printk("[#### BT ####] tcc_serial_startup port[%d]\n", port->line);

	#if defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_TCC9200) \
		|| defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
	if (port->line == UART1)
	{
		#if !defined(CONFIG_MACH_LEO)
		tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, BT, OUTPUT, HIGH, SET_DIRECTION|SET_VALUE);
		dbg("tcc_uart: BT power %s\n",
				(tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, 0, OUTPUT, 0, GET_VALUE)&BT)?"ON":"OFF");
		pGPIO->GPBFN3 &= 0xFFFFFF0F;
		pGPIO->GPBEN |= Hw25;
		pGPIO->GPBDAT |= Hw25;
		#endif

	}
	#endif

	tx_enabled(port) = 1;
	rx_enabled(port) = 1;
	port_used(port) = 1;	// for suspend/resume

/* GPIO and Clock settings */
	if(port->line == 0) {

		tca_ckc_setiobus(port->line + RB_UARTCONTROLLER0 , 1);
		tca_ckc_setperi(port->line + PERI_UART0,ENABLE,480000,PCDIRECTPLL1);

	} else if(port->line == 1) {

		#if defined(CONFIG_CPU_FREQ_TCC92X)
		tcc_cpufreq_set_limit_table(&gtBtClockLimitTable, TCC_FREQ_LIMIT_BT, 1);
		#endif

		#if defined(CONFIG_MACH_TCC9200S)
		//GPIO setting GPIOD13~16
		pGPIO->GPDFN1   |= (Hw28|Hw24|Hw20);
		pGPIO->GPDFN2   |= (Hw0);
		//msleep(100);
		pGPIO->GPDCD0 &= ~(Hw26|Hw27|Hw28|Hw29|Hw30|Hw31);
		pGPIO->GPDCD0 |= (Hw27);
		pGPIO->GPDCD1 &= ~(Hw0|Hw1);
		pGPIO->GPDCD1 |= Hw1;
		#else	//TCC9200, TCC9201, TCC8900
		pGPIO->GPEEN    |= (Hw4|Hw5);
		BITCLR(pGPIO->GPEFN0, Hw23-Hw16);
		pGPIO->GPEFN0  |= (Hw16|Hw20); // UTXD1, URXD1, 
		//msleep(100);
		pGPIO->GPECD0 &= ~(Hw11|Hw10);
		pGPIO->GPECD0 |= (Hw11);
		#endif

	} else if ( port->line == 5 ) {

		#if defined(CONFIG_MACH_TCC8900) || defined(CONFIG_MACH_TCC9200) \
			|| defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
		BITCLR(pGPIO->GPDFN2, Hw12-Hw4);
		BITSET(pGPIO->GPDFN2, Hw8 | Hw4);
		#endif
		tca_ckc_setiobus(RB_UARTCONTROLLER5 , 1);
		tca_ckc_setperi(PERI_UART5,ENABLE,147456,PCDIRECTPLL1);  // GPS:9600
	}
	#if defined(CONFIG_MACH_LEO)
	if ( port->line == 4 )
	{
		BITCLR(pGPIO->GPDFN1, Hw28-Hw20);
		BITSET(pGPIO->GPDFN1, Hw20 | Hw24);
		tca_ckc_setiobus(RB_UARTCONTROLLER4 , 1);
		tca_ckc_setperi(PERI_UART4,ENABLE,147456,PCDIRECTPLL1);
	}
	#endif

/* UART controller register setting */
#if 0
	#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	if ( port->line == CONSOLE_PORT ) {
		/* For UART-0 only */
		/* Disable UART */
		wr_regl(port, OFFSET_LCR, UART_LCR_DLAB);
		wr_regl(port, OFFSET_DLL, 0); /* Clear DLL and DLM to stop the baud clock */
		wr_regl(port, OFFSET_DLM, 0); /* Clear DLL and DLM to stop the baud clock */
		wr_regl(port, OFFSET_LCR, 0);
		/* Clear FIFOs */
		wr_regl(port, OFFSET_FCR, UART_FCR_ENABLE_FIFO);
		wr_regl(port, OFFSET_FCR, UART_FCR_ENABLE_FIFO | UART_FCR_CLEAR_RCVR | UART_FCR_CLEAR_XMIT );
		wr_regl(port, OFFSET_FCR, 0);
		wr_regl(port, OFFSET_SCR, 0);
		/* Clear Interrupt registers */
		rd_regl(port, OFFSET_LSR);
		rd_regl(port, OFFSET_RBR);
		rd_regl(port, OFFSET_IIR);
		rd_regl(port, OFFSET_MSR);
		/* Some initialization */
		wr_regl(port, OFFSET_LCR, UART_LCR_WLEN8);
	} else
	#endif
#endif
	{
		/* For generic UART ports */
		wr_regl(port, OFFSET_IER, 0x0);
		lcr = rd_regl(port, OFFSET_LCR);
		wr_regl(port, OFFSET_LCR, (lcr | Hw7));
		wr_regl(port, OFFSET_FCR, 0x07);
		tcc_serial_ports[port->line].fifosize = FIFOSIZE;
		tcc_serial_ports[port->line].reg.bFCR = 0x07; // for resume restore
		wr_regl(port, OFFSET_LCR, (lcr & (~Hw7)));
		rd_regl(port, OFFSET_IIR);
	}

/* Generic interrupt setting */
	retval = request_irq(port->irq, tcc_serial_interrupt, IRQF_SHARED, tcc_serial_ports[port->line].name , port);
	dbg("request serial irq:%d,retval:%d\n", port->irq, retval);

/* Particular setting for each UART controller */
	/* UART-0, UART-1: Set DMA mode for TX */
	#ifdef CONFIG_SERIAL_LEO_DMA_TX
	if (port->line == DMA_PORT) {

		if (!tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced) {
			free_page((unsigned long)port->info->xmit.buf);
			port->info->xmit.buf = NULL;
			port->info->xmit.buf = dma_alloc_coherent(NULL,
						UART_XMIT_SIZE,
						(dma_addr_t *)&(tcc_serial_ports[port->line].uart_dma.tx_buf_dma_phys),
						0);
			tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced = 1;
		}
		/* DMA TX interrupt setting */
		retval = request_irq(DMA_TX_INT, tcc_serial_interrupt_tx_dma, IRQF_SHARED, "uart1_dma" , port);
		dbg("request serial dma irq:%d,retval:%d\n", DMA_TX_INT, retval);

	} else if ( port->line == CONSOLE_PORT ) {

		if (!tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced) {

			free_page((unsigned long)port->info->xmit.buf);
			port->info->xmit.buf = NULL;
			port->info->xmit.buf = dma_alloc_coherent(NULL,
						UART_XMIT_SIZE,
						(dma_addr_t *)&(tcc_serial_ports[port->line].uart_dma.tx_buf_dma_phys),
						0);
			tcc_serial_ports[port->line].uart_dma.is_buf_dma_alloced = 1;
		}
		/* DMA TX interrupt setting */
		retval = request_irq(DMA_TX_INT_UART0, tcc_serial_interrupt_tx_dma, IRQF_SHARED, "uart0_txdma" , port);
		dbg("request serial dma irq:%d,retval:%d\n", DMA_TX_INT_UART0, retval);
	}
	#endif

	#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	/* UART-0: Set DMA mode for RX */
	if ( port->line == CONSOLE_PORT) {

		init_timer(&(tcc_serial_ports[port->line].uart_dma.rx_timer));
		tcc_serial_ports[port->line].uart_dma.rx_timer.function = tcc_serial_rx_timeout;
		tcc_serial_ports[port->line].uart_dma.rx_timer.data = port->line;
		/* Currently the buffer size is 32KB. Can increase it later*/
		tcc_serial_ports[port->line].uart_dma.rx_buf = dma_alloc_coherent(NULL,
						tcc_serial_ports[port->line].uart_dma.rx_buf_size,
						(dma_addr_t *)&(tcc_serial_ports[port->line].uart_dma.rx_buf_dma_phys), 0);
		/* DMA RX interrupt setting */
		retval = request_irq(DMA_RX_INT_UART0, tcc_serial_interrupt_rx_dma, IRQF_SHARED, "uart0_rxdma" , port);
		dbg("request serial dma irq:%d,retval:%d\n", DMA_RX_INT_UART0, retval);
		tcc_serial_start_rx_dma(port);
	}
	#endif

	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	/* UART-1: Set DMA mode for RX */
	if (port->line == DMA_PORT) {

		int cur_addr = tca_dma_dmacurrentaddress(DMA_CH_NUM_RX, (unsigned long *)pDMA);
		printk("rx_dma_tail : %x\n",rx_dma_tail);

		wr_regl(port, OFFSET_MCR, rd_regl(port, OFFSET_MCR) | Hw5);
		wr_regl(port, OFFSET_MCR, rd_regl(port, OFFSET_MCR) | Hw1);
		wr_regl(port, OFFSET_AFT, 0x00000021);

		// Disable DMA operations for RX of UART-1
		wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) & ~Hw1);

		// Set Source Address & Source Parameter (mask + increment)
		tca_dma_setconfig(DMA_CH_NUM_RX,
				portaddr(port, 0x0),
				0x0,			/* src Param */
				dma_rx_buffer_physical,
				0x1,			/* dest Param */
				HwCHCTRL_SYNC_EN | HwCHCTRL_BSIZE_1 | HwCHCTRL_WSIZE_8 | HwCHCTRL_REP_EN | HwCHCTRL_FLAG,
				DMA_RX_BUF_SIZE,
				DMA_PORT,
				DMA_RX_MODE,		/* mode */
				(unsigned long *)pDMA);
		// Enable DMA operation for RX of UART-1
		wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) |Hw1);

		start_value = cur_addr;

		if (cur_addr != 0x20000000)
			rx_dma_tail = cur_addr;
		else
			rx_dma_tail = (int) dma_rx_buffer_physical;

		timer_state=1;
		kerneltimer_init(port);
	}
	#endif

	#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	if ( port->line != CONSOLE_PORT )
	#endif
		wr_regl(port, OFFSET_IER, ERXI | ETXI); /* Enable interrupt for TX, RX */

	#ifdef CONFIG_SERIAL_TCC_DMA_RX
	if (port->line == DMA_PORT) {
		printk("line %d IER tx Only\n", port->line);
		wr_regl(port, OFFSET_IER, ETXI);
	}
	#endif

	tPIC->INTMSK1   |= Hw15;

	return retval;
}

/* power power management control */

static void tcc_serial_pm(struct uart_port *port, unsigned int level, unsigned int old)
{
}


static inline int tcc_serial_setsource(struct uart_port *port, struct tcc_uart_clksrc *c)
{
	return 0;
}

static void tcc_serial_set_termios(struct uart_port *port,
				       struct ktermios *termios,
				       struct ktermios *old)
{
	unsigned long	flags;
	unsigned int	baud;
	unsigned int	quot;
	unsigned int	ulcon;
	unsigned int	umcon;
	unsigned int 	lsr;
	int uart_clk = 0;

	printk("tcc_serial_set_termios port[%d]\n", port->line);

	/*
	 * We don't support modem control lines.
	 */
	termios->c_cflag &= ~(HUPCL | CMSPAR);
	termios->c_cflag |= CLOCAL;

	/*
	 * Ask the core to calculate the divisor for us.
	 */
	baud = uart_get_baud_rate(port, termios, old, 0, 3500000);

	/* Special case of UART-1 for BT */
	if (port->line == 1) {
		if (baud == 3000000) {
			tca_ckc_setiobus(RB_UARTCONTROLLER1 , 1);
			tca_ckc_setperi(PERI_UART1,ENABLE,480000,PCDIRECTPLL1);  // Console:115.2K BT:3M
		} else {
			tca_ckc_setiobus(RB_UARTCONTROLLER1 , 1);
			tca_ckc_setperi(PERI_UART1,ENABLE,147456,PCDIRECTPLL1);  // Console:115.2K BT:921.6K
		}
	}
	uart_clk = (unsigned int)tca_ckc_getperi(port->line + PERI_UART0);
	quot = (uart_clk*100)/(16*baud); 

	/*
	 * set byte size
	 */
	switch (termios->c_cflag & CSIZE) {
		case CS5: dbg("config: 5bits/char\n");
			ulcon = 0;
			break;
		case CS6: dbg("config: 6bits/char\n");
			ulcon = 1;
			break;
		case CS7: dbg("config: 7bits/char\n");
			ulcon = 2;
			break;
		case CS8:
		default: dbg("config: 8bits/char\n");
			ulcon = 3;
			break;
	}

	/* preserve original lcon IR settings */
	if (termios->c_cflag & CSTOPB)
		ulcon |= (1<<2); /* HwUART_LCR_STB_ONE */

	umcon = (termios->c_cflag & CRTSCTS) ? (Hw5|Hw1) : 0; /* HwUART_MCR_RTS_ON */

	if (termios->c_cflag & PARENB) {
		if (termios->c_cflag & PARODD)
			ulcon |= ((0<<4)|(1<<3));
		else
			ulcon |= ((1<<4)|(1<<3));
	} else {
		ulcon |= (0<<3);
	}

	spin_lock_irqsave(&port->lock, flags);

	do {
		lsr = rd_regl(port, OFFSET_LSR);
	} while (!(lsr & TEMT));

	dbg("setting ulcon to uclk[%d] %08x, brddiv to %d [%d]\n", uart_clk, ulcon, quot, baud);

	wr_regl(port, OFFSET_MCR, umcon);
	wr_regl(port, OFFSET_LCR, (ulcon | (1<<7)));
	if (quot > 0xFF) {
		wr_regl(port, OFFSET_DLL, 0x00FF);
		wr_regl(port, OFFSET_DLM, quot >> 8);
	} else if (quot > 0) {
		wr_regl(port, OFFSET_DLL, quot);
		wr_regl(port, OFFSET_DLM, 0x0);
	}
	wr_regl(port, OFFSET_LCR, (ulcon & (~(1<<7))));

	/*
	 * Update the per-port timeout.
	 */
	uart_update_timeout(port, termios->c_cflag, baud);

	/*
	 * Which character status flags are we interested in?
	 */
	port->read_status_mask = 0;
	if (termios->c_iflag & INPCK)
		port->read_status_mask |= 0;

	/*
	 * Which character status flags should we ignore?
	 */
	port->ignore_status_mask = 0;
	if (termios->c_iflag & IGNPAR)
		port->ignore_status_mask |= 0;
	if (termios->c_iflag & IGNBRK && termios->c_iflag & IGNPAR)
		port->ignore_status_mask |= 0;

	/*
	 * Ignore all characters if CREAD is not set.
	 */
	if ((termios->c_cflag & CREAD) == 0)
		port->ignore_status_mask |= 0;

	spin_unlock_irqrestore(&port->lock, flags);
}

/* The part of setting will make the data error of baud rate, so abandon it before bugs found */
#if 0
#ifdef CONFIG_SERIAL_LEO_DMA_UART0
static void tcc_serial_set_termios_dma(struct uart_port *port,
                                       struct ktermios *termios,
                                       struct ktermios *old)
{
	unsigned long flags;
        unsigned char cval;
	unsigned char mcr;
        unsigned int  baud, quot;
	unsigned int  fcr;
	int uart_clk = 0;

        printk("tcc_serial_set_termios_dma port[%d]\n", port->line);

	/* Stop Buad clock and UART */
	wr_regl(port, OFFSET_LCR, UART_LCR_DLAB);
	wr_regl(port, OFFSET_DLL, 0); /* Clear DLL and DLM to stop the baud clock */
	wr_regl(port, OFFSET_DLM, 0); /* Clear DLL and DLM to stop the baud clock */
	wr_regl(port, OFFSET_LCR, 0);

	/* Set Char size for 5-bits, 6-bits, 7-bits or 8-bits */
	switch (termios->c_cflag & CSIZE) {
		case CS5: cval = UART_LCR_WLEN5;
			break;
		case CS6: cval = UART_LCR_WLEN6;
			break;
		case CS7: cval = UART_LCR_WLEN7;
			break;
		default:
		case CS8: cval = UART_LCR_WLEN8;
			break;
	}

	if (termios->c_cflag & CSTOPB)
		cval |= UART_LCR_STOP;
	if (termios->c_cflag & PARENB)
		cval |= UART_LCR_PARITY;
	if (!(termios->c_cflag & PARODD))
		cval |= UART_LCR_EPAR;

	/* Ask the core to calculate the divisor for us */
	baud = uart_get_baud_rate(port, termios, old, 0, 3500000);

	uart_clk = (unsigned int)tca_ckc_getperi(port->line + PERI_UART0);
        quot = (uart_clk*100)/(16*baud);

	fcr = UART_FCR_ENABLE_FIFO | 0x1 << 6 | 0x1 << 4 | UART_FCR_DMA_SELECT;

	spin_lock_irqsave(&port->lock, flags);

	uart_update_timeout(port, termios->c_cflag, baud);

	port->read_status_mask = UART_LSR_OE | UART_LSR_THRE | UART_LSR_DR;
	if (termios->c_iflag & INPCK)
		port->read_status_mask |= UART_LSR_FE | UART_LSR_PE;
	if (termios->c_iflag & (BRKINT | PARMRK))
		port->read_status_mask |= UART_LSR_BI;

	port->ignore_status_mask = 0;
	if (termios->c_iflag & IGNPAR)
		port->ignore_status_mask |= UART_LSR_PE | UART_LSR_FE;
	if (termios->c_iflag & IGNBRK) {
		port->ignore_status_mask |= UART_LSR_BI;
                /*
                 * If we're ignoring parity and break indicators,
                 * ignore overruns too (for real raw support).
                 */
		if (termios->c_iflag & IGNPAR)
			port->ignore_status_mask |= UART_LSR_OE;
	}

	if ((termios->c_cflag & CREAD) == 0)
		port->ignore_status_mask |= UART_LSR_DR;

        if (termios->c_cflag & CRTSCTS) {
		mcr = Hw5 | Hw1;
        }

	wr_regl(port, OFFSET_LCR, cval | UART_LCR_DLAB);	/* Set DLAB */
	if (quot > 0xFF) {					/* Set Buad Clock */
		wr_regl(port, OFFSET_DLL, 0x00FF);
		wr_regl(port, OFFSET_DLM, quot >> 8);
	} else if (quot > 0) {
		wr_regl(port, OFFSET_DLL, quot);
		wr_regl(port, OFFSET_DLM, 0x0);
	}
	wr_regl(port, OFFSET_LCR, cval);			/* Reset DLAB */

	wr_regl(port, OFFSET_FCR, fcr);	/* Set FCR */
	wr_regl(port, OFFSET_FCR, mcr);	/* Set MCR */

	/* Clear Interrupt registers */
	rd_regl(port, OFFSET_LSR);
	rd_regl(port, OFFSET_RBR);
	rd_regl(port, OFFSET_IIR);
	rd_regl(port, OFFSET_MSR);

	spin_unlock_irqrestore(&port->lock, flags);
}
#endif
#endif

static const char *tcc_serial_type(struct uart_port *port)
{
    return tcc_serial_ports[port->line].name;
}

#define MAP_SIZE (0x100)

static void tcc_serial_release_port(struct uart_port *port)
{
    /* TODO */
	//release_mem_region(port->mapbase, MAP_SIZE);
}

static int tcc_serial_request_port(struct uart_port *port)
{
    return 0;
    /*
	return request_mem_region(port->mapbase, MAP_SIZE, "tcc7901") ? 0 : -EBUSY;
    */
}

static void tcc_serial_config_port(struct uart_port *port, int flags)
{
	if (flags & UART_CONFIG_TYPE && tcc_serial_request_port(port) == 0)
        port->type = PORT_TCC;
}

/*
 * verify the new serial_struct (for TIOCSSERIAL).
 */
static int
tcc_serial_verify_port(struct uart_port *port, struct serial_struct *ser)
{
	struct tcc_uart_info *info = tcc_port_to_info(port);

	if (ser->type != PORT_UNKNOWN && ser->type != info->type)
		return -EINVAL;
	return 0;
}


#ifdef CONFIG_SERIAL_TCC_CONSOLE

static struct console tcc_serial_console;

static int tcc_console_enable;
ssize_t tcc_console_show(struct device *kobj, struct device_attribute *attr, char *buffer)
{
        return sprintf(buffer, "console_enable: %d\n", tcc_console_enable);
}

ssize_t tcc_console_store(struct device *kobj, struct device_attribute *attr, const char *buffer, size_t size)
{
	int enable;
        sscanf(buffer, "%d", &enable);
	if (enable == 0) {
		tcc_console_enable = 0;
		console_stop(&tcc_serial_console);
	} else {
		tcc_console_enable = 1;
		console_start(&tcc_serial_console);
	}
        return strlen(buffer);
}

struct tcc_console_attr {
        struct attribute attr;
        ssize_t (*show)(struct kobject *, char *);
        ssize_t (*store)(struct kobject *, const char *, size_t count);
};

static struct device_attribute tcc_console_sysfs = {
        .attr = { .name = "tcc_console", .mode = S_IRUGO | S_IWUSR },
        .show = tcc_console_show,
        .store = tcc_console_store,
};


#define TCC_SERIAL_CONSOLE &tcc_serial_console
#else
#define TCC_SERIAL_CONSOLE NULL
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_TX
static struct uart_ops tcc_serial_ops_bt = {
        .pm                             = tcc_serial_pm,
        .tx_empty               = tcc_serial_tx_empty,
        .get_mctrl              = tcc_serial_get_mctrl,
        .set_mctrl              = tcc_serial_set_mctrl,
        .stop_tx                = tcc_serial_stop_tx_dma,
        .start_tx               = tcc_serial_start_tx_dma,
        .stop_rx                = tcc_serial_stop_rx,
        .enable_ms              = tcc_serial_enable_ms,
        .break_ctl              = tcc_serial_break_ctl,
        .startup                = tcc_serial_startup,
        .shutdown               = tcc_serial_shutdown,
        .set_termios    = tcc_serial_set_termios,
        .type                   = tcc_serial_type,
        .release_port   = tcc_serial_release_port,
        .request_port   = tcc_serial_request_port,
        .config_port    = tcc_serial_config_port,
        .verify_port    = tcc_serial_verify_port,
};
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_UART0
static struct uart_ops tcc_serial_ops_uart0 = {
        .pm                             = tcc_serial_pm,
        .tx_empty               = tcc_serial_tx_empty,
        .get_mctrl              = tcc_serial_get_mctrl,
        .set_mctrl              = tcc_serial_set_mctrl,
        .stop_tx                = tcc_serial_stop_tx_dma,
        .start_tx               = tcc_serial_start_tx_dma,
        .stop_rx                = tcc_serial_stop_rx_dma,
        .enable_ms              = tcc_serial_enable_ms,
        .break_ctl              = tcc_serial_break_ctl,
        .startup                = tcc_serial_startup,
        .shutdown               = tcc_serial_shutdown,
        .set_termios    = tcc_serial_set_termios,
        .type                   = tcc_serial_type,
        .release_port   = tcc_serial_release_port,
        .request_port   = tcc_serial_request_port,
        .config_port    = tcc_serial_config_port,
        .verify_port    = tcc_serial_verify_port,
};
#endif

static struct uart_ops tcc_serial_ops = {
	.pm				= tcc_serial_pm,
	.tx_empty		= tcc_serial_tx_empty,
	.get_mctrl		= tcc_serial_get_mctrl,
	.set_mctrl		= tcc_serial_set_mctrl,
	.stop_tx		= tcc_serial_stop_tx,
	.start_tx		= tcc_serial_start_tx,
	.stop_rx		= tcc_serial_stop_rx,
	.enable_ms		= tcc_serial_enable_ms,
	.break_ctl		= tcc_serial_break_ctl,
	.startup		= tcc_serial_startup,
	.shutdown		= tcc_serial_shutdown,
	.set_termios	= tcc_serial_set_termios,
	.type			= tcc_serial_type,
	.release_port	= tcc_serial_release_port,
	.request_port	= tcc_serial_request_port,
	.config_port	= tcc_serial_config_port,
	.verify_port	= tcc_serial_verify_port,
};


static struct uart_driver tcc_uart_drv = {
	.owner		= THIS_MODULE,
	.dev_name	= "tcc-uart",
	.nr		    = NR_PORTS,
	.cons		= TCC_SERIAL_CONSOLE,
	.driver_name    = TCC_SERIAL_NAME,
	.major		= TCC_SERIAL_MAJOR,
	.minor		= TCC_SERIAL_MINOR,
};


/*  initialise  serial port information */
/* cpu specific variations on the serial port support */

#if 0
static int tcc_serial_getsource(struct uart_port *port,
				    struct tcc_uart_clksrc *clk)
{
	return 0;
}
#endif

static struct tcc_uart_info tcc_uart_inf = {
	.name		    = "Telechips UART",
	.type	    	= PORT_TCC,
	.fifosize   	= FIFOSIZE,
};

#ifdef CONFIG_SERIAL_TCC_DMA_TX
static void *tcc_free_dma_buf(tcc_dma_buf_t *dma_buf)
{
	dbg("%s\n", __func__);
    if (dma_buf) {
        if (dma_buf->dma_addr != 0) {
            dma_free_writecombine(0, dma_buf->buf_size, dma_buf->addr, dma_buf->dma_addr);
        }
        memset(dma_buf, 0, sizeof(tcc_dma_buf_t));
    }
    return NULL;
}

static void *tcc_malloc_dma_buf(tcc_dma_buf_t *dma_buf, int buf_size)
{


	dbg("%s\n", __func__);
    if (dma_buf) {
        tcc_free_dma_buf(dma_buf);
        dma_buf->buf_size = buf_size;
        dma_buf->addr = dma_alloc_writecombine(0, dma_buf->buf_size, &dma_buf->dma_addr, GFP_KERNEL);
        dbg("Malloc DMA buffer @0x%X(Phy=0x%X), size:%d\n",
               (unsigned int)dma_buf->addr,
               (unsigned int)dma_buf->dma_addr,
               dma_buf->buf_size);
        return dma_buf->addr;
    }
    return NULL;
}
#endif


static int probe_index = 0;

static int tcc_uart_probe(struct platform_device *dev, struct tcc_uart_info *info)
{
	int ret;
    struct tcc_uart_port *ourport;
	char clk_name[10];
	struct clk *clk;
    volatile PPIC pPIC = (volatile PPIC)tcc_p2v(HwPIC_BASE);
#ifdef CONFIG_SERIAL_TCC_DMA_TX
    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
#endif
	
	dbg("%s\n", __func__);

	//printk("[#### BT ####] tcc_uart_probe Port[%d]\n", (&ourport->port)->line);
    
    //tca_serial_intrinit();
    pPIC->SEL1      |= Hw15;
    pPIC->INTMSK1   |= Hw15;
    pPIC->MODE1     |= Hw15;    // Level trigger

    ourport = &tcc_serial_ports[probe_index];

    probe_index++;

    ret = tcc_serial_init_ports(ourport, info, dev);
    init_waitqueue_head(&(ourport->wait_q));
    init_MUTEX(&(ourport->sem));

#ifdef CONFIG_SERIAL_TCC_DMA_TX
    init_waitqueue_head(&(ourport->wait_dma_q));
#endif

    if (ret < 0){
        dbg("tcc_serial_init_ports failure\n");
        goto probe_err;
    }

    ret = uart_add_one_port(&tcc_uart_drv, &ourport->port);

    if (ret){
        dbg("uart_add_one_port failure\n");
        return ret;
    }

    platform_set_drvdata(dev, &ourport->port);

    #if 1  // for Power Consumetion.. need to enable uart clock to be used..
    if(
    (&ourport->port)->line == UART_BT_PORT ||
    (&ourport->port)->line == UART_CONSOLE_PORT
    )
    {
    	sprintf(clk_name,  "uart%d", ourport->port.line);
    	clk = clk_get(NULL, clk_name);
    	clk_enable(clk);	
    	ourport->clk = clk;
	}
	#endif

#ifdef CONFIG_SERIAL_TCC_DMA_TX
    if((&ourport->port)->line == DMA_PORT) 
    {        
        if (!tcc_malloc_dma_buf(&(tcc_serial_ports[DMA_PORT].dma_tx_buffer), DMA_BUF_SIZE)) {
            dbg("Unable to attach UART TX DMA 1 channel\n");
                ret = -ENOMEM;
            goto probe_err;
            }
    }
    tca_dma_setien(DMA_TX_CH_NUM, (unsigned long *)pDMA);
#endif

#ifdef CONFIG_SERIAL_TCC_DMA_RX
    if((&ourport->port)->line == DMA_PORT)
    {        
        dma_rx_buffer = dma_alloc_writecombine(0, DMA_RX_BUF_SIZE, &dma_rx_buffer_physical, GFP_KERNEL);

        printk("[#### BT ####] tcc_uart_probe dma_rx_buffer[0x%x][0x%x]\n", dma_rx_buffer, dma_rx_buffer_physical);
        if (dma_rx_buffer == 0) {
            dbg("Unable to attach UART RX DMA 5 channel\n");
                return -ENOMEM;
        }
        rx_dma_tail = (int) dma_rx_buffer_physical;
    }
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_TX
	if((&ourport->port)->line == DMA_PORT)
	{
		spin_lock_init(&(ourport->uart_dma.tx_lock));
		ourport->uart_dma.tx_dma_channel = DMA_TX_CH_NUM;
	}
#endif

#ifdef CONFIG_SERIAL_LEO_DMA_UART0
	if ((&ourport->port)->line == CONSOLE_PORT)
	{
		spin_lock_init(&(ourport->uart_dma.tx_lock));
		spin_lock_init(&(ourport->uart_dma.rx_lock));
		ourport->uart_dma.tx_dma_channel = DMA_TX_CH_NUM_UART0;
		ourport->uart_dma.rx_dma_channel = DMA_RX_CH_NUM_UART0;
		ourport->uart_dma.rx_buf_size = CONFIG_SERIAL_TCC_UART_RXDMA_BUFSIZE;
		ourport->uart_dma.rx_timeout =  CONFIG_SERIAL_TCC_UART_RXDMA_TIMEOUT;
	}
#endif
	return ret;

probe_err:
    dbg("probe_err\n");
	return ret;
}


static int tcc_serial_remove(struct platform_device *dev)
{    
	struct uart_port *port = tcc_dev_to_port(&dev->dev);
	struct clk *clk;
#ifdef CONFIG_SERIAL_TCC_DMA_RX
    volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
#endif

    printk("[#### BT ####] tcc_serial_remove Port[%d]\n", port->line);

#if  defined(CONFIG_MACH_TCC8900) ||defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
    if(port->line == UART1){
	#if !defined(CONFIG_MACH_LEO)
        tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, BT, OUTPUT, LOW, SET_DIRECTION|SET_VALUE);
        dbg("tcc_uart: BT power %s\n", (tcc_pca953x_setup(PCA9539_U3_SLAVE_ADDR, 0, OUTPUT, 0, GET_VALUE)&BT)?"ON":"OFF");
	#endif
    }
#endif 

	if (port)
		uart_remove_one_port(&tcc_uart_drv, port);

#ifdef CONFIG_SERIAL_TCC_DMA_TX
    if(port->line == DMA_PORT)
        tcc_free_dma_buf(&(tcc_serial_ports[DMA_PORT].dma_tx_buffer));
#endif

#ifdef CONFIG_SERIAL_TCC_DMA_RX
    if(port->line == DMA_PORT)
    {     
        dma_free_writecombine(0,DMA_RX_BUF_SIZE,dma_rx_buffer,dma_rx_buffer_physical);
        wr_regl(port, OFFSET_UCR, rd_regl(port, OFFSET_UCR) & ~Hw1);
        pDMA->CHCTRL1 &= Hw0;
    }
#endif

	clk = to_ourport(port)->clk;

	clk_disable(clk);
	clk_put(clk);

	return 0;
}

/* UART power management code */

#ifdef CONFIG_PM
/*-------------------------------------------------
 * TODO: handling DMA_PORT suspend/resume (TCC79X)
 *       DMA stop and start ...
 *-------------------------------------------------*/
static int tcc_serial_suspend(struct platform_device *dev, pm_message_t state)
{
	struct uart_port *port = tcc_dev_to_port(&dev->dev);
	struct tcc_reg_info *reg = &tcc_serial_ports[port->line].reg;    
    
	if (port && port_used(port)) {
	    printk("[#### CONFIG_PM ####] tcc_serial_suspend Port[%d]\n", port->line);	    
		port->suspended = 1;

		#ifdef CONFIG_SERIAL_TCC_DMA_RX
        if(port->line == DMA_PORT)
        {
            int current_tail, current_head;
            volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
            int cur_addr = tca_dma_dmacurrentaddress(DMA_CH_NUM_RX, (unsigned long *)pDMA);
            current_tail = rx_dma_tail & (DMA_RX_BUF_SIZE-1);
            current_head = cur_addr & (DMA_RX_BUF_SIZE-1);
            
            printk("[SUSPEND][RX_DMA Info] head[%d] tail[%d]\n", current_head, current_tail);
            // because of DMA_CUR_ADDR reset..
            rx_dma_tail = 0;
        }
        #endif

		// disable interrupt
		wr_regl(port, OFFSET_IER, (rd_regl(port, OFFSET_IER) & (~UART_IER_ELSI)));

		reg->bLCR = rd_regl(port, OFFSET_LCR);

		// DLAB = 0
		wr_regl(port, OFFSET_LCR, (reg->bLCR & (~Hw7)));
		reg->bIER = rd_regl(port, OFFSET_IER);

		// DLAB = 1
		wr_regl(port, OFFSET_LCR, (reg->bLCR | Hw7));
//		reg->bFCR = 0x07;						// set in tcc_serial_startup()			
		reg->bDLL = rd_regl(port, OFFSET_DLL);
		reg->bDLM = rd_regl(port, OFFSET_DLM);

		reg->bMCR = rd_regl(port, OFFSET_MCR);
		reg->bAFT = rd_regl(port, OFFSET_AFT);
		reg->bUCR = rd_regl(port, OFFSET_UCR);
	}
#if defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
	BITCSET(HwGPIOE->GPFN0, HwPORTCFG_GPFN0_MASK|HwPORTCFG_GPFN1_MASK, HwPORTCFG_GPFN0(0)|HwPORTCFG_GPFN1(0));	// functions : GPIO	
#endif	
	return 0;
}

static int tcc_serial_resume(struct platform_device *dev)
{
	struct uart_port *port = tcc_dev_to_port(&dev->dev);
	struct tcc_reg_info *reg = &tcc_serial_ports[port->line].reg;    
#if defined(CONFIG_MACH_TCC9200) || defined(CONFIG_MACH_TCC9201) || defined(CONFIG_MACH_LEO)
	BITCSET(HwGPIOE->GPFN0, HwPORTCFG_GPFN0_MASK|HwPORTCFG_GPFN1_MASK, HwPORTCFG_GPFN0(1)|HwPORTCFG_GPFN1(1));	// functions : GPIO
#endif    
	if (port && port_used(port)) {
		if (port->suspended) {
		    printk("[#### CONFIG_PM ####] tcc_serial_resume Port[%d]\n", port->line);

    		#ifdef CONFIG_SERIAL_TCC_DMA_RX
            if(port->line == DMA_PORT)
            {
                int current_tail, current_head;
                volatile PGDMACTRL pDMA = (volatile PGDMACTRL)tcc_p2v(HwGDMA_BASE);
                int cur_addr = tca_dma_dmacurrentaddress(DMA_CH_NUM_RX, (unsigned long *)pDMA);
                current_tail = rx_dma_tail & (DMA_RX_BUF_SIZE-1);
                current_head = cur_addr & (DMA_RX_BUF_SIZE-1);
                printk("[RESUME][RX_DMA Info] head[%d] tail[%d]\n", current_head, current_tail);
            }
            #endif
        
			// DLAB = 0
			wr_regl(port, OFFSET_LCR, (reg->bLCR & (~Hw7)));
			wr_regl(port, OFFSET_IER, reg->bIER);

			// DLAB = 1
			wr_regl(port, OFFSET_LCR, (reg->bLCR | Hw7));
			wr_regl(port, OFFSET_FCR, reg->bFCR);
			wr_regl(port, OFFSET_DLL, reg->bDLL);
			wr_regl(port, OFFSET_DLM, reg->bDLM);

			wr_regl(port, OFFSET_MCR, reg->bMCR);
			wr_regl(port, OFFSET_AFT, reg->bAFT);
			wr_regl(port, OFFSET_UCR, reg->bUCR);

			port->suspended = 0;
			// DLAB = 0
			wr_regl(port, OFFSET_LCR, (reg->bLCR & (~Hw7)));
			wr_regl(port, OFFSET_IER, (rd_regl(port, OFFSET_IER) | UART_IER_ELSI));

			wr_regl(port, OFFSET_LCR, reg->bLCR);
		}
	}
	
	return 0;
}

#else
#define tcc_serial_suspend NULL
#define tcc_serial_resume  NULL
#endif

static int tcc_serial_probe(struct platform_device *dev)
{
	return tcc_uart_probe(dev, &tcc_uart_inf);
}

static struct platform_driver tcc_serial_drv = {
	.probe		= tcc_serial_probe,
	.remove		= tcc_serial_remove,
	.suspend	= tcc_serial_suspend,
	.resume		= tcc_serial_resume,
	.driver		= {
		.name	= DRV_NAME,
		.owner	= THIS_MODULE,
	},
};

static int tcc_serial_init(struct platform_driver *drv,
			       struct tcc_uart_info *info)
{
	dbg("%s(%p,%p)\n", __func__, drv, info);
	return platform_driver_register(drv);
}

static inline void tcc_serial_exit(void)
{
	platform_driver_unregister(&tcc_serial_drv);
}


/* module initialisation code */

static int __init tcc_serial_modinit(void)
{
	int ret;
	
	tcc_console_enable = 1;
	ret = uart_register_driver(&tcc_uart_drv);
	if (ret < 0) {
		dbg(KERN_ERR "failed to register UART driver\n");
		return -1;
	}
	//printk("Serial driver %s registered.\n", tcc_uart_drv.driver_name);
	
	tcc_serial_init(&tcc_serial_drv, &tcc_uart_inf);

	return 0;
}

static void __exit tcc_serial_modexit(void)
{
	tcc_serial_exit();

	uart_unregister_driver(&tcc_uart_drv);
}


void temp_function_use(void)
{
    struct platform_device *dev;
    struct uart_port *port;
    
    get_writable_fifo_size(port);
    update_fifo_size(port);
    tcc_uart_probe(dev, &tcc_uart_inf);
}


module_init(tcc_serial_modinit);
module_exit(tcc_serial_modexit);

/************************************************************
 *
 * The following is Console driver 
 *
 ************************************************************/

#ifdef CONFIG_SERIAL_TCC_CONSOLE

static struct uart_port *cons_uart;

static void tcc_serial_console_putchar(struct uart_port *port, int ch)
{
	while (!(rd_regl(port, OFFSET_LSR) & THRE))
		barrier();

    wr_regb(port, OFFSET_THR, ch);

}

void tcc_serial_uart_putchar(struct uart_port *port, int ch)
{
	while (!(rd_regl(port, OFFSET_LSR) & THRE))
		barrier();

    wr_regb(port, OFFSET_THR, ch);
}


static void tcc_console_write(struct console *co, const char *s,
			     unsigned int count)
{
	struct uart_port *port;
	unsigned int t_ier, b_ier; 

	port = &tcc_serial_ports[co->index].port;

    t_ier = rd_regl(port, OFFSET_IER);
    b_ier = t_ier;

    wr_regl(port, OFFSET_IER, t_ier & ~ETXI);
    uart_console_write(cons_uart, s, count, tcc_serial_console_putchar);
    wr_regl(port, OFFSET_IER, b_ier);
}

static void __init
tcc_serial_get_options(struct uart_port *port, int *baud,
			   int *parity, int *bits)
{
}


/* tcc_serial_init_ports
 * initialise the serial ports from the machine provided initialisation data.
 */
int tcc_serial_init_ports(struct tcc_uart_port *ourport,
					struct tcc_uart_info *info,
					struct platform_device *pdev)
{
	struct uart_port *port = &ourport->port;
    struct resource *res;
    int ret;

	dbg("tcc_serial_init_ports: initialising ports...\n");
	
	port->iotype	= UPIO_MEM;
	port->flags     = UPF_BOOT_AUTOCONF;
#ifdef CONFIG_SERIAL_LEO_DMA_TX
	if ( port->line == DMA_PORT)
		port->ops = &tcc_serial_ops_bt;
	else
#endif
		port->ops = &tcc_serial_ops;

#ifdef CONFIG_SERIAL_LEO_DMA_TX
	if ( port->line == CONSOLE_PORT)
#ifdef CONFIG_SERIAL_LEO_DMA_UART0
		port->ops = &tcc_serial_ops_uart0;
#else
		port->ops = &tcc_serial_ops_bt;
#endif
#endif
	port->fifosize  = FIFOSIZE;
	port->line	    = pdev->id;
	port->dev	    = &pdev->dev;
	port->type      = PORT_TCC;

	if ( (port->line == 4) || (port->line == 5) )
		port->ops = &tcc_serial_ops;

    res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (res == NULL) {
		printk(KERN_ERR "failed to find memory resource for uart\n");
		return -EINVAL;
	}

	//port->mapbase	= pdev->resource[0].start;
	port->mapbase	= res->start;
	//port->membase	= ioremap_nocache(port->mapbase, MAP_SIZE);
	port->membase	= (unsigned char __iomem *)port->mapbase;
    port->irq       = platform_get_irq(pdev, 0);

    ret = (int)port->line;

        if (pdev->id == 0) {
                if (sysfs_create_file(&pdev->dev.kobj, &tcc_console_sysfs.attr) < 0)
                        printk(KERN_ALERT "tcc_console can't create sysfs\n");
                else
                        printk(KERN_ALERT "tcc_console create sysfs!\n");
        }

	return ret;
}

static int __init
tcc_console_setup(struct console *co, char *options)
{
	struct uart_port *port;
	int baud = BAUDRATE;
	int bits = 8;
	int parity = 'n';
	int flow = 'n';

	dbg("tcc_serial_console_setup: co=%p (%d), %s\n", co, co->index, options);

	/* is this a valid port */

	if (co->index == -1 || co->index >= NR_PORTS)
		co->index = CONSOLE_PORT;

	port = &tcc_serial_ports[co->index].port;

	/* is the port configured? */

	if (port->mapbase == 0x0) {
        port->mapbase = (resource_size_t)&(CONSOLE_BASE);
        port->membase = (unsigned char __iomem *)port->mapbase;
		co->index = CONSOLE_PORT;
		port = &tcc_serial_ports[co->index].port;
	}
    
	cons_uart = port;

	if (options) {
        dbg("uart_parse_options\n");
		uart_parse_options(options, &baud, &parity, &bits, &flow);
    } else {
        dbg("tcc_serial_get_options\n");
		tcc_serial_get_options(port, &baud, &parity, &bits);
    }
	
	dbg("tcc_serial_console_setup: port=%p (%d)\n", port, co->index);
	return uart_set_options(port, co, baud, parity, bits, flow);
}

/* tcc_console_init
 *
 * initialise the console from one of the uart drivers
*/

static struct console tcc_serial_console =
{
	.name		= TCC_SERIAL_NAME,
	.device		= uart_console_device,
	.flags		= CON_PRINTBUFFER | CON_ENABLED,
	.index		= -1,
	.write		= tcc_console_write,
	.setup		= tcc_console_setup,
};

static int tcc_console_init(void)
{
	struct tcc_uart_info *info;
	
	dbg("%s\n", __func__);
	
	info = &tcc_uart_inf;
	
	tcc_serial_console.data = &tcc_uart_drv;
	register_console(&tcc_serial_console);
	
	return 0;
}

console_initcall(tcc_console_init);

#endif /* CONFIG_SERIAL_TCC_CONSOLE */

MODULE_LICENSE("GPL");
MODULE_AUTHOR("linux <linux@telechips.com>");
MODULE_DESCRIPTION("Telechips TCC Serial port driver");

