/*
 * linux/sound/soc/codecs/tcc250.h
 *
 * Author: Richard Purdie <richard@openedhand.com>
 * Rewritten by: <linux@telechips.com>
 * Modified: June 10, 2008
 * Description: TCC250 Soc Audio driver
 *
 * Copyright 2005 Openedhand Ltd.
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

#ifndef __TCC250_H__
#define __TCC250_H__

/* TCC250 register space */

struct tcc250_setup_data {
	unsigned short i2c_address;
};

extern struct snd_soc_codec_dai tcc250_dai;
extern struct snd_soc_codec_device soc_codec_dev_tcc250;

#endif

