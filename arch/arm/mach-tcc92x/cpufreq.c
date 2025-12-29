/*
 * arch/arm/mach-tcc92x/cpufreq.c
 *
 * TCC92xx cpufreq driver
 *
 * Copyright (C) 2009 Telechips, Inc.
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/cpufreq.h>
#include <linux/delay.h>
#include <linux/clk.h>
#include <linux/err.h>
#include <linux/suspend.h>
#include <linux/regulator/machine.h>
#include <linux/regulator/consumer.h>
#include <asm/io.h>
#include <bsp.h>
#include <linux/power_supply.h>

#define TCC_TRANSITION_LATENCY		100
#define TCC_FREQ_USE_LOWER_CLK
#ifdef CONFIG_COMPASS_CPU_ADJUSTER
#undef TCC_FREQ_USE_LOWER_CLK
#endif

#if defined(CONFIG_DRAM_DDR2)
#if defined(CONFIG_TCC_CLK_720_360) || defined(CONFIG_TCC_CLK_720_330)
#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
#define TCC_CPU_FREQ_ONDEMAND_MAX  1000000
//#define TCC_CPU_FREQ_NORMAL_MAX		720000
#define TCC_CPU_FREQ_NORMAL_MAX		660000
#else
#define TCC_CPU_FREQ_ONDEMAND_MAX	720000
#endif
#elif defined(CONFIG_TCC_CLK_600_300)
#define TCC_CPU_FREQ_ONDEMAND_MAX	600000
#else
#define TCC_CPU_FREQ_ONDEMAND_MAX	500000
#endif
#endif

#define CALLED_BY_CPUFREQ_C_FILE
#if defined(CONFIG_DRAM_MDDR)
#include "tcc_clocktbl_lpddr.h"
#elif defined(CONFIG_DRAM_DDR2)
#include "tcc_clocktbl_ddr2.h"
#else
#error Select the DDR type
#endif

struct tcc_pll_table_t {
	unsigned int cpu_freq;
	unsigned int pll_freq;
};

struct tcc_voltage_table_t {
	unsigned int cpu_freq;
	unsigned int voltage;
};

static struct tcc_pll_table_t tcc_pll_table[] = {
	{ 144000, 144000 },
	{ 294000, 294000 },
	{ 486000, 486000 },		// for TV-Out
	{ 500000, 500000 },
	{ 540000, 540000 },		// for TV-Out
	{ 600000, 600000 },
#if defined(CONFIG_DRAM_MDDR) 
#if defined(CONFIG_CPU_OVERCLOCKING_700MHZ)
	{ 704000, 704000 },
#endif
#elif defined(CONFIG_DRAM_DDR2)
	{ 660000, 660000 },
	{ 720000, 720000 },
#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	{ 800000, 800000 },
	{ 900000, 900000 },
	{1000000,1000000 },
#endif
#else
#error
#endif
};

static struct tcc_voltage_table_t tcc_voltage_table[] = {
	{  36000, 1050000 },
	{ 294000, 1100000 },
	{ 425250, 1150000 },
	{ 486000, 1200000 },	// for TV-Out
	{ 500000, 1200000 },
	{ 540000, 1250000 },	// for TV-Out
	{ 600000, 1300000 },
#if defined(CONFIG_DRAM_MDDR)
#if defined(CONFIG_CPU_OVERCLOCKING_700MHZ)
//	{ 704000, 1400000 },
#endif
#elif defined(CONFIG_DRAM_DDR2)
	{ 660000, 1360000 },
	{ 720000, 1420000 },
#else
#error
#endif
#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	{ 800000, 1500000 },
	{ 900000, 1600000 },
	{1000000, 1700000 },
#endif
};

#if defined(CONFIG_CPU_FREQ_DEFAULT_GOV_PERFORMANCE)
#ifdef CONFIG_COMPASS_CPU_ADJUSTER
extern struct tcc_freq_table_t gtPerformaceClockLimitTable[];
#else
extern struct tcc_freq_table_t gtPerformaceClockLimitTable;
#endif
#endif

static struct tcc_freq_table_t tcc_freq_old_table = {
	       0,       0,      0,       0,       0,     0,     0,       0
};

extern struct tcc_freq_table_t gtClockLimitTable[];

struct tcc_freq_limit_table_t {
	struct tcc_freq_table_t freq;
	int usecount;
};

static struct tcc_freq_limit_table_t tcc_freq_limit_table[TCC_FREQ_LIMIT_MAX] = {
	{{0,0,0,0,0,0,0,0}, 0},		// CAMERA
	{{0,0,0,0,0,0,0,0}, 0}, 	// VPU_DEC
	{{0,0,0,0,0,0,0,0}, 0}, 	// VPU_ENC
	{{0,0,0,0,0,0,0,0}, 0}, 	// JPEG
	{{0,0,0,0,0,0,0,0}, 0},		// HDMI
	{{0,0,0,0,0,0,0,0}, 0},		// MALI
	{{0,0,0,0,0,0,0,0}, 0},		// FB
	{{0,0,0,0,0,0,0,0}, 0},		// TV-Out
	{{0,0,0,0,0,0,0,0}, 0},		// Ethernet
	{{0,0,0,0,0,0,0,0}, 0},		// Bluetooth
	{{0,0,0,0,0,0,0,0}, 0},		// Application
	{{0,0,0,0,0,0,0,0}, 0},		// USB
	{{0,0,0,0,0,0,0,0}, 0},		// Remocon
	{{0,0,0,0,0,0,0,0}, 0},		// OverClock
};

static struct tcc_freq_table_t tcc_freq_curr_limit_table;
static unsigned int tcc_limitclocktbl_flag = 0;
static unsigned int tcc_freq_curr_target_cpufreq = TCC_CPU_FREQ_ONDEMAND_MAX;
	
#define NUM_VOLTAGES	ARRAY_SIZE(tcc_voltage_table)
#define NUM_PLLS		ARRAY_SIZE(tcc_pll_table)
#define NUM_FREQS		ARRAY_SIZE(gtClockLimitTable)

static struct cpufreq_frequency_table tcc_cpufreq_table[NUM_FREQS + 1];

static struct clk *pll0_clk;
static struct clk *cpu_clk;
static struct clk *mem_clk;
static struct clk *io_clk;
static struct clk *ddi_clk;
static struct clk *gpu_clk;
static struct clk *smu_clk;
static struct clk *vcod_clk;
static struct clk *vbus_clk;

#ifdef CONFIG_REGULATOR
static struct regulator *vdd_core;
#endif
static int curr_voltage = 0;

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)

#define DEBUG_OVERCLOCKIG 0
#define dbg_overclock(msg...)	if (DEBUG_OVERCLOCKIG) { printk( "TCC_OVERCLOCK: " msg); }

enum cpu_overclock_status_t {
	CPU_FREQ_PROCESSING_NORMAL = 0,
	CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK,
	CPU_FREQ_PROCESSING_OVERCLOCK,
	CPU_FREQ_PROCESSING_MAX
};

#define OVERCLOCK_TIMER_TICK			  100		// 100 ms.
#define OVERCLOCK_LIMIT_CLOCK_PERIOD	(20000/OVERCLOCK_TIMER_TICK)		// 20 sec.	20000 ms.
#define OVERCLOCK_HIGER_CLOCK_PERIOD	 (5000/OVERCLOCK_TIMER_TICK)		//  5 sec.	 5000 ms.

static int overclock_highclock_flag = 0;
static int overclock_highclock_counter = 0;
static int overclock_lowclock_flag = 0;
static int overclock_lowclock_counter = 0;
static int overclock_limit_overclock_counter = 0;

static struct workqueue_struct *cpufreq_wq;
static struct work_struct cpufreq_work;
static enum cpu_overclock_status_t cpu_overclock_status = CPU_FREQ_PROCESSING_NORMAL;
static struct timer_list timer_overclock;
static int tcc_cpufreq_set_clock_table(struct tcc_freq_table_t *curr_clk_tbl);

extern int tcc_battery_get_charging_status(void);
extern int tcc_battery_percentage(void);
extern int android_system_booting_finished;

static int tcc_cpufreq_is_limit_overclock_status(void)
{
	if ( tcc_battery_get_charging_status() == POWER_SUPPLY_STATUS_CHARGING 	/* check charging status */
	  || tcc_battery_get_charging_status() == POWER_SUPPLY_STATUS_FULL		/* check charging status */
	  || tcc_freq_limit_table[TCC_FREQ_LIMIT_OVERCLOCK].usecount	/* check 3d gallery (from app.) */
	  || tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].usecount		/* check video encoding status */
	  || tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_DEC].usecount		/* check video decoding status */
	  || tcc_battery_percentage() < 50			/* check battery level */
