#include <stdio.h>
#include <stdlib.h> /* malloc() 함수와 free() 함수를 위해서 사용한다. */
#include <string.h> /* memcpy() 함수를 위해서 사용한다. */
#include <fcntl.h> /* O_RDWR 상수를 위해서 사용한다. */
#include <limits.h> /* USHRT_MAX 상수를 위해서 사용한다. */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

#include "bmpHeader.h"

#define FBDEVFILE "/dev/fb0"

/* 이미지 데이터의 경계 검사를 위한 매크로 */
#define LIMIT_UBYTE(n) (n>UCHAR_MAX)?UCHAR_MAX:(n<0)?0:n

/* BMP 파일의 헤더를 분석해서 원하는 정보를 얻기 위한 함수 */
extern int readBmp(char *filename, uint8_t **pData, int *cols, int *rows, int *color);

/* RGB를 16비트 색상으로 변경 */
static inline uint16_t makepixel(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}

int main(int argc, char **argv)
{
    int cols, rows, color = 24; /* 프레임버퍼의 가로x 세로의 크기 */
    uint8_t r, g, b, a = 255;
    uint8_t *pData, *pBmpData, *pFbMap;
    struct fb_var_screeninfo vinfo;
    int fbfd;

    if(argc != 2) {
        printf("Usage: ./%s xxx.bmp\n", argv[0]);
        return 0;
    }

    /* 프레임버퍼를 연다. */
    fbfd = open(FBDEVFILE, O_RDWR);
    if(fbfd < 0) {
        perror("open( )");
        return -1;
    }

    /* 현재 프레임버퍼에 대한 화면 정보를 얻어온다. */
    if(ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo) < 0) {
        perror("ioctl( ) : FBIOGET_VSCREENINFO");
        return -1;
    }

    uint32_t size = vinfo.xres * vinfo.yres * sizeof(uint8_t) * vinfo.bits_per_pixel/8;

    /* BMP 출력을 위한 변수의 메모리 할당 */
    pBmpData = (uint8_t*)malloc(size);
    pData = (uint8_t*)malloc(size);

    /* 프레임버퍼에 대한 메모리 맵을 수행한다. */
    pFbMap = (uint8_t*)mmap(0, size, PROT_READ|PROT_WRITE, MAP_SHARED, fbfd, 0);
    if(pFbMap == (uint8_t*)-1) {
        perror("mmap( )");
        return -1;
    }

    /* BMP 파일에서 헤더 정보를 가져온다. */
    if(readBmp(argv[1], &pData, &cols, &rows, &color) < 0) {
        perror("readBmp( )");
        return -1;
    }

    /* BMP 이미지 데이터를 프레임버퍼 데이터로 변경 */
    int fb_bytes_per_pixel = vinfo.bits_per_pixel / 8;
    /* BMP의 4바이트(32비트) 경계 패딩을 고려한 1줄(가로)의 실제 바이트 수 계산 */
    int bmp_pitch = (cols * 3 + 3) & ~3;

    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            /* BMP 이미지는 상하가 뒤집혀(Bottom-Up) 있으므로 아래(rows-1)에서부터 읽어옴 */
            /* 패딩이 포함된 bmp_pitch를 곱해야 이미지가 기울어지지 않음 */
            int bmp_offset = (rows - y - 1) * bmp_pitch + (x * 3);
            int fb_offset = (y * vinfo.xres + x) * fb_bytes_per_pixel;

            /* BMP 이미지는 뒤집혀 있기 때문에 BGR 형태로 가져온다. */
            b = LIMIT_UBYTE(pData[bmp_offset + 0]);
            g = LIMIT_UBYTE(pData[bmp_offset + 1]);
            r = LIMIT_UBYTE(pData[bmp_offset + 2]);

            if(vinfo.bits_per_pixel == 16) {
                uint16_t color16 = makepixel(r, g, b);
                ((uint16_t*)(pBmpData + fb_offset))[0] = color16;
            } else if (vinfo.bits_per_pixel == 24 || vinfo.bits_per_pixel == 32) {
                pBmpData[fb_offset] = b;
                pBmpData[fb_offset + 1] = g;
                pBmpData[fb_offset + 2] = r;
                if (vinfo.bits_per_pixel == 32) pBmpData[fb_offset + 3] = a;
            }
        }
    }

    /* 앞에서 생성한 BMP 데이터를 프레임버퍼의 메모리 공간으로 복사 */
    memcpy(pFbMap, pBmpData, size);

    /* 프레임버퍼 파일을 닫고 이미지 데이터를 위해서 사용한 메모리를 해제 */
    munmap(pFbMap, size);
    free(pBmpData);
    free(pData);

    close(fbfd); /* 프레임버퍼를 위한 디바이스 파일 닫기 */

    return 0;
}
