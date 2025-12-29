/****************************************************************************
 *	 TCC Version 0.6
 *	 Copyright (c) telechips, Inc.
 *	 ALL RIGHTS RESERVED
 *
****************************************************************************/

#ifndef _TCC_DRMINFO_H_
#define _TCC_DRMINFO_H_

#define TRUE   1
#define FALSE  0

#define TCC_DCSTORE_MAXSIZE	(11*512)

typedef struct _TCC_DRMINFO_INFO
{
	unsigned long 	cbDevCert;
	unsigned long	result;
	unsigned char 	*pbDevCert;
} TCC_DRMINFO_INFO;
#endif