//	  || android_system_booting_finished == 0	/* check boot complete */
	  || cpu_overclock_status == CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK
	) {
		return 1;
	}
	
	return 0;
}

static void cpufreq_work_func(struct work_struct *work)
{
	dbg_overclock("######### %s\n", __func__);
	//cpufreq_update_policy(0);
	if (cpu_overclock_status == CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK) {
		tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;
	}
	else if(cpu_overclock_status == CPU_FREQ_PROCESSING_OVERCLOCK) {
	 	if (tcc_cpufreq_is_limit_overclock_status())
			tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;
		else
			tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_ONDEMAND_MAX;
	}
	tcc_cpufreq_set_clock_table(&tcc_freq_curr_limit_table);
}

static void overclock_reset_setting_values(void)
{
 	overclock_highclock_flag = 0;
	overclock_highclock_counter = 0;
	overclock_lowclock_flag = 0;
	overclock_lowclock_counter = 0;
	overclock_limit_overclock_counter = 0;
	cpu_overclock_status = CPU_FREQ_PROCESSING_NORMAL;
	tcc_freq_curr_limit_table.cpu_freq = tcc_freq_curr_target_cpufreq;
}

static void overclock_timer_func(unsigned long data)
{
	int status_changed = 0;

	// increase counters
 	if (overclock_highclock_flag && (tcc_freq_curr_limit_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX))
		overclock_highclock_counter++;
	if (overclock_lowclock_flag && (tcc_freq_curr_limit_table.cpu_freq <= TCC_CPU_FREQ_NORMAL_MAX))
		overclock_lowclock_counter++;
	if (cpu_overclock_status == CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK)
		overclock_limit_overclock_counter++;

	// start overclock process
	if (cpu_overclock_status == CPU_FREQ_PROCESSING_NORMAL && tcc_freq_curr_limit_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX) {
		cpu_overclock_status = CPU_FREQ_PROCESSING_OVERCLOCK;
		overclock_highclock_flag = 1;
		overclock_highclock_counter = 0;
		overclock_lowclock_flag = 1;
		overclock_lowclock_counter = 0;
		dbg_overclock("######### Change to overclock status\n");
	}

	// during over clock status
	else if (cpu_overclock_status == CPU_FREQ_PROCESSING_OVERCLOCK) {
		if (overclock_highclock_counter >= OVERCLOCK_HIGER_CLOCK_PERIOD && overclock_lowclock_counter < OVERCLOCK_HIGER_CLOCK_PERIOD) {
			cpu_overclock_status = CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK;
			overclock_limit_overclock_counter = 0;
			dbg_overclock("######### Change to limit overclock status\n");
			status_changed = 1;
		}
		else if (overclock_lowclock_counter >= OVERCLOCK_HIGER_CLOCK_PERIOD) {
			overclock_reset_setting_values();
			dbg_overclock("######### Change to normal status\n");
			status_changed = 1;
 		}
	}

	// during limit over clock status
	else if (cpu_overclock_status == CPU_FREQ_PROCESSING_LIMIT_OVERCLOCK) {
		if (overclock_limit_overclock_counter >= OVERCLOCK_LIMIT_CLOCK_PERIOD) {
			overclock_reset_setting_values();
			dbg_overclock("######### Change to overclock status\n");
			status_changed = 1;
		}
 	}

	// unkown status
	else if (cpu_overclock_status != CPU_FREQ_PROCESSING_NORMAL) {
		overclock_reset_setting_values();
		dbg_overclock("######### Change to normal status (dummy)\n");
		status_changed = 1;
	}

	if (status_changed)
		queue_work(cpufreq_wq, &cpufreq_work);

     timer_overclock.expires = jiffies + msecs_to_jiffies(OVERCLOCK_TIMER_TICK);	// 1 sec.
    add_timer(&timer_overclock);
}
#endif

