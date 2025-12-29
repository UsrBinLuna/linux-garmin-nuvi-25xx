/*
 * linux/drivers/sound/soc/tcc/tcc_board_leo.c
 * 
 * Author:  <marco.liu@garmin.com>
 * Created:     May 10, 2010
 * Description: SoC audio for LEO 
 * Refernece: sound/soc/omap/n810.c 
 * Copyright (C) 2009-2010 Garmin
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
 *
 */

#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/soundcard.h>
#include <linux/clk.h>
#include <linux/cdev.h>
#include <linux/gpio.h>
#include <linux/delay.h>

#include <sound/core.h>
#include <sound/pcm.h>
#include <sound/soc.h>
#include <sound/soc-dapm.h>

#include <asm/mach-types.h>
#include <mach/board-tccleo.h>
#include <mach/io.h>
#include <asm/io.h>
#include <linux/interrupt.h>
#include <linux/input.h>
#include <linux/garmin_info.h>

#include "../codecs/tlv320aic3254.h"
#include "tcc-pcm.h"
#include "tcc-i2s.h"

#define LEO_DEBUG 0
#if LEO_DEBUG
#define dbg(format, arg...) printk("snd-soc-leo (%s:%d): " format "\n", __FUNCTION__, __LINE__, ## arg)
#define FN_IN dbg("Entry")
#define FN_OUT(x) dbg("Exit")
#define K_OUT(x)
#else
#define dbg(format, arg...)
#define FN_IN
#define FN_OUT(x)
#define K_IN
#define K_OUT(x)
#endif

#define TCC_ENABLE_BIT(X) (1 << (X))
#define IRQ_HP      INT_EI6

struct snd_soc_codec *leo_codec;

static int leo_linein_func = 0;
static int leo_mic_func = 0;
static int leo_hp_jack_state = 0;
static bool turn_on_amp = false;
static bool turn_on_hp_switcher = false;
static int audio_in_vol_index = 5; // default is 50%
int c_id = 1; // default is 1(TWN), 5 means EU

/* Store event flag */
static int spk_event = 0;
static int hp_event = 0;
static void leo_hp_detect_work_proc(struct work_struct *work);

static DECLARE_DELAYED_WORK(leo_hp_detect_work,
		leo_hp_detect_work_proc);

static void spk_amp_enable(void);
static void spk_amp_disable(void);
static void hp_amp_enable(void);
static void hp_amp_disable(void);
static void hp_mute_enable(void);
static void hp_mute_disable(void);
static void spk_mute_enable(void);
static void spk_mute_disable(void);
static void audio_in_hp_vol_scale_mapping(void);
static void audio_in_spk_vol_scale_mapping(void);
static void hp_switcher_enable(void);
static void hp_switcher_disable(void);
static void spk_vol_scale_mapping(void);

/* Audio in, mute left channel, mute right channel sysfs */
char audio_in[1] = "0";  // default is disable
char left_channel_mute[1] = "0";  // default is disable
char right_channel_mute[1] = "0";  // default is disable
char speaker_amp[1] = "1";  // default is enable
char sco_flag[1] = "0"; // default is disable
int hf_flag = 0; // default is disable

