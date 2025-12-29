/**************************************************************************************
*
* FILE NAME   : otgcore.h
* DESCRIPTION : This is a OTG CORE driver source code
*
* ====================================================================================
*
*   Copyright (c) Telechips, Inc.
*   ALL RIGHTS RESERVED
*
* ====================================================================================
*
* FILE HISTORY:
* 	Date: 2009.03.16	Start source coding
*
**************************************************************************************/
#ifndef _OTGCORE_H
#define _OTGCORE_H

void OTGCORE_Init(void);
void OTGCORE_SetID(unsigned int ID);
void OTGCORE_Reset(void);
void OTGDEV_IO_Init(void);
void OTGDEV_IO_Reset(void);
void OTGDEV_IO_EnumDone(void);
void _loc_Disable_IN_EP(unsigned int nEndPoint);
void OTGDEV_IO_EP_Stall(unsigned char epAddress);
void OTGDEV_IO_EP_Unstall(unsigned char epAddress);
void OTGDEV_IO_TestMode(unsigned char value);
unsigned int OTGDEV_IO_IsStalled(unsigned char epAddress);

#endif //_OTGCORE_H