extern int cpufreq_is_performace_governor(void);

/**
 * Get current CPU frequency in kHz
 */
static unsigned int tcc_cpufreq_get(unsigned int cpu)
{
	return clk_get_rate(cpu_clk) / 1000;
}

static int tcc_cpufreq_set_voltage_by_gpio(int uV)
{
	volatile PGPIO  pGPIO;
	pGPIO = (PGPIO)tcc_p2v(HwGPIO_BASE);

	if (curr_voltage > uV)
		udelay(200);

#if defined(CONFIG_MACH_TCC8900)
	BITCSET(pGPIO->GPDEN, Hw24, Hw24);	// VCORE_CTL
	
#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	#if (TCC_CPU_FREQ_NORMAL_MAX == 720000)
	if (uV <= 1420000)
	#elif (TCC_CPU_FREQ_NORMAL_MAX == 660000)
	if (uV <= 1360000)
	#else
	#error Not defind 720MHz or 660MHz
	#endif
		BITCSET(pGPIO->GPDDAT, Hw24, 0);
	else
		BITCSET(pGPIO->GPDDAT, Hw24, Hw24);
#else
	if (uV <= 1250000)
		BITCSET(pGPIO->GPDDAT, Hw24, 0);
	else
		BITCSET(pGPIO->GPDDAT, Hw24, Hw24);
#endif
#endif

	if (curr_voltage < uV)
		udelay(200);

	return 0;
}

static int tcc_cpufreq_set_voltage(int uV)
{
	int ret = 0;

#if defined(CONFIG_REGULATOR)
	if (!vdd_core)
		return -EINVAL;

	ret = regulator_set_voltage(vdd_core, uV, uV);
#else
	ret = tcc_cpufreq_set_voltage_by_gpio(uV);
#endif
	if (ret == 0)
		curr_voltage = uV;
	
	return ret;
}

int tcc_cpufreq_get_voltage(void)
{
	int ret = 0;

#if defined(CONFIG_REGULATOR)
	ret = regulator_get_voltage(vdd_core);
#endif

	return ret;
}

void tcc_cpufreq_set_voltage_limit(int min_uV, int type)
{
	printk("######### Not used function: %s #########\n", __func__);
}
EXPORT_SYMBOL(tcc_cpufreq_set_voltage_limit);

void tcc_cpufreq_set_min_freq(unsigned int freq)
{
	printk("######### Not used function: %s #########\n", __func__);
}
EXPORT_SYMBOL(tcc_cpufreq_set_min_freq);

