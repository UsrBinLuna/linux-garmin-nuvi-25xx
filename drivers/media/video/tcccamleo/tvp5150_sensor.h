#ifndef _TVP5150_SENSOR_H
#define _TVP5150_SENSOR_H

#include <mach/globals.h>
#include "sensor_if.h"

#define SENSOR_I2C_ADDR         (0xb8)

#define FRAMESKIP_COUNT_FOR_CAPTURE 1

//CLOCK
#define CKC_CAMERA_MCLK                         245000
#define CKC_CAMERA_MCLK_SRC                     DIRECTPLL1
#define CKC_CAMERA_SCLK                         2000000
#define CKC_CAMERA_SCLK_SRC                     DIRECTPLL2

// ZOOM Setting!!
#define PRV_W                   720
#define PRV_H                   240
#define PRV_ZOFFX               8
#define PRV_ZOFFY               6

#define CAP_W                   2048
#define CAP_H                   1536
#define CAP_ZOFFX               16
#define CAP_ZOFFY               12

#define CAM_2XMAX_ZOOM_STEP     31
#define CAM_CAPCHG_WIDTH                1024

struct capture_size {
        unsigned long width;
        unsigned long height;
};

extern struct capture_size sensor_sizes[];
extern void sensor_init_fnc(SENSOR_FUNC_TYPE *sensor_func);
extern void change_video_input(void);
extern int camera_sensor_open;

#endif
