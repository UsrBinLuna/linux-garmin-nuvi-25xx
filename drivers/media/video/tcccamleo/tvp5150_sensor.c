/* doremi */
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/interrupt.h>
#include <asm/system.h>
#include <mach/hardware.h>
#include <asm/io.h>
#include "sensor_if.h"
#include "cam.h"
#include "tcc_cam_i2c.h"
#include <mach/board-tccleo.h>
#include <mach/gpio.h>
#include <linux/kmod.h>

#if defined(CONFIG_ARCH_TCC92X)
#include <mach/bsp.h>
#elif defined(CONFIG_ARCH_TCC79X)
#include <mach/tcc79x.h>
#endif

#define TCC_ENABLE_BIT(X) (1 << (X))

#define TVP5150_MISC_CONTROL_REG 0x03
#define TVP5150_SHARE_PIN_REG    0x0f

#define TVP5150_GPCL_OUTPUT_ENABLE  0x020
#define TVP5150_YUV_OUTPUT_ENABLE   0x08
#define TVP5150_CLOCK_OUTPUT_ENABLE 0x01

#define TVP5150_SHARE_PIN_GLCO 0x08
#define TVP5150_SHARE_PIN_GPCL 0x02

#define I2C_RETRY 10

extern int video_input_select;

struct capture_size sensor_sizes[] = {
        { 2048, 1536 }, /* QXGA */
        { 1600, 1200 }, /* UXGA */
        { 1280,  960 }, /* SXGA */
        { 1024,  768 }, /* XGA */
        {  800,  600 }, /* SVGA */
	{  720,  576 },
        {  640,  480 }, /* VGA */
	{  480,  272 },
        {  320,  240 }, /* QVGA */
        {  176,  144 }, /* QCIF */
};
void write_i2c(unsigned char reg, unsigned char data)
{
	unsigned char status = 0;
	unsigned char write_data[2];
	int i;

	write_data[0] = reg;
	write_data[1] = data;

	for (i = 0; i < I2C_RETRY; ++i) {
		DDI_I2C_Write(&write_data[0], 1, 1);
		mdelay(1);
		DDI_I2C_Read(reg, 1, &status, 1);
		if (status != data) {
			printk(KERN_ALERT "Resend i2c for TVP5150 [0x%x] <= 0x%x  [%d]\n", reg, data, i);
		} else
		  break;
	}
}

extern int video_input_select;
int camera_sensor_open = 0;

void change_video_input(void)
{
	if (video_input_select == 2) {
		write_i2c(0, 0);
	} else {	/* maybe 0 or 1, but won't be 2 */
		write_i2c(0, 2);	/* set 5150 AIP1B */
		gpio_set_value(GPIO_nVIDEO1_CTL, video_input_select);
	}
}

static void powerup_tvp5150(void)
{
	gpio_set_value(GPIO_VIDEO_PWR_EN, 1);
	mdelay(50);
	gpio_set_value(GPIO_VIDEO_nRESET, 0);
	mdelay(1);
	gpio_set_value(GPIO_VIDEO_nRESET, 1);
	mdelay(1);
}

static int sensor_open(void)
{
	unsigned char status = 0;
	int tries = 0;

	camera_sensor_open = 1;
	powerup_tvp5150();
	CIF_Open();

reset_5150:
	change_video_input();

	write_i2c(TVP5150_MISC_CONTROL_REG, TVP5150_GPCL_OUTPUT_ENABLE | TVP5150_YUV_OUTPUT_ENABLE | TVP5150_CLOCK_OUTPUT_ENABLE);
	write_i2c(TVP5150_SHARE_PIN_REG, TVP5150_SHARE_PIN_GLCO | TVP5150_SHARE_PIN_GPCL);
	DDI_I2C_Read(0x88, 1, &status, 1);
	printk(KERN_ALERT "tvp5150 status: 0x%x\n", status);
	while (status & 0x10) {
		if (tries > 3) {
			gpio_set_value(GPIO_VIDEO_nRESET, 0);
			mdelay(30);
			gpio_set_value(GPIO_VIDEO_nRESET, 1);
			goto reset_5150;
		}
		++tries;
		printk(KERN_ALERT "5150 error, wait for try\n");
		mdelay(1);
		DDI_I2C_Read(0x88, 1, &status, 1);
	}
	return 0;
}

static int sensor_capture(void)
{
	return 0;
}

static int sensor_preview(void)
{
	return 0;
}
static int sensor_close(void)
{
	camera_sensor_open = 0;
	CIF_Close();
	gpio_set_value(GPIO_VIDEO_PWR_EN, 0);
	return 0;
}

static int sensor_checkesd(int val)
{
	return 0;
}

void sensor_init_fnc(SENSOR_FUNC_TYPE *sensor_func)
{
	sensor_func->Open = sensor_open;
	sensor_func->Close = sensor_close;
	sensor_func->Set_Capture = sensor_capture;
	sensor_func->Set_Preview = sensor_preview;
	sensor_func->Check_ESD = sensor_checkesd;
}
static int __init tvp5150_init(void)
{
	return 0;
}

module_init(tvp5150_init);
