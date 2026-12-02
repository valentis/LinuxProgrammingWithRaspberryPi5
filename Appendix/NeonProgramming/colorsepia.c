#include <stdio.h>
#include <stdlib.h> /* malloc() 함수와 free() 함수를 위해서 사용한다. */
#include <string.h> /* memcpy() 함수를 위해서 사용한다. */
#include <fcntl.h> /* O_RDWR 상수를 위해서 사용한다. */
#include <limits.h> /* USHRT_MAX 상수를 위해서 사용한다. */
#include <unistd.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include <arm_neon.h> /* ARM NEON 프로그래밍을 위한 헤더 파일 */

#include "bmpHeader.h"

#define FBDEVFILE "/dev/fb0"
#define USE_NEON    1

/* 이미지 데이터의 경계 검사를 위한 매크로 */
#define LIMIT_UBYTE(n) (n>UCHAR_MAX)?UCHAR_MAX:(n<0)?0:n

/* BMP 파일의 헤더를 분석해서 원하는 정보를 얻기 위한 함수 */
extern int readBmp(char *filename, uint8_t **pData, int *cols, int *rows, int *color);

#if USE_NEON
/* BGR 이미지 데이터를 세피아 톤으로 변환하는 함수 */
void cvtBGR2Sepia(uint8_t *dest, uint8_t *src, int n)
{
    /* Blue 계수 벡터: b = (r*70 + g*136 + b*33) >> 8 */
    uint8x8_t bfac1 = vdup_n_u8(33);
    uint8x8_t bfac2 = vdup_n_u8(137);
    uint8x8_t bfac3 = vdup_n_u8(70);    

    /* Green 계수 벡터: g = (r*89 + g*175 + b*43) >> 8 */
    uint8x8_t gfac1 = vdup_n_u8(43);
    uint8x8_t gfac2 = vdup_n_u8(175);
    uint8x8_t gfac3 = vdup_n_u8(89);

    /* Red 계수 벡터: r = (r*100 + g*197 + b*48) >> 8 */
    uint8x8_t rfac1 = vdup_n_u8(48);
    uint8x8_t rfac2 = vdup_n_u8(197);
    uint8x8_t rfac3 = vdup_n_u8(100);

    n/=8;                               /* 루프는 한 번에 8픽셀씩 처리 */
    for(int i = 0; i < n; i++) {
        uint8x8x3_t bgr = vld3_u8(src); /* 소스에서 BGR 데이터를 로드 */
        uint8x8x3_t gray;               /* 최종 결과를 저장할 구조체 */
        uint16x8_t result1, result2, result3;
        uint16x8_t temp;                /* 계산의 중간 결과 저장 */
        src += 8*3;                     /* 다음 8 픽셀을 처리하기 위해 증가 */

        /* Blue 채널 계산 */
        result1 = vmull_u8(bgr.val[0], bfac1);
        result2 = vmull_u8(bgr.val[1], bfac2);
        result3 = vmull_u8(bgr.val[2], bfac3);
        temp = vqaddq_u16(result1, result2);    /* (B*cb) + (G*cg) 포화(saturation) 해결 */
        temp = vqaddq_u16(temp, result3);       /* + (R*cr) 포화 해결 */
        gray.val[0] = vshrn_n_u16(temp, 8);

        /* Green 채널 계산 */
        result1 = vmull_u8(bgr.val[0], gfac1);
        result2 = vmull_u8(bgr.val[1], gfac2);
        result3 = vmull_u8(bgr.val[2], gfac3);
        temp = vqaddq_u16(result1, result2);    /* (B*cb) + (G*cg) 포화 해결 */
        temp = vqaddq_u16(temp, result3);       /* + (R*cr) 포화 해결 */
        gray.val[1] = vshrn_n_u16(temp, 8);

        /* Red 채널 계산 */
        result1 = vmull_u8(bgr.val[0], rfac1);
        result2 = vmull_u8(bgr.val[1], rfac2);
        result3 = vmull_u8(bgr.val[2], rfac3);
        temp = vqaddq_u16(result1, result2);    /* (B*cb) + (G*cg) 포화 해결 */
        temp = vqaddq_u16(temp, result3);       /* + (R*cr) 포화 해결 */
        gray.val[2] = vshrn_n_u16(temp, 8);

        vst3_u8(dest, gray);                    /* 계산된 결과를 목적지 메모리(dest)에 저장 */
        dest += 8*3;                            /* 다음 계산을 위해 8픽셀 * 3채널 증가*/
    }
}
#else
/* BGR 이미지 데이터를 세피아 톤으로 변환하는 함수 */
void cvtBGR2Sepia(uint8_t *dest, uint8_t *src, int n)
{
    for(int i = 0; i < n; i++) {
        int b = *src++;         /* 파란색(Blue) 값 읽기 */
        int g = *src++;         /* 녹색(Green) 값 읽기 */
        int r = *src++;         /* 빨간색(Red) 값 읽기 */

        /* 세피아 효과 계산해서 저장 */
        uint16_t or = (r * 100 + g * 197 + b * 48) >> 8;
        uint16_t og = (r * 89 + g * 175 + b * 43) >> 8;
        uint16_t ob = (r * 70 + g * 136 + b * 33) >> 8;

        /* 결괏값 경계 검사(클램핑: 0 ~ 255로 제한) */
        *dest++ = LIMIT_UBYTE(ob);
        *dest++ = LIMIT_UBYTE(og);
        *dest++ = LIMIT_UBYTE(or);
    }
}
#endif