ssize_t show_audio_in_control(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_audio_in_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);
ssize_t show_left_channel_mute_control(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_left_channel_mute_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);
ssize_t show_right_channel_mute_control(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_right_channel_mute_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);
ssize_t show_audio_in_vol(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_audio_in_vol(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);
ssize_t show_speaker_amp_control(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_speaker_amp_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);
ssize_t show_sco_status(struct device *dev, struct device_attribute *attr, char *buf);
ssize_t store_sco_status(struct device *dev, struct device_attribute *attr, const char *buf, size_t size);

static struct device_attribute audio_in_control = {
    .attr = {
        .name = "audio_in_control",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_audio_in_control,
    .store = &store_audio_in_control,
};

static struct device_attribute left_channel_mute_control = {
    .attr = {
        .name = "left_channel_mute_control",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_left_channel_mute_control,
    .store = &store_left_channel_mute_control,
};

static struct device_attribute right_channel_mute_control = {
    .attr = {
        .name = "right_channel_mute_control",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_right_channel_mute_control,
    .store = &store_right_channel_mute_control,
};

static struct device_attribute audio_in_vol = {
    .attr = {
        .name = "audio_in_vol",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_audio_in_vol,
    .store = &store_audio_in_vol,
};

static struct device_attribute speaker_amp_control = {
    .attr = {
        .name = "speaker_amp_control",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_speaker_amp_control,
    .store = &store_speaker_amp_control,
};

static struct device_attribute sco_status = {
    .attr = {
        .name = "sco_status",
        .mode = S_IRUGO | S_IWUGO,
        .owner = THIS_MODULE
    },
    .show = &show_sco_status,
    .store = &store_sco_status,
};

ssize_t show_audio_in_control(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    count += sprintf(buf, audio_in);
    buf[count++] = '\n';
    buf[count++] = '\0';

    return count;
}

ssize_t store_audio_in_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "1", 1) == 0)
    {
	strncpy(audio_in, "1", 1);

	/* Set flag */
	leo_linein_func = 1;

	/* Set LMICPGA/RMICPGA to 0dB */
	value = 0x80;
	snd_soc_write(leo_codec, RMICPGA_VOL_CTRL, value);
	value = 0x80;
	snd_soc_write(leo_codec, LMICPGA_VOL_CTRL, value);

	/* Set MAL/MAR route to HPL/HPR and LOL/LOR */
	value = snd_soc_read(leo_codec, HPL_ROUTE_CTL);
	value |= 0x02;
	snd_soc_write(leo_codec, HPL_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, HPR_ROUTE_CTL);
	value |= 0x02;
	snd_soc_write(leo_codec, HPR_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, LOL_ROUTE_CTL);
	value |= 0x02;
	snd_soc_write(leo_codec, LOL_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, LOR_ROUTE_CTL);
	value |= 0x02;
	snd_soc_write(leo_codec, LOR_ROUTE_CTL, value);

	/* Power on MAL/MAR */
	value = snd_soc_read(leo_codec, OUT_PWR_CTL);
	value |= 0x03;
	snd_soc_write(leo_codec, OUT_PWR_CTL, value);

	/* Turn on audio in function (line_in_2) */
	value = snd_soc_read(leo_codec, LMICPGA_PIN_CFG);
	value |= 0x20;
	snd_soc_write(leo_codec, LMICPGA_PIN_CFG, value);
	value = snd_soc_read(leo_codec, RMICPGA_PIN_CFG);
	value |= 0x20;
	snd_soc_write(leo_codec, RMICPGA_PIN_CFG, value);
	value = snd_soc_read(leo_codec, RMICPGA_NIN_CFG);
	value |= 0x02;
	snd_soc_write(leo_codec, RMICPGA_NIN_CFG, value);
	value = snd_soc_read(leo_codec, LMICPGA_NIN_CFG);
	value |= 0x02;
	snd_soc_write(leo_codec, LMICPGA_NIN_CFG, value);

	if (leo_output_func == LEO_OUTPUT_HP)
	{
		if (hp_event == 0)
		{
			/* Unmute HPL/HPR */
			hp_mute_disable();
		}
	}
	else
	{
		if (spk_event == 0)
		{
			/* Unmute LOL/LOR */
			spk_mute_disable();
		}
	}
    }
    else
    {
	strncpy(audio_in, "0", 1);

	/* Unset flag */
	leo_linein_func = 0;

	/* Set RMICPGA to 4dB as default */
	value = 0x08;
	snd_soc_write(leo_codec, RMICPGA_VOL_CTRL, value);

	/* Unset MAL/MAR route to HPL/HPR and LOL/LOR */
	value = snd_soc_read(leo_codec, HPL_ROUTE_CTL);
	value &= 0xFD;
	snd_soc_write(leo_codec, HPL_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, HPR_ROUTE_CTL);
	value &= 0xFD;
	snd_soc_write(leo_codec, HPR_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, LOL_ROUTE_CTL);
	value &= 0xFD;
	snd_soc_write(leo_codec, LOL_ROUTE_CTL, value);
	value = snd_soc_read(leo_codec, LOR_ROUTE_CTL);
	value &= 0xFD;
	snd_soc_write(leo_codec, LOR_ROUTE_CTL, value);

	/* Power off MAL/MAR */
	value = snd_soc_read(leo_codec, OUT_PWR_CTL);
	value &= 0x3C;
	snd_soc_write(leo_codec, OUT_PWR_CTL, value);

	/* Turn off audio in function (line_in_2) */
	value = snd_soc_read(leo_codec, LMICPGA_PIN_CFG);
	value &= 0xCF;
	snd_soc_write(leo_codec, LMICPGA_PIN_CFG, value);
	value = snd_soc_read(leo_codec, RMICPGA_PIN_CFG);
	value &= 0xCF;
	snd_soc_write(leo_codec, RMICPGA_PIN_CFG, value);
	value = snd_soc_read(leo_codec, RMICPGA_NIN_CFG);
	value &= 0xFC;
	snd_soc_write(leo_codec, RMICPGA_NIN_CFG, value);
	value = snd_soc_read(leo_codec, LMICPGA_NIN_CFG);
	value &= 0xFC;
	snd_soc_write(leo_codec, LMICPGA_NIN_CFG, value);

	if (leo_output_func == LEO_OUTPUT_SPK)
	{
		if (spk_event == 0)
		{
			/* Mute LOL/LOR */
			spk_mute_enable();
		}
	}
	else
	{
		if (hp_event == 0)
		{
			/* Mute HPL/HPR */
			hp_mute_enable();
		}
	}
    }

    return size;
}

ssize_t show_left_channel_mute_control(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    count += sprintf(buf, left_channel_mute);
    buf[count++] = '\n';
    buf[count++] = '\0';

    return count;
}

ssize_t store_left_channel_mute_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "1", 1) == 0)
    {
	strncpy(left_channel_mute, "1", 1);

	/* Mute left channel */
	value = snd_soc_read(leo_codec, LOL_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, LOL_GAIN, value);
        /* Disable left amplifier */
        gpio_set_value(GPIO_nAMP_SHDN, 0);
    }
    else
    {
	strncpy(left_channel_mute, "0", 1);
	/* Unmute left channel */
	value = snd_soc_read(leo_codec, LOL_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, LOL_GAIN, value);
        /* Enable left amplifier */
        gpio_set_value(GPIO_nAMP_SHDN, 1);
    }

    return size;
}

