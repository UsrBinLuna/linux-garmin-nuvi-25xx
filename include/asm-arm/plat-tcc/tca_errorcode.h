/****************************************************************************
 *   FileName    : tca_errorcode.h
 *   Description : 
 ****************************************************************************
 *
 *   TCC Version 1.0
 *   Copyright (c) Telechips, Inc.
 *   ALL RIGHTS RESERVED
 *
 ****************************************************************************/



/********************************************************************************
*	0xFFAAXXXX
*	      |   |Error code 
*	    | |    Device code
*     | |      Error
*********************************************************************************/


#define SUCCESS					0x0

//ERROR CODE

#define WAV_I2C_HANDLE_OPEN_FAIL			0xFF000001 //open handle Fail
#define WAV_I2C_SEND_FAIL					0xFF000002 //open handle Fail


// CIF Controller : Device Code = 0x08
#define CIF_ERRORCODE						0xFF080000
#define	CIF_SUCCESS							0x0
#define	CIF_NORESPONSE						(CIF_ERRORCODE | 0x0001)