static unsigned int tcc_cpufreq_get_pll_table(unsigned int cpu_clk)
{
	int i;

	for (i=0 ; i<NUM_PLLS ; i++) {
		if (tcc_pll_table[i].cpu_freq >= cpu_clk) {
			i++;
			break;
		}
	}

	return tcc_pll_table[i-1].pll_freq;
}

static int tcc_cpufreq_get_voltage_by_cpufreq(unsigned int cpu_clk)
{
	int i;

	for (i=(NUM_VOLTAGES-1) ; i>0 ; i--) {
		if (tcc_voltage_table[i].cpu_freq <= cpu_clk)
			break;
	}

	return tcc_voltage_table[i].voltage;
}

static int tcc_cpufreq_get_voltage_table(struct tcc_freq_table_t *clk_tbl)
{
	int i;
	
	for (i=0 ; i<NUM_FREQS ; i++) {
		if (gtClockLimitTable[i].cpu_freq >= clk_tbl->cpu_freq &&
			gtClockLimitTable[i].ddi_freq >= clk_tbl->ddi_freq &&
			gtClockLimitTable[i].mem_freq >= clk_tbl->mem_freq &&
			gtClockLimitTable[i].gpu_freq >= clk_tbl->gpu_freq &&
			gtClockLimitTable[i].io_freq >= clk_tbl->io_freq)
			break;
	}

	if (i >= NUM_FREQS)
		i = NUM_FREQS-1;

	return tcc_cpufreq_get_voltage_by_cpufreq(gtClockLimitTable[i].cpu_freq);
}

extern struct mutex mutex_tccnfc;
static int tcc_cpufreq_set_clock_table(struct tcc_freq_table_t *curr_clk_tbl)
{
	int new_voltage;
	int ret = 0;
	
	new_voltage = tcc_cpufreq_get_voltage_table(curr_clk_tbl);

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
#if (DEBUG_OVERCLOCKIG)
	if (tcc_freq_old_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX && curr_clk_tbl->cpu_freq <= TCC_CPU_FREQ_NORMAL_MAX ) {
		dbg_overclock("change to %dMHz\n", TCC_CPU_FREQ_NORMAL_MAX/1000);
	}
	else if (tcc_freq_old_table.cpu_freq <= TCC_CPU_FREQ_NORMAL_MAX && curr_clk_tbl->cpu_freq > TCC_CPU_FREQ_NORMAL_MAX ) {
		dbg_overclock("change to 1GHz\n");
	}
#endif
#endif

//	printk("cpufreq: cpu:%u, ddi:%u, mem:%u, gpu:%u,\n", curr_clk_tbl->cpu_freq, curr_clk_tbl->ddi_freq, curr_clk_tbl->mem_freq, curr_clk_tbl->gpu_freq);
//	printk("         io :%u, vbu:%u, vco:%u, vol:%d, tbl:%x\n", curr_clk_tbl->io_freq, curr_clk_tbl->vbus_freq, curr_clk_tbl->vcod_freq, new_voltage, tcc_limitclocktbl_flag);
	
	if (new_voltage > curr_voltage) {
		ret = tcc_cpufreq_set_voltage(new_voltage);
		if (ret != 0) {
			pr_err("cpufreq: regulator_set_voltage failed\n");
			return ret;;
		}
	}

	mutex_lock(&mutex_tccnfc);

	if (tcc_freq_old_table.cpu_freq != curr_clk_tbl->cpu_freq) {
		clk_set_rate(pll0_clk, tcc_cpufreq_get_pll_table(curr_clk_tbl->cpu_freq) * 1000);
		clk_set_rate(cpu_clk, curr_clk_tbl->cpu_freq * 1000);
	}
	if (tcc_freq_old_table.mem_freq != curr_clk_tbl->mem_freq)
		clk_set_rate(mem_clk, curr_clk_tbl->mem_freq * 1000);
	if (tcc_freq_old_table.io_freq != curr_clk_tbl->io_freq)
		clk_set_rate(io_clk, curr_clk_tbl->io_freq);
//	if (tcc_freq_old_table.smu_freq != curr_clk_tbl->smu_freq)
//		clk_set_rate(smu_clk, curr_clk_tbl->smu_freq);
	if (tcc_freq_old_table.ddi_freq != curr_clk_tbl->ddi_freq)
		clk_set_rate(ddi_clk, curr_clk_tbl->ddi_freq);
	if (tcc_freq_old_table.gpu_freq != curr_clk_tbl->gpu_freq)
		clk_set_rate(gpu_clk, curr_clk_tbl->gpu_freq);
	if (tcc_freq_old_table.vcod_freq != curr_clk_tbl->vcod_freq)
		clk_set_rate(vcod_clk, curr_clk_tbl->vcod_freq);
	if (tcc_freq_old_table.vbus_freq != curr_clk_tbl->vbus_freq)
		clk_set_rate(vbus_clk, curr_clk_tbl->vbus_freq);

	mutex_unlock(&mutex_tccnfc);

	if (new_voltage < curr_voltage) {
		ret = tcc_cpufreq_set_voltage(new_voltage);
	}

	memcpy(&tcc_freq_old_table, curr_clk_tbl, sizeof(struct tcc_freq_table_t));

	return ret;
}

