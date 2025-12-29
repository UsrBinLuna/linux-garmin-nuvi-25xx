
/****************************************************************************
 *   FileName    : tca_wm8731control.h
 *   Description : 
 ****************************************************************************
 *
 *   TCC Version 1.0
 *   Copyright (c) Telechips, Inc.
 *   ALL RIGHTS RESERVED
 *
 ****************************************************************************/
#ifndef __TCA_WM8731CONTROL_H__
#define __TCA_WM8731CONTROL_H__

#ifdef __cplusplus
extern "C" {
#endif

unsigned int tca_wm8731_initcodec(void *hI2C);
unsigned int tca_wm8731_setoutputgain(void *hI2C, unsigned int nGain);
unsigned int tca_wm8731_setinputoutputmode(void *hI2C, unsigned int nMode);
unsigned int tca_wm8731_setinputmode(void *hI2C);
unsigned int tca_wm8731_setoutputmode(void *hI2C, unsigned int nMode);
unsigned int tca_wm8731_setnormalmode(void *hI2C);
unsigned int tca_wm8731_setoutputmute(void *hI2C, unsigned int nMode);
unsigned int tca_wm8731_setinputmute(void *hI2C, unsigned int nMode);
unsigned int tca_wm8731_setinputgain(void *hI2C, unsigned int nGain);

extern int tea_wave_i2c_write( void* hI2C, unsigned char hb, unsigned char lb); 

#ifdef __cplusplus
}
#endif 

#endif

