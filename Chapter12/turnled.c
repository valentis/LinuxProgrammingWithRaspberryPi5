#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

#define GPIO_LED 18
#define BCM_IO_BASE 0x1F00000000 /* Raspberry Pi 5의 I/O Peripherals 주소 */

/* GPIO 및 RIO 베이스 주소 설정 */
static volatile uint32_t *GPIO_BASE;
static volatile uint32_t *RIO_BASE;
static uint32_t pin = GPIO_LED; /* GPIO 핀 18 사용 */
static volatile uint32_t *gpio; /* gpio는 매핑된 메모리의 시작 주소 */

/* GPIO 레지스터를 표현하는 구조체: GPIO의 상태와 제어를 담당하는 레지스터 포함(19P) */
typedef struct {
    uint32_t status;            /* GPIO 상태 레지스터 */
    uint32_t ctrl;              /* GPIO 제어 레지스터 */
} gpioregs;

/* RIO(입출력) 레지스터를 위한 구조체 정의(34P) */
/* GPIO 핀의 입출력 제어와 관련된 레지스터 포함 */
typedef struct {
    uint32_t OUT;               /* 출력 레지스터 */
    uint32_t OE;                /* 출력 enable 레지스터 */
    uint32_t NOSYNCIN;          /* 입력 레지스터 */
    uint32_t SYNCIN;            /* 동기화된 입력 레지스터 */
} rioregs;

/* RIO 레지스터에 접근하기 위한 매크로 정의 */
#define GPIO_XOR ((rioregs*)(RIO_BASE+(0x1000>>2))) /* XOR 연산을 위한 레지스터 블록 */
#define GPIO_SET ((rioregs*)(RIO_BASE+(0x2000>>2))) /* GPIO 핀을 설정하는 레지스터 블록 */
#define GPIO_CLR ((rioregs*)(RIO_BASE+(0x3000>>2))) /* GPIO 핀을 클리어하는 레지스터 블록 */

int main(int argc, char **argv)
{
    int fd = open("/dev/mem", O_RDWR | O_SYNC);
    uint32_t *map;
    if ((map = (uint32_t *)mmap(NULL, 64 * 1024 * 1024, PROT_READ | PROT_WRITE, MAP_SHARED, fd, BCM_IO_BASE))
                == MAP_FAILED) {
        printf("mmap failed: %s\n", strerror(errno));
        return (-1);
    }

    /* PERI_BASE는 매핑된 메모리의 시작 주소 */
    gpio = (volatile uint32_t *)map;

    GPIO_BASE = gpio + (0xD0000 >> 2);          /* GPIO 베이스 주소: 0xD0000 오프셋 */
    RIO_BASE = gpio + (0xe0000 >> 2);           /* RIO 베이스 주소: 0xE0000 오프셋 */
    volatile uint32_t *PAD_BASE = gpio + (0xf0000 >> 2);    /* PAD 베이스 주소: 0xF0000 오프셋 */
    volatile uint32_t *pad = PAD_BASE + 1;      /* PAD 레지스터에 대한 포인터 설정 */

    /* 패드 설정: 해당 핀의 패드에 대한 설정값을 0x10으로 설정(33P) */
    pad[pin] = 0x10;                            /* 드라이브 강도(4mA)를 사용 */
    GPIO_SET->OE = 0x01 << pin;                 /* 해당 핀을 출력 모드로 설정 */

    /* 제어할 GPIO 핀 번호 및 함수 설정 */
    uint32_t fn = 5;                            /* 해당 핀의 기능을 설정 (5: SYS_RIO)(15p) */
    ((gpioregs*)GPIO_BASE)[pin].ctrl = fn;      /* GPIO 핀을 해당 기능으로 설정 */

    while (1) {
        GPIO_CLR->OUT = 0x01 << GPIO_LED;
        sleep(1);
        GPIO_SET->OUT = 0x01 << GPIO_LED;
        sleep(1);
    }

    close(fd);
    return (EXIT_SUCCESS);
}
    