ssize_t show_right_channel_mute_control(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    count += sprintf(buf, right_channel_mute);
    buf[count++] = '\n';
    buf[count++] = '\0';

    return count;
}

ssize_t store_right_channel_mute_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "1", 1) == 0)
    {
	strncpy(right_channel_mute, "1", 1);

	/* Mute right channel */
	value = snd_soc_read(leo_codec, LOR_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, LOR_GAIN, value);
        /* Disable right amplifier */
        gpio_set_value(GPIO_nAMP_SHDN1, 0);
    }
    else
    {
	strncpy(right_channel_mute, "0", 1);
	/* Unmute right channel */
	value = snd_soc_read(leo_codec, LOR_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, LOR_GAIN, value);
        /* Enable right amplifier */
        gpio_set_value(GPIO_nAMP_SHDN1, 1);
    }

    return size;
}

ssize_t show_audio_in_vol(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    switch (audio_in_vol_index)
    {
	case 0:
	    count += sprintf(buf, "0%\n");
	    break;
	case 1:
	    count += sprintf(buf, "10%\n");
	    break;
	case 2:
	    count += sprintf(buf, "20%\n");
	    break;
	case 3:
	    count += sprintf(buf, "30%\n");
	    break;
	case 4:
	    count += sprintf(buf, "40%\n");
	    break;
	case 5:
	    count += sprintf(buf, "50%\n");
	    break;
	case 6:
	    count += sprintf(buf, "60%\n");
	    break;
	case 7:
	    count += sprintf(buf, "70%\n");
	    break;
	case 8:
	    count += sprintf(buf, "80%\n");
	    break;
	case 9:
	    count += sprintf(buf, "90%\n");
	    break;
	case 10:
	    count += sprintf(buf, "100%\n");
	    break;
    }

    buf[count++] = '\0';

    return (count + 1);
}


ssize_t store_audio_in_vol(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "0", 1) == 0)
    {
	audio_in_vol_index = 0;
    }
    else if (strncmp(buf, "100", 3) == 0)
    {
	audio_in_vol_index = 10;
    }
    else if (strncmp(buf, "10", 2) == 0)
    {
	audio_in_vol_index = 1;
    }
    else if (strncmp(buf, "20", 2) == 0)
    {
	audio_in_vol_index = 2;
    }
    else if (strncmp(buf, "30", 2) == 0)
    {
	audio_in_vol_index = 3;
    }
    else if (strncmp(buf, "40", 2) == 0)
    {
	audio_in_vol_index = 4;
    }
    else if (strncmp(buf, "50", 2) == 0)
    {
	audio_in_vol_index = 5;
    }
    else if (strncmp(buf, "60", 2) == 0)
    {
	audio_in_vol_index = 6;
    }
    else if (strncmp(buf, "70", 2) == 0)
    {
	audio_in_vol_index = 7;
    }
    else if (strncmp(buf, "80", 2) == 0)
    {
	audio_in_vol_index = 8;
    }
    else if (strncmp(buf, "90", 2) == 0)
    {
	audio_in_vol_index = 9;
    }

    /* Mapping audio_in volume */
    if (leo_output_func == LEO_OUTPUT_HP)
    {
	audio_in_hp_vol_scale_mapping();
    }
    else
    {
	audio_in_spk_vol_scale_mapping();
    }

    return size;
}

ssize_t show_speaker_amp_control(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    count += sprintf(buf, speaker_amp);
    buf[count++] = '\n';
    buf[count++] = '\0';

    return count;
}

ssize_t store_speaker_amp_control(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "1", 1) == 0)
    {
        strncpy(speaker_amp, "1", 1);

        /* Enable speaker's amplifier */
        gpio_set_value(GPIO_nAMP_SHDN1, 1);
        gpio_set_value(GPIO_nAMP_SHDN, 1);
        mdelay(1);
    }
    else
    {
        strncpy(speaker_amp, "0", 1);

        /* Disable speaker's amplifier */
        gpio_set_value(GPIO_nAMP_SHDN1, 0);
        gpio_set_value(GPIO_nAMP_SHDN, 0);
        mdelay(1);
    }

    return size;
}

ssize_t show_sco_status(struct device *dev, struct device_attribute *attr, char *buf)
{
    ssize_t count;

    count = 0;

    count += sprintf(buf, sco_flag);
    buf[count++] = '\n';
    buf[count++] = '\0';

    return count;
}

ssize_t store_sco_status(struct device *dev, struct device_attribute *attr, const char *buf, size_t size)
{
    u8 value;

    if (strncmp(buf, "1", 1) == 0)
    {
        strncpy(sco_flag, "1", 1);
        hf_flag = 1;
    }
    else
    {
        strncpy(sco_flag, "0", 1);
        hf_flag = 0;
    }

    /* set BT speaker's volume */
    if (leo_output_func == LEO_OUTPUT_SPK)
    {
        spk_vol_scale_mapping();
    }

    return size;
}