static int startup_cpufreq = 0;
/* idx: part idx (camera(0), vpu(1), jpge(2), hdmi(3), mali(4), ...)   flag : 1(TRUE) 0(FALSE) */
int tcc_cpufreq_set_limit_table(struct tcc_freq_table_t *limit_tbl, tcc_freq_limit_idx_t idx, int flag)
{
#if !defined(CONFIG_CPU_FREQ_DEFAULT_GOV_PERFORMANCE)
	if (idx >= TCC_FREQ_LIMIT_MAX)
		return -1;

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	if (idx == TCC_FREQ_LIMIT_OVERCLOCK) {
		if (flag) {
			tcc_freq_limit_table[idx].usecount++;
			if (tcc_freq_curr_limit_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX)
				tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;

			tcc_limitclocktbl_flag |= (1<<idx);
			tcc_cpufreq_set_clock_table(&tcc_freq_curr_limit_table);
		}
		else {
			tcc_limitclocktbl_flag &= ~(1<<idx);
			tcc_freq_limit_table[idx].usecount = 0;
		}
		return 0;
	}
#endif

	if (flag) {
		memcpy(&(tcc_freq_limit_table[idx].freq), limit_tbl, sizeof(struct tcc_freq_table_t));
		tcc_freq_limit_table[idx].usecount++;

		tcc_limitclocktbl_flag |= (1<<idx);
		pr_debug("tcc_cpufreq_set_limit_table idx:%d, cnt:%d\n", idx, tcc_freq_limit_table[idx].usecount);
	}
	else {
		#if 1
		memset(&(tcc_freq_limit_table[idx].freq), 0x0, sizeof(struct tcc_freq_table_t));
		tcc_freq_limit_table[idx].usecount = 0;
		#else
		if (tcc_freq_limit_table[idx].usecount == 0)
			return -1;

		if (tcc_freq_limit_table[idx].usecount == 1) {
			memset(&(tcc_freq_limit_table[idx].freq), 0x0, sizeof(struct tcc_freq_table_t));
			tcc_freq_limit_table[idx].usecount--;
		}
		#endif

		tcc_limitclocktbl_flag &= ~(1<<idx);
		pr_debug("tcc_cpufreq_set_limit_table idx:%d, cnt:%d\n", idx, tcc_freq_limit_table[idx].usecount);

		cpufreq_update_policy(0);
	}

	if (flag && startup_cpufreq) {
		if (tcc_freq_limit_table[idx].freq.cpu_freq > tcc_freq_curr_limit_table.cpu_freq)
			tcc_freq_curr_limit_table.cpu_freq = tcc_freq_limit_table[idx].freq.cpu_freq;
		if (tcc_freq_limit_table[idx].freq.ddi_freq > tcc_freq_curr_limit_table.ddi_freq)
			tcc_freq_curr_limit_table.ddi_freq = tcc_freq_limit_table[idx].freq.ddi_freq;
		if (tcc_freq_limit_table[idx].freq.mem_freq > tcc_freq_curr_limit_table.mem_freq)
			tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[idx].freq.mem_freq;
		if (tcc_freq_limit_table[idx].freq.gpu_freq > tcc_freq_curr_limit_table.gpu_freq)
			tcc_freq_curr_limit_table.gpu_freq = tcc_freq_limit_table[idx].freq.gpu_freq;
		if (tcc_freq_limit_table[idx].freq.io_freq > tcc_freq_curr_limit_table.io_freq)
			tcc_freq_curr_limit_table.io_freq = tcc_freq_limit_table[idx].freq.io_freq;
		if (tcc_freq_limit_table[idx].freq.vbus_freq > tcc_freq_curr_limit_table.vbus_freq)
			tcc_freq_curr_limit_table.vbus_freq = tcc_freq_limit_table[idx].freq.vbus_freq;
		if (tcc_freq_limit_table[idx].freq.vcod_freq > tcc_freq_curr_limit_table.vcod_freq)
			tcc_freq_curr_limit_table.vcod_freq = tcc_freq_limit_table[idx].freq.vcod_freq;
		if (tcc_freq_limit_table[idx].freq.smu_freq > tcc_freq_curr_limit_table.smu_freq)
			tcc_freq_curr_limit_table.smu_freq = tcc_freq_limit_table[idx].freq.smu_freq;

		if (cpufreq_is_performace_governor() == 0) {
			// memory clock fixed rate
			if (tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].usecount && tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].freq.mem_freq)
				tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].freq.mem_freq;
			else if (tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].usecount) {
				if (tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].usecount && tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].freq.mem_freq)
					tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].freq.mem_freq;
				else if (tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].freq.mem_freq)
					tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].freq.mem_freq;
			}

			// cpu clock fixed rate
			if (tcc_freq_limit_table[TCC_FREQ_LIMIT_TV].usecount)
				tcc_freq_curr_limit_table.cpu_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_TV].freq.cpu_freq;
		}

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
		if (tcc_freq_curr_limit_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX) {
			if (tcc_cpufreq_is_limit_overclock_status())
				tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;
		}
