// ****************************************** //
// Temporary Driver for GPS on Android
// 
// Title  : UART5 and GPIO (GPS_ON)
// Target : TCC92xx
//
// Author : Hae Jung Kim
// ****************************************** //

#include <linux/init.h> 
#include <linux/module.h> 
#include <linux/kernel.h> 
  
#include <linux/fs.h>            
#include <linux/mm.h>            
#include <linux/errno.h>         
#include <linux/types.h>         
#include <linux/fcntl.h>         
#include <linux/cdev.h>         
#include <linux/device.h>         
#include <linux/major.h>         
#include <linux/gpio.h>

#include <asm/uaccess.h>  
#include <asm/io.h>  

#include <mach/bsp.h>  
  
#define GPS_GPIO_DEV_NAME      "gps_gpio"   // 디바이스 이름
#define GPS_GPIO_DEV_MAJOR     240          // 임의로 지정한 디바이스 주번호
#define DEBUG_ON               0            // 디버깅용 메시지 ON

#define gps_dbg(fmt,arg...)     if(DEBUG_ON) printk("== gps debug == " fmt, ##arg)

static int      gps_major = GPS_GPIO_DEV_MAJOR;
static dev_t    dev;
static struct   cdev gps_cdev;
static struct   class *gps_class;

//  ************************************************************ //
//  Device Open : 
//  오픈시 UART5를 실제 활성화 시키지 않는다.
//  GPIO는 기본 GPIO로 세팅하고 출력으로 하며 LOW상태로 만들어
//  GPS 장치가 비활성 상태로 유지하게 한다.
//  ************************************************************ //
static int gps_gpio_open (struct inode *inode, struct file *filp)  
{
    // Set the Port Configure for the UART5
    // GPIO SETTING
#if defined(CONFIG_MACH_TCC9300)
    gpio_set_value(TCC_GPEXT1(6), 1);
#else
    BITCLR(HwGPIOD->GPFN2, (Hw23|Hw23|Hw21|Hw20));
    BITSET(HwGPIOD->GPEN,  Hw21);
    BITCLR(HwGPIOD->GPDAT,  Hw21);
#endif

    gps_dbg("tcc92xx : gps_gpio_open\n\n");
    return 0;  
}

//  ************************************************************ //
//  Device Release : 
//  디바이스 릴리즈 할때 UART5및 GPIO PORT D에 Pin15를
//  기본 디폴트 값으로 재 설정한다.
//  ************************************************************ //
static int gps_gpio_release (struct inode *inode, struct file *filp)  
{  
#if defined(CONFIG_MACH_TCC9300)
    gpio_set_value(TCC_GPEXT1(6), 0);
#else
    BITCLR(HwGPIOD->GPEN,  Hw21);   // P15 
    BITCLR(HwGPIOD->GPDAT, Hw21);
#endif
    gps_dbg("tcc92xx : gps_gpio_close\n");
    return 0;  
}  
  
//  ************************************************************ //
//  Device Release : 
//  IO Control은 안드로이드의 HAL부분의 gps_tcc.c 코드에서
//  호출하며 gps프로그램 구동시 start, stop과 연동된다.
//  앞서 open에서 미리 세팅된 상태로
//  IOCTL에서 gps모뮬의 On/Off를 행하게 된다.
//  ************************************************************ //
static int gps_gpio_ioctl (struct inode *inode, struct file *filp,
                           unsigned int cmd, unsigned long arg)  
{  
    switch( cmd )  
    {  
#if defined(CONFIG_MACH_TCC9300)
        case 0 : // GPS_On
            gpio_set_value(TCC_GPEXT1(6), 1);
            gps_dbg("tcc92xx : gps_gpio_on\n");
            break;   
        case 1 : // GPS_Off
            gpio_set_value(TCC_GPEXT1(6), 0);
            gps_dbg("tcc92xx : gps_gpio_off\n");
            break;
#else
        case 0 : // GPS_On
            BITSET(HwGPIOD->GPDAT, Hw21);
            gps_dbg("tcc92xx : gps_gpio_on\n");
            break;   
        case 1 : // GPS_Off
            BITCLR(HwGPIOD->GPDAT, Hw21);
            gps_dbg("tcc92xx : gps_gpio_off\n");
            break;
#endif  // #if defined(CONFIG_MACH_TCC9300)
        default :
            break;
    };
    return 0;  
}  
  
//  ************************************************************ //
//  File Operation Struct :
//  디바이스 등록을 위한 open, release, ioctl을 설정한다.
//  ************************************************************ //
static struct file_operations gps_gpio_fops =  
{  
    .owner    = THIS_MODULE,  
    .ioctl    = gps_gpio_ioctl,  
    .open     = gps_gpio_open,       
    .release  = gps_gpio_release,    
};  

//  ************************************************************ //
//  Device Init :
//  디바이스 드라이버가 처음 등록시 자동으로 /dev 디렉토리에
//  gps_gpio라는 디바이스 파일을 등록하게끔 구성됨
//
//  ************************************************************ //
static int __init gps_gpio_init(void)  
{  
    int result;  

	if (0 == gps_major)
	{
		/* auto select a major */
		result = alloc_chrdev_region(&dev, 0, 1, GPS_GPIO_DEV_NAME);
		gps_major = MAJOR(dev);
	}
	else
	{
		/* use load time defined major number */
		dev = MKDEV(gps_major, 0);
		result = register_chrdev_region(dev, 1, GPS_GPIO_DEV_NAME);
	}

	memset(&gps_cdev, 0, sizeof(gps_cdev));

	/* initialize our char dev data */
	cdev_init(&gps_cdev, &gps_gpio_fops);

	/* register char dev with the kernel */
	result = cdev_add(&gps_cdev, dev, 1);
    
	if (0 != result)
	{
		unregister_chrdev_region(dev, 1);
		printk("Error registrating mali device object with the kernel\n");
	}

    gps_class = class_create(THIS_MODULE, GPS_GPIO_DEV_NAME);
    device_create(gps_class, NULL, MKDEV(gps_major, MINOR(dev)), NULL,
                  GPS_GPIO_DEV_NAME);

    if (result < 0)
        return result;  

#if defined(CONFIG_MACH_TCC9300)
    gpio_direction_output(TCC_GPEXT1(6), 1);    // GPS Power On
#endif

    gps_dbg("GPS driver loaded\n");

    return 0;  
}  

//  ************************************************************ //
//  Device Exit :
//
//  자동으로 생성된 디바이스 파일과 디바이스를 언로드 함.
//  ************************************************************ //
static void __exit gps_gpio_exit(void)  
{  
    device_destroy(gps_class, MKDEV(gps_major, 0));
    class_destroy(gps_class);

    cdev_del(&gps_cdev);
    unregister_chrdev_region(dev, 1);

#if defined(CONFIG_MACH_TCC9300)
    gpio_set_value(TCC_GPEXT1(6), 0);    // GPS Power On
#endif
    gps_dbg("GPS driver unloaded");
}  

module_init(gps_gpio_init);  
module_exit(gps_gpio_exit);  
  
MODULE_LICENSE("Dual BSD/GPL");  