static void enable_hp_interrupt(void)
{
	FN_IN;
	BITCSET(HwGPIOD->GPPD0, 0xC0000, 0x00000);
	gpio_direction_input(GPIO_HP_DETECT);                               // Port as Input
	//select GPIOD9 as EI6
	BITCSET(HwEINTSEL->EINTSEL1, HwEINTSEL1_EINT6_MASK, HwEINTSEL1_EINT6(SEL_GPIOD9)); //select EI6 as GPIOD9
	//Enable EI6
	BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_HP));      //0xF0401000 , set enable EI6 interrupt
	BITSET(HwPIC->SEL0, TCC_ENABLE_BIT(IRQ_HP));      //0xF0401018 , set EI6 as a nIRQ (0=FIQ)
	BITSET(HwPIC->POL0, TCC_ENABLE_BIT(IRQ_HP));    //0xF0401038 , set EI6 as 0=low-active
	BITCLR(HwPIC->MODE0, TCC_ENABLE_BIT(IRQ_HP));    //0xF0401060 , set EI6 act as 0=edge-triggered (1=level-triggered)
	BITCLR(HwPIC->MODEA0, TCC_ENABLE_BIT(IRQ_HP));    //0xF0401078 , set EI6 act as 0=single-edge-triggered (1=both-edge)
	BITSET(HwPIC->INTMSK0, TCC_ENABLE_BIT(IRQ_HP));   //0xF0401100 , set EI6 passes interrupt to IRQ or FIQ
	FN_OUT(0);

}

static void hp_switcher_enable(void)
{
	if (turn_on_hp_switcher == false)
	{
		/* Turn on nHP switcher */
		gpio_set_value(GPIO_nHP, 0);
		turn_on_hp_switcher = true;
	}
}

static void hp_switcher_disable(void)
{
	/* Turn off nHP switcher */
	gpio_set_value(GPIO_nHP, 1);
}

static void spk_amp_enable(void)
{
	u8 value;

	FN_IN;
	/* Power up amp, just trun on one time */
	if (turn_on_amp == false)
	{
		gpio_set_value(GPIO_nAMP_SHDN1,1);
		gpio_set_value(GPIO_nAMP_SHDN,1);
		mdelay(1);
		turn_on_amp = true;
	}

	FN_OUT(0);
}

static void spk_amp_disable(void)
{
	u8 value;

	FN_IN;
	/* Power off amp */
	gpio_set_value(GPIO_nAMP_SHDN1,0);
	gpio_set_value(GPIO_nAMP_SHDN,0);
	mdelay(1);
	FN_OUT(0);
}

static void spk_mute_enable(void)
{
	u8 value;

	/* Mute LOL/LOR */
	value = snd_soc_read(leo_codec, LOL_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, LOL_GAIN, value);
	value = snd_soc_read(leo_codec, LOR_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, LOR_GAIN, value);

	return;
}

static void spk_mute_disable(void)
{
	u8 value;

	/* Unmute LOL/LOR */
	value = snd_soc_read(leo_codec, LOL_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, LOL_GAIN, value);
	value = snd_soc_read(leo_codec, LOR_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, LOR_GAIN, value);

	return;
}

static int leo_spk_amp_event(struct snd_soc_dapm_widget *w, struct snd_kcontrol *k, int event)
{
	FN_IN;

	if (SND_SOC_DAPM_EVENT_ON(event))
	{
		msleep(60);
		spk_amp_enable();
		/* Unmute LOL/LOR */
		spk_mute_disable();
		/* Set spk event flag */
		spk_event = 1;
	}
	else
	{
		/* Unset spk event flag */
		spk_event = 0;
		/* Check line in function is enable or not */
		if (leo_linein_func == 0)
		{
			/* Mute LOL/LOR */
			spk_mute_enable();
		}
	}

	FN_OUT(0);
	return 0;
}

static void hp_amp_enable(void)
{
	u8 value;

	/* HP inside amplifier so we control its power */
	value = snd_soc_read(leo_codec, OUT_PWR_CTL);
	value |= 0x30;
	snd_soc_write(leo_codec, OUT_PWR_CTL, value);

	mdelay(1);

	return;
}

static void hp_amp_disable(void)
{
	u8 value;

	/* HP inside amplifier so we control its power */
	value = snd_soc_read(leo_codec, OUT_PWR_CTL);
	value &= 0x0F;
	snd_soc_write(leo_codec, OUT_PWR_CTL, value);

	mdelay(1);

	return;
}

static void hp_mute_enable(void)
{
	u8 value;

	/* Mute HPL/HPR */
	value = snd_soc_read(leo_codec, HPL_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, HPL_GAIN, value);
	value = snd_soc_read(leo_codec, HPR_GAIN);
	value |= 0x40;
	snd_soc_write(leo_codec, HPR_GAIN, value);

	return;
}

static void hp_mute_disable(void)
{
	u8 value;

	/* Unmute HPL/HPR */
	value = snd_soc_read(leo_codec, HPL_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, HPL_GAIN, value);
	value = snd_soc_read(leo_codec, HPR_GAIN);
	value &= 0x3F;
	snd_soc_write(leo_codec, HPR_GAIN, value);

	return;
}