#endif
		tcc_cpufreq_set_clock_table(&tcc_freq_curr_limit_table);
	}
#endif
	return 0;
}
EXPORT_SYMBOL(tcc_cpufreq_set_limit_table);

static int tcc_cpufreq_target(struct cpufreq_policy *policy,
			      unsigned int target_freq,
			      unsigned int relation)
{
	unsigned int index, i, j, limit_tbl_flag;
	struct cpufreq_freqs freqs;
	int ret = 0;
	cpufreq_verify_within_limits(policy, policy->cpuinfo.min_freq,
		policy->cpuinfo.max_freq);

	if (target_freq < policy->cpuinfo.min_freq)
		target_freq = policy->cpuinfo.min_freq;
	if (target_freq < policy->min)
		target_freq = policy->min;

	if (tcc_freq_limit_table[TCC_FREQ_LIMIT_FB].usecount == 0) {
		if (policy->cur < 72000 && target_freq >= 364500)
			target_freq = 72000; //144000;
//		else if (policy->cur < 90000 && target_freq >= 364500)
//			target_freq = 90000;
//		else if (policy->cur < 108000 && target_freq >= 364500)
//			target_freq = 108000;
		else if (policy->cur < 126000 && target_freq >= 364500)
			target_freq = 126000;
		else if (policy->cur < 144000 && target_freq >= 364500)
			target_freq = 144000;
		else if (policy->cur < 294000 && target_freq >= 364500)
			target_freq = 294000;
		else if (policy->cur < 364500 && target_freq >= 364500)
			target_freq = 364500;
	}

	if (cpufreq_frequency_table_target(policy, tcc_cpufreq_table,
					   target_freq, relation, &index)) {
		return -EINVAL;
	}

	memcpy(&tcc_freq_curr_limit_table, &(gtClockLimitTable[index]), sizeof(struct tcc_freq_table_t));
	tcc_freq_curr_target_cpufreq = tcc_freq_curr_limit_table.cpu_freq;

	limit_tbl_flag = 0;
	for (i=0 ; i<TCC_FREQ_LIMIT_MAX ; i++) {
		if (tcc_freq_limit_table[i].usecount > 0) {
			if (tcc_freq_limit_table[i].freq.cpu_freq > tcc_freq_curr_limit_table.cpu_freq)
				tcc_freq_curr_limit_table.cpu_freq = tcc_freq_limit_table[i].freq.cpu_freq;
			if (tcc_freq_limit_table[i].freq.ddi_freq > tcc_freq_curr_limit_table.ddi_freq)
				tcc_freq_curr_limit_table.ddi_freq = tcc_freq_limit_table[i].freq.ddi_freq;
			if (tcc_freq_limit_table[i].freq.mem_freq > tcc_freq_curr_limit_table.mem_freq)
				tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[i].freq.mem_freq;
			if (tcc_freq_limit_table[i].freq.gpu_freq > tcc_freq_curr_limit_table.gpu_freq)
				tcc_freq_curr_limit_table.gpu_freq = tcc_freq_limit_table[i].freq.gpu_freq;
			if (tcc_freq_limit_table[i].freq.io_freq > tcc_freq_curr_limit_table.io_freq)
				tcc_freq_curr_limit_table.io_freq = tcc_freq_limit_table[i].freq.io_freq;
			if (tcc_freq_limit_table[i].freq.vbus_freq > tcc_freq_curr_limit_table.vbus_freq)
				tcc_freq_curr_limit_table.vbus_freq = tcc_freq_limit_table[i].freq.vbus_freq;
			if (tcc_freq_limit_table[i].freq.vcod_freq > tcc_freq_curr_limit_table.vcod_freq)
				tcc_freq_curr_limit_table.vcod_freq = tcc_freq_limit_table[i].freq.vcod_freq;
			if (tcc_freq_limit_table[i].freq.smu_freq > tcc_freq_curr_limit_table.smu_freq)
				tcc_freq_curr_limit_table.smu_freq = tcc_freq_limit_table[i].freq.smu_freq;

			limit_tbl_flag |= (1<<i);
		}
	}
	tcc_limitclocktbl_flag = limit_tbl_flag;

	if (cpufreq_is_performace_governor() == 0) {
		// memory clock fixed rate
		if (tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].usecount && tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].freq.mem_freq)
			tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_HDMI].freq.mem_freq;
		else if (tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].usecount) {
			if (tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].usecount && tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].freq.mem_freq)
				tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_VPU_ENC].freq.mem_freq;
			else if (tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].freq.mem_freq)
				tcc_freq_curr_limit_table.mem_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_CAMERA].freq.mem_freq;
		}

		// cpu clock fixed rate
		if (tcc_freq_limit_table[TCC_FREQ_LIMIT_TV].usecount)
			tcc_freq_curr_limit_table.cpu_freq = tcc_freq_limit_table[TCC_FREQ_LIMIT_TV].freq.cpu_freq;
	}

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	if (tcc_freq_curr_limit_table.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX) {
		if (tcc_cpufreq_is_limit_overclock_status())
			tcc_freq_curr_limit_table.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;
	}
