# Makefile for TCCxxx camera driver

obj-$(CONFIG_VIDEO_TCCXX_CAMERA) += camera_core.o tcc_cam.o cam.o tdd_cif.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR) += sensor_if.o tcc_cam_i2c.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_MT9D112) += mt9d112_2mp.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_MV9317) += mv9317_3mp.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_S5K4BAFB) += s5k4bafb_2mp.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_MT9P111) += mt9p111_5mp.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_AIT848_ISP) += venus_ait848_5mp.o venusv3_api.o venus_api.o venus_i2c_ctl.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_ISX006) += isx006_5mp.o
obj-$(CONFIG_VIDEO_CAMERA_SENSOR_TVP5150) += tvp5150_sensor.o

EXTRA_CFLAGS = -I$(src)/..