static int leo_hp_power_event(struct snd_soc_dapm_widget *w, struct snd_kcontrol *k, int event)
{
	if (SND_SOC_DAPM_EVENT_ON(event))
	{
		msleep(35);
		hp_switcher_enable();
		/* Set hp event flag */
		hp_event = 1;
		hp_mute_disable();
	}
	else
	{
		/* Unset hp event flag */
		hp_event = 0;
		/* Check line in function is enable or not */
		if (leo_linein_func == 0)
		{
			hp_mute_enable();
		}
	}

	return 0;
}

static int leo_mute(struct snd_soc_dai *dai, int mute)
{
	if (mute)
	{
		/* Check line in function is enable or not */
		if (leo_linein_func == 0)
		{
			if (leo_output_func == LEO_OUTPUT_SPK)
			{
				spk_mute_enable();
			}
		}
	}
	else
	{
		/* Check line in function is enable or not */
		if (leo_linein_func == 0)
		{
			switch (leo_output_func)
			{
				case LEO_OUTPUT_SPK:
					spk_mute_disable();
					break;
				case LEO_OUTPUT_HP:
					hp_mute_disable();
					break;
			}
		}
	}

	return 0;
}

static void codec_enable(void)
{
	gpio_direction_output(GPIO_nCODEC_RST, 1);
	mdelay(1);

	return;
}

static void codec_disable(void)
{
	gpio_direction_output(GPIO_nCODEC_RST, 0);
	mdelay(1);

	return;
}

static void codec_clk_enable(void)
{
	/* Enable DAI clock and DAI controller clock */
	tca_ckc_pclk_enable(PERI_DAI, 1);
	tca_ckc_setiobus(RB_DAICDIFCONTROLLER, 1);
	/* Enable AUD clock and DMA controller clock */
	tca_ckc_pclk_enable(PERI_AUD, 1);
	tca_ckc_setiobus(RB_ADMACONTROLLER, 1);

	return;
}

static void codec_clk_disable(void)
{
	/* Enable DAI clock and DAI controller clock */
	tca_ckc_pclk_enable(PERI_DAI, 0);
	tca_ckc_setiobus(RB_DAICDIFCONTROLLER, 0);
	/* Enable AUD clock and DMA controller clock */
	tca_ckc_pclk_enable(PERI_AUD, 0);
	tca_ckc_setiobus(RB_ADMACONTROLLER, 0);

	return;
}

static void leo_ext_control(struct snd_soc_codec *codec)
{
	int spk = 0, hp = 0;

	switch (leo_output_func)
	{
		case LEO_OUTPUT_SPK:
			spk = 1;
			break;
		case LEO_OUTPUT_HP:
			hp = 1;
			break;
		default:
			break;
	}

	if(spk)
		snd_soc_dapm_enable_pin(codec, "Ext Spk");
	else
		snd_soc_dapm_disable_pin(codec, "Ext Spk");

	if(hp)
		snd_soc_dapm_enable_pin(codec, "Headphone Jack");
	else
		snd_soc_dapm_disable_pin(codec, "Headphone Jack");

	if (leo_linein_func)
		snd_soc_dapm_enable_pin(codec, "Line In");
	else
		snd_soc_dapm_disable_pin(codec, "Line In");

	if (leo_mic_func)
		snd_soc_dapm_enable_pin(codec, "Mic");
	else
		snd_soc_dapm_disable_pin(codec, "Mic");

	snd_soc_dapm_sync(codec);
	FN_OUT(0);
}

static void hp_vol_scale_mapping(void)
{
	snd_soc_write(leo_codec, LDAC_VOL, hp_vol_map[vol_index]);
	snd_soc_write(leo_codec, RDAC_VOL, hp_vol_map[vol_index]);

	return;
}

static void spk_vol_scale_mapping(void)
{
	if (c_id == 1) {
		if (hf_flag == 0) {
			/* TWN vol settings */
			snd_soc_write(leo_codec, LDAC_VOL, spk_vol_map_twn[vol_index]);
			snd_soc_write(leo_codec, RDAC_VOL, spk_vol_map_twn[vol_index]);
		} else {
			spk_mute_enable();
			/* BT TWN vol settings */
			snd_soc_write(leo_codec, LDAC_VOL, bt_spk_vol_map_twn[vol_index]);
			snd_soc_write(leo_codec, RDAC_VOL, bt_spk_vol_map_twn[vol_index]);
			spk_mute_disable();
		}
	} else if (c_id == 5) {
		if (hf_flag == 0) {
			/* EU vol settings */
			snd_soc_write(leo_codec, LDAC_VOL, spk_vol_map_eu[vol_index]);
			snd_soc_write(leo_codec, RDAC_VOL, spk_vol_map_eu[vol_index]);
		} else {
			spk_mute_enable();
			/* BT EU vol settings */
			snd_soc_write(leo_codec, LDAC_VOL, bt_spk_vol_map_eu[vol_index]);
			snd_soc_write(leo_codec, RDAC_VOL, bt_spk_vol_map_eu[vol_index]);
			spk_mute_disable();
		}
	}

	return;
}

static void audio_in_hp_vol_scale_mapping(void)
{
	snd_soc_write(leo_codec, MAL_VOL, audio_in_hp_vol_map[audio_in_vol_index]);
	snd_soc_write(leo_codec, MAR_VOL, audio_in_hp_vol_map[audio_in_vol_index]);

	return;
}

