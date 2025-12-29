

//===========================================================
// tca_tchhwctl.h
#ifdef CONFIG_TOUCHSCREEN_TCC_AK4183
#define _TOUCH_AK4183_
#endif
#ifdef CONFIG_TOUCHSCREEN_TCC_TSC2003
#define _TOUCH_TSC2003__
#endif

void tca_tchhw_enableirq(void);
void tca_tchhw_disableirq(void);
unsigned int tca_tchhw_getirqnum(void);
void tca_tchhw_initport(void);
//===========================================================




//===========================================================
// tca_tsc2003tchctl.h
#if !defined(_TCA_TSC2003CTRL_)
#define _TCA_TSC2003CTRL_

void tca_tsc2003_init(void);
void tca_tsc2003_poweroff(void);
void tca_tsc2003_setreadcmd(int channel, unsigned char *nBfrTXD);

#endif
//===========================================================




//===========================================================
// tca_tchcontrol.h
#define READ_X	0
#define READ_Y	1
#define READ_Z1 2
#define READ_Z2 3

void tca_tch_init(void);
void tca_tch_poweroff(void);
void tca_rawtoscreen(int *, int *, unsigned int, unsigned int);
int tca_getrawdata(int * x, int *y);
int tca_getrawdata2(int * x, int *y);
void tca_touchbubblesort(unsigned int Number[],unsigned int num) ;
extern void tea_tch_openi2c(void);
extern short tea_tch_readi2c(int channel);
extern int tea_tch_writei2c(unsigned char cmd);
extern void Serial_Printf(int x, int y, int z1, int z2, int tmp);
//===========================================================





