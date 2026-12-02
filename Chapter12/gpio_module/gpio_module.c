#include <linux/fs.h>       /* open( ), read( ), write( ), close( ) 커널 함수 */
#include <linux/cdev.h>     /* 문자 디바이스 */
#include <linux/module.h>
#include <linux/io.h>       /* ioremap( ), iounmap( ) 커널 함수 */
#include <asm/uaccess.h>    /* copy_to_user( ), copy_from_user( ) 커널 함수 */

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YoungJin Suh");
MODULE_DESCRIPTION("Raspberry Pi GPIO LED Device Module");

#define GPIO_MAJOR 200      /* 장치 메이저 번호(200번 사용) */
#define GPIO_MINOR 0        /* 장치 마이너 번호(0번 사용) */
#define GPIO_DEVICE "gpioled" /* 장치 파일 이름(/dev/gpioled) */
#define GPIO_LED 18         /* 사용할 GPIO 핀 번호(18번 핀 사용) */
#define BCM_IO_BASE 0x1F00000000    /* Raspberry Pi 5의 I/O Peripherals 주소 */

static int gpio_open(struct inode *, struct file *);
static ssize_t gpio_read(struct file *, char *, size_t, loff_t *);
static ssize_t gpio_write(struct file *, const char *, size_t, loff_t *);
static int gpio_close(struct inode *, struct file *);

/* 파일 연산 구조체 정의: 장치 드라이버의 각 연산에 대한 함수 포인터를 정의 */
static struct file_operations gpio_fops = {
    .owner = THIS_MODULE,    /* 이 구조체를 소유한 모듈(현재 모듈) */
    .read = gpio_read,       /* 읽기 연산 함수 지정 */
    .write = gpio_write,     /* 쓰기 연산 함수 지정 */
    .open = gpio_open,       /* 열기 연산 함수 지정 */
    .release = gpio_close,   /* 닫기 연산 함수 지정 */
};

struct cdev gpio_cdev;       /* 문자 디바이스 구조체 정의 */

/* GPIO 및 RIO 베이스 주소 설정 */
static volatile uint32_t *GPIO_BASE;
static volatile uint32_t *RIO_BASE;
static uint32_t pin = GPIO_LED;     /* GPIO 핀 18 사용 */
static volatile uint32_t *gpio;     /* gpio는 매핑된 메모리의 시작 주소 */

/* GPIO 레지스터를 표현하는 구조체 : GPIO의 상태와 제어를 담당하는 레지스터 포함(18P) */
typedef struct {
    uint32_t status;        /* GPIO 상태 레지스터 */
    uint32_t ctrl;          /* GPIO 제어 레지스터 */
} gpioregs;

/* RIO(입출력) 레지스터를 위한 구조체 정의(34P) */
/* GPIO 핀의 입출력 제어와 관련된 레지스터 포함 */
typedef struct {
    uint32_t OUT;           /* 출력 레지스터 */
    uint32_t OE;            /* 출력 enable 레지스터 */
    uint32_t NOSYNCIN;      /* 입력 레지스터 */
    uint32_t SYNCIN;        /* 동기화된 입력 레지스터 */
} rioregs;

/* RIO 레지스터에 접근하기 위한 매크로 정의 */
#define GPIO_XOR ((rioregs*)(RIO_BASE+(0x1000>>2))) /* XOR 연산을 위한 레지스터 블록 */
#define GPIO_SET ((rioregs*)(RIO_BASE+(0x2000>>2))) /* GPIO 핀을 설정하는 레지스터 블록 */
#define GPIO_CLR ((rioregs*)(RIO_BASE+(0x3000>>2))) /* GPIO 핀을 클리어하는 레지스터 블록 */

