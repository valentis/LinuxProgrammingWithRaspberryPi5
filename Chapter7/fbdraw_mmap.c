#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

#define FBDEVICE "/dev/fb0"

struct fb_var_screeninfo vinfo;

/* RGB를 16비트 색상으로 변경 */
static inline uint16_t makepixel(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}

/* 점을 그린다. */
static inline void drawpoint(int fd, int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    /* 이동 위치: offset = (X의_위치 + Y의_위치 x 해상도의_넓이) x 색상의_바이트수 */
    int offset = (x + y*vinfo.xres)*vinfo.bits_per_pixel/8;
    lseek(fd, offset, SEEK_SET); /* 색상 출력을 위한 계산된 위치로 이동 */

    if(vinfo.bits_per_pixel == 16) {
        uint16_t color = makepixel(r, g, b);
        write(fd, &color, sizeof(uint16_t));
    } else if (vinfo.bits_per_pixel == 24 || vinfo.bits_per_pixel == 32) {
        const uint8_t a = 0xFF;
        write(fd, &b, sizeof(uint8_t));
        write(fd, &g, sizeof(uint8_t));
        write(fd, &r, sizeof(uint8_t));
        if(vinfo.bits_per_pixel == 32) write(fd, &a, sizeof(uint8_t));
    }
}

/* 원을 그린다. */
static void drawcircle(int fd, int center_x, int center_y, int radius, uint8_t r, uint8_t g, uint8_t b)
{
    int x = radius, y = 0;
    int radiusError = 1 - x;

    /* 순환문을 이용해서 원을 그리기: 정숫값을 계산해서 원 그리기 */
    while(x >= y) {
        drawpoint(fd, x + center_x, y + center_y, r, g, b);
        drawpoint(fd, y + center_x, x + center_y, r, g, b);
        drawpoint(fd, -x + center_x, y + center_y, r, g, b);
        drawpoint(fd, -y + center_x, x + center_y, r, g, b);
        drawpoint(fd, -x + center_x, -y + center_y, r, g, b);
        drawpoint(fd, -y + center_x, -x + center_y, r, g, b);
        drawpoint(fd, x + center_x, -y + center_y, r, g, b);
        drawpoint(fd, y + center_x, -x + center_y, r, g, b);
        y++;
        if (radiusError < 0) {
            radiusError += 2 * y + 1;
        } else {
            x--;
            radiusError += 2 * (y - x + 1);
        }
    }
}

/* 면을 그린다. */
static void __attribute__((unused)) drawface(int fd, int start_x, int start_y, int end_x, int end_y, uint8_t r, uint8_t g, uint8_t b)
{
    if(end_x == 0) end_x = vinfo.xres;
    if(end_y == 0) end_y = vinfo.yres;
    /* 2개의 for 루프를 이용해서 점을 연속해서 출력하면 면이 그려진다. */
    for(int x = start_x; x < end_x; x++)
        for(int y = start_y; y < end_y; y++)
            drawpoint(fd, x, y, r, g, b);
}

/* mmap( ) 함수를 이용해서 면을 그린다. */
static void drawfacemmap(int fd, int start_x, int start_y, int end_x, int end_y, \
        uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t *pfb, a = 0xFF;
    int bytesPerPixel = vinfo.bits_per_pixel/8, offset;
    if(end_x == 0) end_x = vinfo.xres;
    if(end_y == 0) end_y = vinfo.yres;
    /* mmap( ) 함수를 이용해서 메모리맵을 작성한다. */
    pfb = (uint8_t*)mmap(0, vinfo.xres * vinfo.yres * bytesPerPixel, \
            PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    /* 2개의 for 루프를 이용해서 면을 그린다. */
    for (int y = start_y; y < end_y; y++) {
        for (int x = start_x; x < end_x; x++) {
            offset = (x + y * vinfo.xres) * bytesPerPixel; /* 출력 위치 계산 */
            if (vinfo.bits_per_pixel == 16) { /* 16비트 색상 출력 */
                uint16_t color = makepixel(r, g, b);
                ((uint16_t*)(pfb+offset))[0] = color;
            } else if (vinfo.bits_per_pixel == 24 || vinfo.bits_per_pixel == 32) {
                pfb[offset] = b;
                pfb[offset + 1] = g;
                pfb[offset + 2] = r;
                if(vinfo.bits_per_pixel == 32) pfb[offset + 3]= a;
            }
        }
    }
    /* 사용이 끝난 메모리 매핑을 해제한다. */
    munmap(pfb, vinfo.xres * vinfo.yres * bytesPerPixel);
}

/* 선을 그린다. */
static inline void drawline(int fd, int start_x, int end_x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    /* for 루프를 이용해서 점을 이어서 선을 그린다. */
    for(int x = start_x; x < end_x; x++)
        drawpoint(fd, x, y, r, g, b);
}

int main(int argc, char** argv)
{
    int fbfd;
    fbfd = open(FBDEVICE, O_RDWR); /* 사용할 프레임버퍼 디바이스를 연다. */
    if(fbfd < 0) {
        perror("Error: cannot open framebuffer device");
        return -1;
    }

    /* 현재 프레임버퍼에 대한 화면 정보를 얻어온다. */
    if(ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo) < 0) {
        perror("Error reading fixed information");
        return -1;
    }

    drawfacemmap(fbfd, 0, 0, 0, 0, 255, 255, 0); /* 노란색(Yellow)을 출력 */

    drawpoint(fbfd, 50, 50, 255, 0, 0); /* 빨간색(Red) 점을 출력 */
    drawpoint(fbfd, 100, 100, 0, 255, 0); /* 녹색(Green) 점을 출력 */
    drawpoint(fbfd, 150, 150, 0, 0, 255); /* 파란색(Blue) 점을 출력 */

    drawcircle(fbfd, 200, 200, 100, 255, 0, 255); /* 자홍색(Magenta)을 출력 */
    drawline(fbfd, 0, 100, 200, 0, 255, 255); /* 시안Cy(an) 색상을 출력 */

    close(fbfd); /* 사용이 끝난 프레임버퍼 디바이스를 닫는다. */

    return 0;
}