#endif

	freqs.old = policy->cur;
	freqs.new = tcc_freq_curr_limit_table.cpu_freq;
	freqs.cpu = 0;

#ifdef CONFIG_COMPASS_CPU_ADJUSTER
	printk("New frequency is %d\n", tcc_freq_curr_limit_table.cpu_freq);
	switch (freqs.new)
	{
		case 720000:
		{
#if defined(CONFIG_TCC_CLK_720_360)
			j = 0;
#else
			j = 1;
#endif
		}
		break;

		case 600000:
		{
			j = 2;
		}
		break;

		case 500000:
		{
			j = 3;
		}
		break;

		default:
		{
			j = 2;
		}
		break;
	}
#endif

#if 0	// for change the VCORE DCDC in TCC9200/9201 demo board
	if (freqs.old <= 500000 && freqs.new > 500000)
		*(volatile unsigned long *)0xF01020C0 |= 0x01000000;
	else if (freqs.old > 500000 && freqs.new <= 500000)
		*(volatile unsigned long *)0xF01020C0 &= ~(0x01000000);
#endif

	cpufreq_notify_transition(&freqs, CPUFREQ_PRECHANGE);
#ifdef CONFIG_REGULATOR
	if (vdd_core == NULL) {
		vdd_core = regulator_get(NULL, "vdd_core");
		if (IS_ERR(vdd_core)) {
			pr_warning("cpufreq: failed to obtain vdd_core\n");
			vdd_core = NULL;
		}
	}
#endif

	pr_debug("cpufreq: changing clk to %u; target = %u, oldfreq = %u, mem = %u, mask = 0x%x\n",
		freqs.new, target_freq, freqs.old, tcc_freq_curr_limit_table.mem_freq, limit_tbl_flag);

#ifdef CONFIG_COMPASS_CPU_ADJUSTER
	ret = tcc_cpufreq_set_clock_table(&gtPerformaceClockLimitTable[j]);
#else
	ret = tcc_cpufreq_set_clock_table(&gtPerformaceClockLimitTable);
#endif
	ret = tcc_cpufreq_set_clock_table(&tcc_freq_curr_limit_table);

	startup_cpufreq = 1;

	cpufreq_notify_transition(&freqs, CPUFREQ_POSTCHANGE);

	return ret;
}

static int tcc_cpufreq_verify(struct cpufreq_policy *policy)
{
	if (policy->cpu != 0)
		return -EINVAL;

	return cpufreq_frequency_table_verify(policy, tcc_cpufreq_table);
}

static int tcc_cpufreq_suspend(struct cpufreq_policy *policy, pm_message_t pmsg)
{
	unsigned int memory_clock;
	struct tcc_freq_table_t *freqs = &gtClockLimitTable[0];

#ifdef CONFIG_DRAM_DDR2		// keep resume/suspend bug on samsung ddr2
	memory_clock = 166000;
#else
	memory_clock = freqs->mem_freq;
#endif
	clk_set_rate(mem_clk, memory_clock * 1000);		

	/* Sets minimum CPU frequency and voltage when suspend */
	clk_set_rate(pll0_clk, tcc_cpufreq_get_pll_table(freqs->cpu_freq) * 1000);
	clk_set_rate(cpu_clk, freqs->cpu_freq * 1000);
	clk_set_rate(io_clk, freqs->io_freq);	
//	clk_set_rate(smu_clk, freqs->smu_freq);
	clk_set_rate(ddi_clk, freqs->ddi_freq);
	clk_set_rate(gpu_clk, freqs->gpu_freq);

#if defined(CONFIG_REGULATOR)
	regulator_suspend_prepare(PM_SUSPEND_MEM);
#endif
	return 0;
}

static int tcc_cpufreq_resume(struct cpufreq_policy *policy)
{
	struct tcc_freq_table_t freqs;
	int ret;

	memcpy(&freqs, &gtClockLimitTable[NUM_FREQS - 1], sizeof(struct tcc_freq_table_t));

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	if (freqs.cpu_freq > TCC_CPU_FREQ_NORMAL_MAX)
		freqs.cpu_freq = TCC_CPU_FREQ_NORMAL_MAX;
#endif

#if defined(CONFIG_DRAM_MDDR)
	ret = tcc_cpufreq_set_voltage(tcc_cpufreq_get_voltage_by_cpufreq(freqs.cpu_freq));
	if (ret != 0) {
		pr_err("cpufreq: regulator_set_voltage failed\n");
		return -1;
	}

	clk_set_rate(pll0_clk, tcc_cpufreq_get_pll_table(freqs.cpu_freq) * 1000);
	clk_set_rate(cpu_clk, freqs.cpu_freq * 1000);
	clk_set_rate(mem_clk, freqs.mem_freq * 1000);
#elif defined(CONFIG_DRAM_DDR2)
	if (freqs.mem_freq >= 250000)
		freqs.cpu_freq = freqs.mem_freq*2;
	
	ret = tcc_cpufreq_set_voltage(tcc_cpufreq_get_voltage_by_cpufreq(freqs.cpu_freq));
	if (ret != 0) {
		pr_err("cpufreq: regulator_set_voltage failed\n");
		return -1;
	}
	
	clk_set_rate(mem_clk, freqs.mem_freq * 1000);
	if (freqs.mem_freq < 250000)
		clk_set_rate(pll0_clk, tcc_cpufreq_get_pll_table(freqs.cpu_freq) * 1000);
	clk_set_rate(cpu_clk, freqs.cpu_freq * 1000);
#else
#error
#endif
	clk_set_rate(io_clk, freqs.io_freq);
//	clk_set_rate(smu_clk, freqs.smu_freq);
	clk_set_rate(ddi_clk, freqs.ddi_freq);
	clk_set_rate(gpu_clk, freqs.gpu_freq);

	memcpy(&tcc_freq_old_table, &freqs, sizeof(struct tcc_freq_table_t));
	return 0;
}