static void audio_in_spk_vol_scale_mapping(void)
{
	snd_soc_write(leo_codec, MAL_VOL, audio_in_spk_vol_map[audio_in_vol_index]);
	snd_soc_write(leo_codec, MAR_VOL, audio_in_spk_vol_map[audio_in_vol_index]);

	return;
}

static irqreturn_t hp_detect_isr(int irq, void *dev_id)
{
	FN_IN;

	/* Disable IRQ and delay processing for 100 ms to debounce */
	BITCLR(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_HP));      //0xF0401000 ,  disable EI6 interrupt

	if (!delayed_work_pending(&leo_hp_detect_work)) {
		schedule_delayed_work(&leo_hp_detect_work,
			msecs_to_jiffies(100));
	}

	FN_OUT(0);

	return IRQ_HANDLED;
}

static void leo_hp_detect_work_proc(struct work_struct *work)
{
	FN_IN;

	/*
	* Process HP detect in the following order:
	* 1. Enable IRQ
	* 2. Read state
	* 3. Send input event
	* That way if the signal is still noisy when we read the state we
	* should get another interrupt to let us get the correct value.
	*/

	BITSET(HwPIC->IEN0, TCC_ENABLE_BIT(IRQ_HP));      //0xF0401000 , set enable EI6 interrupt
	leo_hp_jack_state = gpio_get_value(GPIO_HP_DETECT);
	if(leo_hp_jack_state)
	{
		leo_output_func = LEO_OUTPUT_HP;
		/* Check line in function is enable or not */
		if (leo_linein_func == 1)
		{
			hp_switcher_enable();
			hp_mute_disable();
			spk_mute_enable();
			/* Start to scale volume to fit audio_in headphone */
			audio_in_hp_vol_scale_mapping();
		}

		/* Start to scale volume to fit headphone */
		hp_vol_scale_mapping();
	}
	else
	{
		leo_output_func = LEO_OUTPUT_SPK;
		/* Check line in function is enable or not */
		if (leo_linein_func == 1)
		{
			spk_amp_enable();
			spk_mute_disable();
			/* Start to scale volume to fit audio_in speaker */
			audio_in_spk_vol_scale_mapping();
		}

		/* Start to scale volume to fit speaker */
		spk_vol_scale_mapping();
	}

	leo_ext_control(leo_codec);

	FN_OUT(0);
}
/*

*/
static int leo_hw_params(struct snd_pcm_substream *substream,
			      struct snd_pcm_hw_params *params)
{
	struct snd_soc_pcm_runtime *rtd = substream->private_data;
	struct snd_soc_dai *codec_dai = rtd->dai->codec_dai;
	struct snd_soc_dai *cpu_dai = rtd->dai->cpu_dai;
        unsigned int clk = 0;
        int ret = 0;

	switch (params_rate(params)) {
	case 8000:
		clk = 2048000;
		break;
	case 11000:
	case 11025:
		clk = 2822400;
		break;
	case 12000:
		clk = 3072000;
		break;
	case 16000:
		clk = 4096000;
		break;
	case 22000:
	case 22050:
		clk = 5644800;
		break;
	case 24000:
		clk = 6144000;
		break;
	case 32000:
		clk = 8192000;
		break;
	case 44100:
                clk = 11289600;
                break;
	case 48000:
		clk = 12288000;
		break;
        }

        /* set codec DAI configuration */
        ret = snd_soc_dai_set_fmt(codec_dai, SND_SOC_DAIFMT_I2S |
                SND_SOC_DAIFMT_NB_NF | SND_SOC_DAIFMT_CBS_CFS);
        if (ret < 0)
                return ret;

        /* set cpu DAI configuration */
        ret = snd_soc_dai_set_fmt(cpu_dai, SND_SOC_DAIFMT_I2S |
                SND_SOC_DAIFMT_NB_NF | SND_SOC_DAIFMT_CBS_CFS);
        if (ret < 0)
                return ret;

        /* set the codec system clock for DAC and ADC */
	ret = codec_dai->ops.set_sysclk(codec_dai, 0, clk,
					    SND_SOC_CLOCK_IN);
        if (ret < 0)
                return ret;

        /* set the I2S system clock as input (unused) */
        ret = snd_soc_dai_set_sysclk(cpu_dai, 0, 0, SND_SOC_CLOCK_IN);

	return ret;
}

static int leo_startup(struct snd_pcm_substream *substream)
{
	codec_clk_enable();

	return 0;
}

static void leo_shutdown(void)
{
	spk_mute_enable();
	hp_mute_enable();
	spk_amp_disable();
	hp_amp_disable();
	hp_switcher_disable();
	codec_disable();
}

static int leo_prepare(struct snd_pcm_substream *substream)
{
	struct snd_soc_pcm_runtime *rtd = substream->private_data;
	struct snd_soc_codec *codec = rtd->socdev->codec;

	leo_ext_control(codec);

	/* Turn on amplifiers when a new pcm start if codec is still on */
	leo_mute(&tlv320aic3254_dai, 0);

	return 0;
}

static int leo_hw_free(struct snd_pcm_substream *substream)
{
	return 0;
}

