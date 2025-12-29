/****************************************************************************
 *	 TCC Version 0.6
 *	 Copyright (c) telechips, Inc.
 *	 ALL RIGHTS RESERVED
 *
****************************************************************************/

#define TRUE   1
#define FALSE  0

 static int tccxxx_scaler1_mmap(struct file *file, struct vm_area_struct *vma);
static int tccxxx_scaler1_ioctl(struct inode *inode, struct file *file, unsigned int cmd, unsigned long arg);
static int tccxxx_scaler1_release(struct inode *inode, struct file *filp);
static int tccxxx_scaler1_open(struct inode *inode, struct file *filp);

