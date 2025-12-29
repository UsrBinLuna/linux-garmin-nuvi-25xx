/* arch/arm/mach-tcc92x/include/mach/board-tccleo.h
 *
 * Author:  Kelvin Cheng <kelvin.cheng@garmin.com>
 * Created: 30 June, 2010
 * Description:
 *
 * Copyright (C) Garmin, Inc.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#ifndef _BOARD_TCCLEO_H_
#define _BOARD_TCCLEO_H_

#include <linux/notifier.h>


/*************************************************
 *                                               *
 *     Garmin Leo Board GPIO Definitions         *
 *                                               *
 * **********************************************/
#define GPIO_SCL0             0          /*          GPIOA0 , no_direction , SCL0 , */
#define GPIO_SDA0             1          /*          GPIOA1 , no_direction , SDA0 , */
#define GPIO_ntouch           2          /*          GPIOA2 , input , GPIO , */
#define GPIO_SHUT_SLAVE       3          /*          GPIOA3 , output , GPIO , */
#define GPIO_SW_MOMENTARY     4          /*          GPIOA4 , input , GPIO , */
// #define GPIO_DNU           5          /*          GPIOA5 , output , not_use , */
#define GPIO_DISPPWREN        6          /*          GPIOA6 , output , GPIO , */
// #define GPIO_DNU           7          /*          GPIOA7 , output , not_use , */
#define GPIO_SCL1             8          /*          GPIOA8 , no_direction , SCL1 , */
#define GPIO_SDA1             9          /*          GPIOA9 , no_direction , SDA1 , */
// #define GPIO_DNU          10          /*          GPIOA10 , output , not_use , */
// #define GPIO_DNU          11          /*          GPIOA11 , output , not_use , */
#define GPIO_USBID           12          /*          GPIOA12 , GPIO_USBID , */
// #define GPIO_DNU          13          /*          GPIOA13 , output , not_use , */
#define GPIO_PWREN_uP        14          /*          GPIOA14 , output , GPIO , */
// #define GPIO_DNU          15          /*          GPIOA15 , output , not_use , */
#define GPIO_MC0_D0          16          /*          GPIOB0 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D1          17          /*          GPIOB1 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D2          18          /*          GPIOB2 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D3          19          /*          GPIOB3 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D4          20          /*          GPIOB4 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D5          21          /*          GPIOB5 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D6          22          /*          GPIOB6 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_D7          23          /*          GPIOB7 , no_direction , SD/MMC interface for port 5 , */
// #define GPIO_DNU          24          /*          GPIOB8 , output , not_use , */
// #define GPIO_DNU          25          /*          GPIOB9 , output , not_use , */
// #define GPIO_DNU          26          /*          GPIOB10 , output , not_use , */
// #define GPIO_DNU          27          /*          GPIOB11 , output , not_use , */
#define GPIO_MC0_CMD         28          /*          GPIOB12 , no_direction , SD/MMC interface for port 5 , */
#define GPIO_MC0_CLK         29          /*          GPIOB13 , no_direction , SD/MMC interface for port 5 , */
// #define GPIO_DNU          30          /*          GPIOB14 , output , not_use , */
// #define GPIO_DNU          31          /*          GPIOB15 , output , not_use , */
// #define GPIO_DNU          32          /*          GPIOB16 , output , not_use , */
// #define GPIO_DNU          33          /*          GPIOB17 , output , not_use , */
// #define GPIO_DNU          34          /*          GPIOB18 , output , not_use , */
// #define GPIO_DNU          35          /*          GPIOB19 , output , not_use , */
// #define GPIO_DNU          36          /*          GPIOB20 , output , not_use , */
// #define GPIO_DNU          37          /*          GPIOB21 , output , not_use , */
// #define GPIO_DNU          38          /*          GPIOB22 , output , not_use , */
// #define GPIO_DNU          39          /*          GPIOB23 , output , not_use , */
// #define GPIO_DNU          40          /*          GPIOB24 , output , not_use , */
// #define GPIO_DNU          41          /*          GPIOB25 , output , not_use , */
// #define GPIO_DNU          42          /*          GPIOB26 , output , not_use , */
// #define GPIO_DNU          43          /*          GPIOB27 , output , not_use , */
// #define GPIO_DNU          44          /*          GPIOB28 , output , not_use , */
#define GPIO_DEFDC2          45          /*          GPIOB29 , output , GPIO , */
#define GPIO_DEFDC3          46          /*          GPIOB30 , output , GPIO , */
#define GPIO_REF_EN          47          /*          GPIOB31 , output , GPIO , */
#define GPIO_TFT_B0          48          /*          GPIOC0 , no_direction , LCD RGB   , */
#define GPIO_TFT_B1          49          /*          GPIOC1 , no_direction , LCD RGB   , */
#define GPIO_TFT_B2          50          /*          GPIOC2 , no_direction , LCD RGB   , */
#define GPIO_TFT_B3          51          /*          GPIOC3 , no_direction , LCD RGB   , */
#define GPIO_TFT_B4          52          /*          GPIOC4 , no_direction , LCD RGB   , */
#define GPIO_TFT_G0          53          /*          GPIOC5 , no_direction , LCD RGB   , */
#define GPIO_TFT_G1          54          /*          GPIOC6 , no_direction , LCD RGB   , */
#define GPIO_TFT_G2          55          /*          GPIOC7 , no_direction , LCD RGB   , */
#define GPIO_TFT_G3          56          /*          GPIOC8 , no_direction , LCD RGB   , */
#define GPIO_TFT_G4          57          /*          GPIOC9 , no_direction , LCD RGB   , */
#define GPIO_TFT_G5          58          /*          GPIOC10 , no_direction , LCD RGB   , */
#define GPIO_TFT_R0          59          /*          GPIOC11 , no_direction , LCD RGB   , */
#define GPIO_TFT_R1          60          /*          GPIOC12 , no_direction , LCD RGB   , */
#define GPIO_TFT_R2          61          /*          GPIOC13 , no_direction , LCD RGB   , */
#define GPIO_TFT_R3          62          /*          GPIOC14 , no_direction , LCD RGB   , */
#define GPIO_TFT_R4          63          /*          GPIOC15 , no_direction , LCD RGB   , */
// #define GPIO_DNU          64          /*          GPIOC16 , output , not_use , */
// #define GPIO_DNU          65          /*          GPIOC17 , output , not_use , */
// #define GPIO_DNU          66          /*          GPIOC18 , output , not_use , */
// #define GPIO_DNU          67          /*          GPIOC19 , output , not_use , */
// #define GPIO_DNU          68          /*          GPIOC20 , output , not_use , */
#define GPIO_TFT_ID1         69          /*          GPIOC21 , input , GPIO , */
// #define GPIO_DNU          70          /*          GPIOC22 , output , not_use , */
#define GPIO_nTFT_RESET      71          /*          GPIOC23 , output , GPIO , */
#define GPIO_TFT_EN          72          /*          GPIOC24 , no_direction , LCD RGB   , */
#define GPIO_TFT_PCLK        73          /*          GPIOC25 , no_direction , LCD RGB   , */
#define GPIO_TFT_HSYNC       74          /*          GPIOC26 , no_direction , LCD RGB   , */
#define GPIO_TFT_VSYNC       75          /*          GPIOC27 , no_direction , LCD RGB   , */
#define GPIO_TFT_DI          76          /*          GPIOC28 , no_direction , SDO(10) , */
#define GPIO_TFT_ID2         77          /*          GPIOC29 , input , GPIO , */
#define GPIO_TFT_SCLK        78          /*          GPIOC30 , no_direction , SCLK(10) , */
#define GPIO_nTFT_CS         79          /*          GPIOC31 , no_direction , SFRM(10) , */
#define GPIO_I2S_BITCLK      80          /*          GPIOD0 , no_direction , BCLK(1) , */
#define GPIO_I2S_L_R_SYNC    81          /*          GPIOD1 , no_direction , LRCK(1) , */
#define GPIO_I2S_MCLK        82          /*          GPIOD2 , no_direction , MCLK(1) , */
#define GPIO_I2S_DATA_OUT    83          /*          GPIOD3 , no_direction , DAO0(1) , */
#define GPIO_I2S_DATA_IN     84          /*          GPIOD4 , no_direction , DAI0(1) , */
#define GPIO_BT_I2S_DO       85          /*          GPIOD5 , no_direction , DAO1(1) , */
#define GPIO_BT_I2S_DIN      86          /*          GPIOD6 , no_direction , DAI1(1) , */
// #define GPIO_DNU          87          /*          GPIOD7 , output , not_use , */
// #define GPIO_DNU          88          /*          GPIOD8 , output , not_use , */
#define GPIO_HP_DETECT       89          /*          GPIOD9 , input , GPIO , */
#define GPIO_VIDEO1_DET      90          /*          GPIOD10 , input , GPIO , */
#define GPIO_nCODEC_RST      91          /*          GPIOD11 , output , GPIO , */
#define GPIO_nAMP_SHDN1      92          /*          GPIOD12 , output , GPIO , */
#define GPIO_UTXD4           93          /*          GPIOD13 , no_direction , UR TX(4) , */
#define GPIO_URXD4           94          /*          GPIOD14 , no_direction , UR RX(4) , */
#define GPIO_UCTS4           95          /*          GPIOD15 , no_direction , UR CTS(4), */
#define GPIO_URTS4           96          /*          GPIOD16 , no_direction , UR RTS(4), */
#define GPIO_UTXD5           97          /*          GPIOD17 , no_direction , UR TX(5) , */
#define GPIO_URXD5           98          /*          GPIOD18 , no_direction , UR RX(5) , */
#define GPIO_nBT_RST         99          /*          GPIOD19 , output , GPIO , */
#define GPIO_nAMP_SHDN      100          /*          GPIOD20 , output , GPIO , */
// #define GPIO_DNU         101          /*          GPIOD21 , output , not_use , */
// #define GPIO_DNU         102          /*          GPIOD22 , output , not_use , */
// #define GPIO_DNU         103          /*          GPIOD23 , output , not_use , */
// #define GPIO_DNU         104          /*          GPIOD24 , output , not_use , */
#define GPIO_nVOUTPD        105          /*          GPIOD25 , output , GPIO , */
#define GPIO_UTXD0          106          /*          GPIOE0 , no_direction , UTXD0 , */
#define GPIO_URXD0          107          /*          GPIOE1 , no_direction , URXD0 , */
// #define GPIO_DNU         108          /*          GPIOE2 , output , not_use , */
// #define GPIO_DNU         109          /*          GPIOE3 , output , not_use , */
#define GPIO_UTXD1          110          /*          GPIOE4 , no_direction , UTXD1 , */
#define GPIO_URXD1          111          /*          GPIOE5 , no_direction , URXD1 , */
#define GPIO_MC1_CLK        112          /*          GPIOE6 , no_direction , SD_CLK(4) , */
#define GPIO_MC1_CMD        113          /*          GPIOE7 , no_direction , SD_CMD(4) , */
#define GPIO_MC1_D0         114          /*          GPIOE8 , no_direction , SD_D0(4) , */
#define GPIO_MC1_D1         115          /*          GPIOE9 , no_direction , SD_D1(4) , */
#define GPIO_MC1_D2         116          /*          GPIOE10 , no_direction , SD_D2(4) , */
#define GPIO_MC1_D3         117          /*          GPIOE11 , no_direction , SD_D3(4) , */
#define GPIO_CIF_D0         118          /*          GPIOE12 , no_direction , CPD[0] , */
#define GPIO_CIF_D1         119          /*          GPIOE13 , no_direction , CPD[1] , */
#define GPIO_CIF_D2         120          /*          GPIOE14 , no_direction , CPD[2] , */
#define GPIO_CIF_D3         121          /*          GPIOE15 , no_direction , CPD[3] , */
#define GPIO_CIF_D4         122          /*          GPIOE16 , no_direction , CPD[4] , */
#define GPIO_CIF_D5         123          /*          GPIOE17 , no_direction , CPD[5] , */
#define GPIO_CIF_D6         124          /*          GPIOE18 , no_direction , CPD[6] , */
#define GPIO_CIF_D7         125          /*          GPIOE19 , no_direction , CPD[7] , */
#define GPIO_CIF_PCLK       126          /*          GPIOE20 , no_direction , CCKI , */
#define GPIO_CIF_VSYNC      127          /*          GPIOE21 , no_direction , CVS , */
#define GPIO_CIF_HSYNC      128          /*          GPIOE22 , no_direction , CHS , */
#define GPIO_CIF_VBLK       129          /*          GPIOE23 , no_direction , CCKO , */
#define GPIO_EXT_DEVICE_ID  130          /*          GPIOE24 , no_direction , AIN[0] , */
#define GPIO_MOUNT_ID       131          /*          GPIOE25 , no_direction , AIN[1] , */
#define GPIO_BOARD_VERSION  132          /*          GPIOE26 , no_direction , AIN[2] , */
// #define GPIO_DNU         133          /*          GPIOE27 , output , not_use , */
// #define GPIO_DNU         134          /*          GPIOE28 , output , not_use , */
#define GPIO_VIDEO_ADC      135          /*          GPIOE29 , input , AIN[5] , */
// #define GPIO_DNU         136          /*          GPIOE30 , output , not_use , */
// #define GPIO_DNU         137          /*          GPIOE31 , output , not_use , */
// #define GPIO_DNU         138          /*          GPIOF0 , output , not_use , */
#define GPIO_DTV_IRQ        139          /*          GPIOF1 , input , GPIO , */
// #define GPIO_DNU         140          /*          GPIOF2 , output , not_use , */
// #define GPIO_DNU         141          /*          GPIOF3 , output , not_use , */
// #define GPIO_DNU         142          /*          GPIOF4 , output , not_use , */
// #define GPIO_DNU         143          /*          GPIOF5 , output , not_use , */
// #define GPIO_DNU         144          /*          GPIOF6 , output , not_use , */
// #define GPIO_DNU         145          /*          GPIOF7 , output , not_use , */
#define GPIO_DRM_ID         146          /*          GPIOF8 , output , not_use , */
// #define GPIO_DNU         147          /*          GPIOF9 , output , not_use , */
// #define GPIO_DNU         148          /*          GPIOF10 , output , not_use , */
#define GPIO_nHP            149          /*          GPIOF11 , output , GPIO , */
// #define GPIO_DNU         150          /*          GPIOF12 , output , not_use , */
// #define GPIO_DNU         151          /*          GPIOF13 , output , not_use , */
// #define GPIO_DNU         152          /*          GPIOF14 , output , not_use , */
#define GPIO_nGPS_ON        153          /*          GPIOF15 , output , GPIO , */
#define GPIO_GPS_RESET      154          /*          GPIOF16 , output , GPIO , */
#define GPIO_VIDEO_PWR_EN   155          /*          GPIOF17 , output , GPIO , */
#define GPIO_VIDEO_nRESET   156          /*          GPIOF18 , output , GPIO , */
#define GPIO_nVIDEO1_CTL    157          /*          GPIOF19 , output , GPIO , */
#define GPIO_nSD_DETECT     158          /*          GPIOF20 , input , GPIO , */
#define GPIO_HP_nLINE OUT   159          /*          GPIOF21 , output , GPIO , */
#define GPIO_AMUTE          160          /*          GPIOF22 , output , GPIO , */
#define GPIO_DTV_PWR_OFF    161          /*          GPIOF23 , output , GPIO , */
#define GPIO_DTV_RST        162          /*          GPIOF24 , output , GPIO , */
#define GPIO_DTV_SDI        163          /*          GPIOF25 , no_direction , SDI(9) , */
#define GPIO_DTV_SCLK       164          /*          GPIOF26 , no_direction , SCLK(9) , */
#define GPIO_DTV_FRM        165          /*          GPIOF27 , no_direction , SFRM(9) , */


#endif /* _BOARD_TCCLEO_H_  */