static int __init tcc_cpufreq_init(struct cpufreq_policy *policy)
{
	int i;

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	INIT_WORK(&cpufreq_work, cpufreq_work_func);
#endif

	if (policy->cpu != 0)
		return -EINVAL;

	pll0_clk = clk_get(NULL, "pll0");
	if (IS_ERR(pll0_clk))
		return PTR_ERR(pll0_clk);
	cpu_clk = clk_get(NULL, "cpu");
	if (IS_ERR(cpu_clk))
		return PTR_ERR(cpu_clk);
	io_clk = clk_get(NULL, "iobus");
	if (IS_ERR(io_clk))
		return PTR_ERR(io_clk);	
	smu_clk = clk_get(NULL, "smu");
	if (IS_ERR(smu_clk))
		return PTR_ERR(smu_clk);	
	mem_clk = clk_get(NULL, "membus");
	if (IS_ERR(mem_clk))
		return PTR_ERR(mem_clk);
	ddi_clk = clk_get(NULL, "ddi");
	if (IS_ERR(ddi_clk))
		return PTR_ERR(ddi_clk);
	gpu_clk = clk_get(NULL, "gpu");
		if (IS_ERR(gpu_clk))
			return PTR_ERR(gpu_clk);
	vcod_clk = clk_get(NULL, "vcore");
	if (IS_ERR(vcod_clk))
		return PTR_ERR(vcod_clk);
	vbus_clk = clk_get(NULL, "vbus");
		if (IS_ERR(vbus_clk))
			return PTR_ERR(vbus_clk);

	for (i = 0; i < NUM_FREQS; i++) {
		tcc_cpufreq_table[i].index = i;
		tcc_cpufreq_table[i].frequency = gtClockLimitTable[i].cpu_freq;
	}
	tcc_cpufreq_table[i].frequency = CPUFREQ_TABLE_END;

	policy->cur = policy->min = policy->max = clk_get_rate(cpu_clk);
	policy->cpuinfo.min_freq = tcc_cpufreq_table[0].frequency;
	policy->cpuinfo.max_freq = tcc_cpufreq_table[i - 1].frequency;
	policy->cpuinfo.transition_latency = 
		TCC_TRANSITION_LATENCY * NSEC_PER_USEC;

	cpufreq_frequency_table_cpuinfo(policy, tcc_cpufreq_table);

#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
    init_timer(&timer_overclock);
    timer_overclock.data = 0;
    timer_overclock.function = overclock_timer_func;
    timer_overclock.expires = jiffies + msecs_to_jiffies(OVERCLOCK_TIMER_TICK);	// 1 sec.
    add_timer(&timer_overclock);
#endif

	printk(KERN_INFO "TCC cpufreq driver initialized\n");
	return 0;
}

static struct cpufreq_driver tcc_cpufreq_driver = {
	.name	= "tcc",
	.owner	= THIS_MODULE,
	.flags	= CPUFREQ_STICKY | CPUFREQ_CONST_LOOPS,
	.init	= tcc_cpufreq_init,
	.verify	= tcc_cpufreq_verify,
	.target	= tcc_cpufreq_target,
	.get	= tcc_cpufreq_get,
	.suspend = tcc_cpufreq_suspend,
	.resume	= tcc_cpufreq_resume,
};

static int __init tcc_cpufreq_register(void)
{
#if defined(CONFIG_CPU_OVERCLOCKING_1GHZ)
	cpufreq_wq = create_singlethread_workqueue("cpufreq_wq");
	if (!cpufreq_wq)
		return -ENOMEM;
#endif

	return cpufreq_register_driver(&tcc_cpufreq_driver);
}

static void __exit tcc_cpufreq_exit(void)
{
	cpufreq_unregister_driver(&tcc_cpufreq_driver);
}

MODULE_AUTHOR("Telechips, Inc.");
MODULE_DESCRIPTION("CPU frequency scaling driver for TCC92xx");

//late_initcall(tcc_cpufreq_register);
module_init(tcc_cpufreq_register);
module_exit(tcc_cpufreq_exit);
