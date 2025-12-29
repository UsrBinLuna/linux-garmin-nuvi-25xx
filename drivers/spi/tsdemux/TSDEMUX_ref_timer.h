/****************************************************************************
 *   FileName    : TSDEMUX_ref_timer.h
 *   Description : 
 ****************************************************************************
 *
 *   TCC Version 1.0
 *   Copyright (c) Telechips, Inc.
 *   ALL RIGHTS RESERVED
 *
 ****************************************************************************/

/****************************************************************************

  Revision History

 ****************************************************************************/
#ifndef _TSDEMUX_REF_TIMER_H_
#define	_TSDEMUX_REF_TIMER_H_
int TCCREFTIME_Open(void);
int TCCREFTIME_Close(void);
unsigned int TCCREFTIME_GetTime(void); //It return msec unint.
void TCCREFTIME_TestMain(void);
#endif