#if USE_NEON
/* BGR 이미지 데이터를 그레이스케일로 변환하는 함수 */
void cvtBGR2Gray(uint8_t *dest, uint8_t *src, int n)
{
    /* 그레이스케일 변환 계수: Gray = (B * 77 + G * 151 + R * 28) / 256 */
    uint8x8_t bfac = vdup_n_u8(77);      /* 파란색(Blue) 계수 벡터(77/256 ≈ 0.30) */
    uint8x8_t gfac = vdup_n_u8(151);        /* 녹색(Green) 계수 벡터(151/256 ≈ 0.59) */
    uint8x8_t rfac = vdup_n_u8(28);         /* 빨간색(Red) 계수 벡터(28/256 ≈ 0.11) */

    n /= 8; /* 루프는 한 번에 8픽셀씩 처리하므로, 총 반복 횟수를 계산 */
    for (int i = 0; i < n; i++) {           /* 8픽셀 단위로 루프를 실행 */
        uint8x8x3_t bgr = vld3_u8(src);     /* BGR 데이터를 로드 */
        uint8x8_t result;                   /* 최종 8비트 그레이스케일 결과를 저장 */
        uint16x8_t temp;                    /* 중간 계산 결과를 저장할 16비트 벡터 */
        src += 8 * 3;                       /* 다음 8픽셀을 처리를 위해 8픽셀 * 3채널 증가 */

        temp = vmull_u8(bgr.val[0], bfac);  /* 파란색 값과 계수를 곱하고 결과를 저장 */
        temp = vmlal_u8(temp, bgr.val[1], gfac);    /* 녹색 값과 계수를 곱하고 결과를 저장 */
        temp = vmlal_u8(temp, bgr.val[2], rfac);    /* 적색 값과 계수를 곱하고 결과를 저장 */

        /* 16비트 벡터(temp)의 각 요소를 오른쪽으로 8비트 시프트: 하위 8비트 저장 */
        result = vshrn_n_u16(temp, 8);
        uint8x8x3_t gray;                   /* 결과(그레이스케일) 저장을 위한 구조체 */

        /* 계산된 그레이스케일값(result)을 B, G, R 모든 채널에 복사 */
        gray.val[0] = result;               /* Blue 채널 */
        gray.val[1] = result;               /* Green 채널 */
        gray.val[2] = result;               /* Red 채널 */
        vst3_u8(dest, gray);                /* 3개의 8비트 벡터를 인터리빙하여(BGR...) 저장 */
        dest += 8 * 3;                      /* 다음 8 픽셀을 위해 24바이트(8픽셀 * 3채널) 증가 */
    }
}
#else
/* BGR 이미지 데이터를 그레이스케일로 변환하는 함수 */
void cvtBGR2Gray(uint8_t *dest, uint8_t *src, int n)
{
    for(int i = 0; i < n; i++) {
        int b = *src++;         /* blue */
        int g = *src++;         /* green */
        int r = *src++;         /* red */

        /* 그레이스케일 이미지로 변환: Gray = (R * 28 + G * 151 + B * 77) >> 8 */
        int y = ((r*77) + (g*151) + (b*28))>>8;
        *dest++ = y;            /* 프레임버퍼 출력을 위해 RGB에 모두 같은 값을 대입 */
        *dest++ = y;
        *dest++ = y;
    }
}
#endif

/* RGB를 16비트 색상으로 변경 */
static inline uint16_t makepixel(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}

int main(int argc, char **argv)
{
    int cols, rows, color = 24; /* 프레임버퍼의 가로x 세로의 크기 */
    uint8_t r, g, b, a = 255;
    uint8_t *pData, *pBmpData, *pImageData, *pFbMap;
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
    pImageData = (uint8_t*)malloc(size);

    /* 프레임버퍼에 대한 메모리 맵을 수행한다. */
    pFbMap = (uint8_t*)mmap(0, size, PROT_READ|PROT_WRITE, MAP_SHARED, fbfd, 0);
    if(pFbMap == (uint8_t*)-1) {
        perror("mmap( )");
        return -1;
    }

    /* BMP 파일에서 헤더 정보를 가져온다. */
    if(readBmp(argv[1], &pImageData, &cols, &rows, &color) < 0) {
        perror("readBmp( )");
        return -1;
    }

    cvtBGR2Sepia(pData, pImageData, vinfo.xres*vinfo.yres);
    //    cvtBGR2Gray(pData, pImageData, vinfo.xres*vinfo.yres);
    memset(pBmpData, 0, size);

    /* BMP 이미지 데이터를 프레임버퍼 데이터로 변경 */
    int fb_bytes_per_pixel = vinfo.bits_per_pixel / 8;
    for(int y = 0; y < rows; y++) {
        for(int x = 0; x < cols; x++) {
            int bmp_offset = ((rows - y - 1) * cols + x) * color/8;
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