int init_module(void)
{
    dev_t devno;
    unsigned int count;
    static void *map;
    int err;

    printk(KERN_INFO "Hello module!\n");

    try_module_get(THIS_MODULE);

    /* 문자 디바이스를 등록한다. */
    devno = MKDEV(GPIO_MAJOR, GPIO_MINOR);
    register_chrdev_region(devno, 1, GPIO_DEVICE);

    /* 문자 디바이스를 위한 구조체를 초기화한다. */
    cdev_init(&gpio_cdev, &gpio_fops);
    gpio_cdev.owner = THIS_MODULE;
    count = 1;

    err = cdev_add(&gpio_cdev, devno, count);
    if(err < 0) {
        printk("Error : Device Add\n");
        return -1;
    }

    printk(" 'mknod /dev/%s c %d 0'\n", GPIO_DEVICE,GPIO_MAJOR);
    printk(" 'chmod 666 /dev/%s'\n", GPIO_DEVICE);

    map = ioremap(BCM_IO_BASE, 64 * 1024 * 1024); /* 0x400000 */
    if(!map) {
        printk("Error : mapping GPIO memory\n");
        iounmap(map);
        return -EBUSY;
    }

    /* PERI_BASE는 매핑된 메모리의 시작 주소 */
    gpio = (volatile uint32_t *)map;

    /* GPIO 및 RIO 베이스 주소 설정 */
    GPIO_BASE = gpio + (0xD0000 >> 2);      /* GPIO 베이스 주소: 0xD0000 오프셋 */
    RIO_BASE = gpio + (0xe0000 >> 2);       /* RIO 베이스 주소: 0xE0000 오프셋 */
    volatile uint32_t *PAD_BASE = gpio + (0xf0000 >> 2);    /* PAD 베이스 주소: 0xF0000 오프셋 */
    volatile uint32_t *pad = PAD_BASE + 1;  /* PAD 레지스터에 대한 포인터 설정 */

    /* 패드 설정: 해당 핀의 패드에 대한 설정값을 0x10으로 설정(33P) */
    pad[pin] = 0x10;                /* 드라이브 강도(4mA)를 사용 */
    GPIO_SET->OE = 0x01 << pin;     /* 해당 핀을 출력 모드로 설정 */

    return 0;
}

void cleanup_module(void)
{
    dev_t devno = MKDEV(GPIO_MAJOR, GPIO_MINOR);
    unregister_chrdev_region(devno, 1);

    cdev_del(&gpio_cdev);
    if (gpio) {
        iounmap(gpio);
    }

    module_put(THIS_MODULE);
    printk(KERN_INFO "Good-bye module!\n");
}

static int gpio_open(struct inode * inode, struct file * fil)
{
    printk("GPIO Device opened(%d/%d)\n", imajor(inode), iminor(inode));
    return 0;
}

static int gpio_close(struct inode * inode, struct file *fil)
{
    printk("GPIO Device closed(%d)\n", MAJOR(fil->f_path.dentry->d_inode->i_rdev));
    return 0;
}

static ssize_t gpio_read(struct file *inode , char * buff, size_t len, loff_t *off)
{
    int count;
    char msg[BLOCK_SIZE] = {0};

    strcat(msg, " from Kernel");
    count = copy_to_user(buff, msg, strlen(msg)+1); /* 사용자 영역으로 데이터를 보낸다. */

    printk("GPIO Device(%d) read : %s(%d)\n", MAJOR(inode->f_path.dentry->d_inode->i_rdev), msg, count);

    return count;
}

static ssize_t gpio_write(struct file * inode , const char * buff, size_t len, loff_t *off)
{
    short count;
    char msg[BLOCK_SIZE] = {0};
    memset(msg, 0, BLOCK_SIZE);
    count = copy_from_user(msg, buff, len);     /* 사용자 영역으로부터 데이터를 가져온다. */

    /* 제어할 GPIO 핀 번호 및 함수 설정 */
    uint32_t fn = 5;                            /* 해당 핀의 기능을 설정 (5: SYS_RIO)(15p) */

    ((gpioregs*)GPIO_BASE)[pin].ctrl = fn;      /* GPIO 핀을 해당 기능으로 설정 */

    /* RIO SET 레지스터에서 출력 (Out) 설정 */
    (!strcmp(msg,"0"))?(GPIO_CLR->OUT = 0x01 << pin):(GPIO_SET->OUT = 0x01 << pin);
    printk("GPIO Device(%d) write : %s(%ld)\n", MAJOR(inode->f_path.dentry->d_inode->i_rdev),msg, len);

    return count;
}


