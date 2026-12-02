#include <linux/fs.h>       /* open( ), read( ), write( ), close( ) 커널 함수 */
#include <linux/cdev.h>     /* 문자 디바이스 */
#include <linux/module.h>
#include <linux/io.h>       /* ioremap( ), iounmap( ) 커널 함수 */
#include <asm/uaccess.h>    /* copy_to_user( ), copy_from_user( ) 커널 함수 */
#include <linux/gpio.h>     /* GPIO 함수 */

MODULE_LICENSE("GPL");
MODULE_AUTHOR("YoungJin Suh");
MODULE_DESCRIPTION("Raspberry Pi GPIO LED Device Module");

/* 디바이스 번호 : $ cat /sys/kernel/debug/gpio */
#define GPIO_MAJOR 200          /* 장치 메이저 번호(200번 사용) */
#define GPIO_MINOR 0            /* 장치 마이너 번호(0번 사용) */
#define GPIO_DEVICE "gpioled"   /* 장치 파일 이름(/dev/gpioled) */
#define GPIO_LED 587            /* 사용할 GPIO 핀 번호(18번 핀 사용) */
#define BCM_IO_BASE 0x1F00000000    /* Raspberry Pi 5의 I/O Peripherals 주소 */

static int gpio_open(struct inode *, struct file *);
static ssize_t gpio_read(struct file *, char *, size_t, loff_t *);
static ssize_t gpio_write(struct file *, const char *, size_t, loff_t *);
static int gpio_close(struct inode *, struct file *);

/* 파일 연산 구조체 정의: 장치 드라이버의 각 연산에 대한 함수 포인터를 정의 */
static struct file_operations gpio_fops = {
    .owner = THIS_MODULE,       /* 이 구조체를 소유한 모듈(현재 모듈) */
    .read = gpio_read,          /* 읽기 연산 함수 지정 */
    .write = gpio_write,        /* 쓰기 연산 함수 지정 */
    .open = gpio_open,          /* 열기 연산 함수 지정 */
    .release = gpio_close,      /* 닫기 연산 함수 지정 */
};

struct cdev gpio_cdev;          /* 문자 디바이스 구조체 정의 */

/* ~ 이제 사용하지 않으므로 중간 내용 삭제 ~ */

int init_module(void)
{
    dev_t devno;
    unsigned int count;
    /* 함수 내에서 사용하지 않으므로 삭제 */
    //static void *map; 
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

    printk("'mknod /dev/%s c %d 0'\n", GPIO_DEVICE, GPIO_MAJOR);
    printk("'chmod 666 /dev/%s'\n", GPIO_DEVICE);

    /* GPIO 사용을 요청한다. */
    gpio_request(GPIO_LED, "LED");
    gpio_direction_output(GPIO_LED, 0);

    return 0;
}

void cleanup_module(void)
{
    dev_t devno = MKDEV(GPIO_MAJOR, GPIO_MINOR);
    unregister_chrdev_region(devno, 1);
    cdev_del(&gpio_cdev);

    /* 더 이상 사용이 필요 없는 경우 관련 자원을 해제한다. */
    gpio_free(GPIO_LED);
    gpio_direction_output(GPIO_LED, 0);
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

static ssize_t gpio_write(struct file *inode, const char *buff, size_t len, loff_t *off)
{
    short count;
    char msg[BLOCK_SIZE] = {0};
    memset(msg, 0, BLOCK_SIZE);
    count = copy_from_user(msg, buff, len); /* 사용자 영역으로부터 데이터를 가져온다. */

    /* LED를 설정한다. */
    gpio_set_value(GPIO_LED, (!strcmp(msg, "0"))?0:1);
    printk("GPIO Device(%d) write : %s(%ld)\n",
            MAJOR(inode->f_path.dentry->d_inode->i_rdev), msg, len);

    return count;
}