static struct snd_soc_ops leo_ops = {
	.startup = leo_startup,
	.hw_params = leo_hw_params,
	.hw_free = leo_hw_free,
	//.prepare = leo_prepare,
};

static const struct snd_soc_dapm_widget aic3254_dapm_widgets[] = {
	SND_SOC_DAPM_HP("Headphone Jack", leo_hp_power_event),
	SND_SOC_DAPM_LINE("Line In", NULL),
	SND_SOC_DAPM_SPK("Ext Spk", leo_spk_amp_event),
	SND_SOC_DAPM_MIC("Mic", NULL),
};

static const struct snd_soc_dapm_route leo_aic3254_audio_routes[] = {
	/* Headphone connected to HPLOUT, HPROUT */
	{"Headphone Jack", NULL, "HPL"},
	{"Headphone Jack", NULL, "HPR"},

	/* Line Out connected to LOLOUT, LOROUT */
	{"Ext Spk", NULL, "LOL"},
	{"Ext Spk", NULL, "LOR"},

	/* Line In connected to IN2_L, IN2_R */
	{"IN2_L", NULL, "Line In"},
	{"IN2_R", NULL, "Line In"},

	/* Mic connected to IN1_L, IN1_R */
	{"IN1_L", NULL, "Mic"},
	{"IN1_R", NULL, "Mic"},
};

#define LEO_AIC3254_DAPM_ROUTE_NUM (sizeof(leo_aic3254_audio_routes)/sizeof(struct snd_soc_dapm_route))
static const char *output_function[] = {"Off", "Speaker", "Headphone"};
static const char *line_in_function[] = {"Off", "On"};
static const char *mic_function[] = {"Off", "On"};
static const char *jack_state[] = {"Removed", "Inserted"};
static const struct soc_enum leo_enum[] = {
	SOC_ENUM_SINGLE_EXT(ARRAY_SIZE(output_function), output_function),
	SOC_ENUM_SINGLE_EXT(ARRAY_SIZE(line_in_function), line_in_function),
	SOC_ENUM_SINGLE_EXT(ARRAY_SIZE(mic_function), mic_function),
	SOC_ENUM_SINGLE_EXT(ARRAY_SIZE(jack_state), jack_state),
};

static int leo_get_output(struct snd_kcontrol *kcontrol,
			struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = leo_output_func;

	return 0;
}

static int leo_set_output(struct snd_kcontrol *kcontrol,
			struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_codec *codec =  snd_kcontrol_chip(kcontrol);
	struct snd_soc_dai *codec_dai = codec->dai;

	if (leo_output_func == ucontrol->value.integer.value[0])
		return 0;

	/* Shutdown amplifier and mute before changing output */
	leo_mute(codec_dai, 1);
	leo_output_func = ucontrol->value.integer.value[0];
	leo_ext_control(codec);

	/* Configure suitable output path */
	if (leo_output_func == LEO_OUTPUT_SPK)
	{
		snd_soc_write(codec, LOL_ROUTE_CTL, 0x0A);
		snd_soc_write(codec, LOR_ROUTE_CTL, 0x0A);
	}
	else if (leo_output_func == LEO_OUTPUT_HP)
	{
		snd_soc_write(codec, HPL_ROUTE_CTL, 0x0A);
		snd_soc_write(codec, HPR_ROUTE_CTL, 0x0A);
	}

	/* Unmute */
	leo_mute(codec_dai, 0);

	return 1;
}

static int leo_get_line_in(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = leo_linein_func;

	return 0;
}

static int leo_set_line_in(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_codec *codec =  snd_kcontrol_chip(kcontrol);

	if (leo_linein_func == ucontrol->value.integer.value[0])
		return 0;

	leo_linein_func = ucontrol->value.integer.value[0];
	leo_ext_control(codec);

	return 1;
}

static int leo_get_mic(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = leo_mic_func;

	return 0;
}

static int leo_set_mic(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	struct snd_soc_codec *codec =  snd_kcontrol_chip(kcontrol);

	if (leo_mic_func == ucontrol->value.integer.value[0])
		return 0;

	leo_mic_func = ucontrol->value.integer.value[0];
	leo_ext_control(codec);

	return 1;
}

static int leo_get_hp_jack_state(struct snd_kcontrol *kcontrol,
			 struct snd_ctl_elem_value *ucontrol)
{
	ucontrol->value.integer.value[0] = leo_hp_jack_state;

	return 0;
}

static const struct snd_kcontrol_new aic33_leo_controls[] = {
	SOC_ENUM_EXT("Output Function", leo_enum[0],
		     leo_get_output, leo_set_output),
	SOC_ENUM_EXT("Line In Function", leo_enum[1],
		     leo_get_line_in, leo_set_line_in),
	SOC_ENUM_EXT("Mic Function", leo_enum[2],
		     leo_get_mic, leo_set_mic),
	SOC_ENUM_EXT("Headphone Jack State", leo_enum[3],
		     leo_get_hp_jack_state, NULL),
};

static int leo_aic3254_init(struct snd_soc_codec *codec)
{
	int i; 
	int err;

	/* Use global variable */
	leo_codec = codec;

	for (i = 0; i < ARRAY_SIZE(aic33_leo_controls); i++) {
		err = snd_ctl_add(codec->card,
		snd_soc_cnew(&aic33_leo_controls[i], codec, NULL));
		if (err < 0) {
			printk("Invalid control\n");
			return err;
		}
	}

	/* Add LEO specific widgets */
	for (i = 0; i < ARRAY_SIZE(aic3254_dapm_widgets); i++)
		snd_soc_dapm_new_control(codec, &aic3254_dapm_widgets[i]);

	/* Set up LEO specific audio path audio_map */
	snd_soc_dapm_add_routes(codec, &leo_aic3254_audio_routes[0], LEO_AIC3254_DAPM_ROUTE_NUM);

	//snd_soc_dapm_sync_endpoints(codec);
	leo_ext_control(codec);
	request_irq(IRQ_HP, hp_detect_isr,
			IRQF_TRIGGER_RISING | IRQF_TRIGGER_FALLING,
			"Headphone jack", NULL);
	FN_OUT(0);

	return 0;
}
static int tcc_board_probe(struct platform_device *pdev)
{
        /* Enable codec clock */
	codec_clk_enable();
	printk("TCC LEO sound card probe [%s]\n", __FUNCTION__);

	/* Reset codec, enable codec */
	codec_disable();
	codec_enable();

	return 0;
}

static int leo_remove(struct platform_device *pdev)
{
	spk_amp_disable();
	hp_switcher_disable();

	codec_clk_disable();
	codec_disable();

	return 0;
}

static int leo_resume_pre(struct platform_device *pdev)
{
	codec_enable();
	mdelay(1);

	/* after resume soc-dapm will power up widgets, enable clk here */
	codec_clk_enable();

	return 0;
}

static struct snd_soc_dai_link leo_dai = {
	.name = "TLV320AIC3254",
	.stream_name = "AIC3254",
	.codec_dai = &tlv320aic3254_dai,
	.init = leo_aic3254_init,
	.cpu_dai = &tcc_i2s_dai[0],
	.ops = &leo_ops,
};
extern struct snd_soc_platform tcc_soc_platform;
static struct snd_soc_card snd_soc_card_leo = {
    .name = "LEO",
    .platform = &tcc_soc_platform,
    .probe = tcc_board_probe,
    .remove = leo_remove,
    .resume_pre = leo_resume_pre,
    .dai_link = &leo_dai,
    .num_links = 1,
};

/* Audio private data */
static struct aic3254_setup_data leo_aic3254_setup = {
	.i2c_address = 0x18,	//i2c address for tlv320aic3254 
};
static struct snd_soc_device leo_snd_devdata = {
    .card = &snd_soc_card_leo,
    .codec_dev = &soc_codec_dev_aic3254,
    .codec_data = &leo_aic3254_setup,
};


static struct platform_device *leo_snd_device;

static int __init leo_init(void)
{
	int ret = 0;
	struct device *dev;
	const char *country_id;

	leo_snd_device = platform_device_alloc("soc-audio", -1);

	if (!leo_snd_device)
		return -ENOMEM;

	platform_set_drvdata(leo_snd_device, &leo_snd_devdata);
	leo_snd_devdata.dev = &leo_snd_device->dev;

	ret = platform_device_add(leo_snd_device);
	enable_hp_interrupt();
	if (ret)
		platform_device_put(leo_snd_device);

	dev = &leo_snd_device->dev;

	/* Create sysfs */
	ret = device_create_file(&leo_snd_device->dev, &audio_in_control);
	ret = device_create_file(&leo_snd_device->dev, &left_channel_mute_control);
	ret = device_create_file(&leo_snd_device->dev, &right_channel_mute_control);
	ret = device_create_file(&leo_snd_device->dev, &audio_in_vol);
	ret = device_create_file(&leo_snd_device->dev, &speaker_amp_control);
	ret = device_create_file(&leo_snd_device->dev, &sco_status);

	/* Register shutdown function to disable amplifier while power off */
	dev->driver->shutdown = leo_shutdown;

	/* Check device's country code */
	garmin_device_get_prod_id(&country_id);
	if (strcmp(country_id, "nuvi 2585 TWN") == 0) {
		/* TWN id */
		c_id = 1;
	} else if (strcmp(country_id, "nuvi 2585 EU") == 0) {
		/* EU id */
		c_id = 5;
	}

	return 0;
}

static void __exit leo_exit(void)
{
	/* Remove sysfs */
	device_remove_file(&leo_snd_device->dev, &audio_in_control);
	device_remove_file(&leo_snd_device->dev, &left_channel_mute_control);
	device_remove_file(&leo_snd_device->dev, &right_channel_mute_control);
	device_remove_file(&leo_snd_device->dev, &audio_in_vol);
	device_remove_file(&leo_snd_device->dev, &speaker_amp_control);
	device_remove_file(&leo_snd_device->dev, &sco_status);

	platform_device_unregister(leo_snd_device);
}

module_init(leo_init);
module_exit(leo_exit);

MODULE_AUTHOR("Marco Liu<marco.liu@garmin.com>");
MODULE_DESCRIPTION("ALSA SoC Garmin Leo");
MODULE_LICENSE("GPL");
