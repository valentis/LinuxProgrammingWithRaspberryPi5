#ifndef __BMP_FILE_H__
#define __BMP_FILE_H__

#include <stdint.h>

typedef struct __attribute__((__packed__)) {
    uint16_t bfType;            /* BM 표시: "BM" (2글자) 문자 */
    uint32_t bfSize;            /* 파일 크기: 4바이트 정수 */
    uint16_t bfReserved1;       /* 추후의 확장을 위해 필드(reserved) */
    uint16_t bfReserved2;       /* 추후의 확장을 위해 필드(reserved) */
    uint32_t bfOffBits;         /* 실제 이미지까지의 오프셋: 바이트 */
} BITMAPFILEHEADER;             /* BMP 파일 정보 저장을 위한 구조체 */

typedef struct {
    uint32_t biSize;            /* 현 구조체의 크기: 4바이트 */
    uint32_t biWidth;           /* 이미지의 폭(픽셀 단위): 4바이트 */
    uint32_t biHeight;          /* 이미지의 높이(픽셀 단위): 4바이트 */
    uint16_t biPlanes;          /* 비트 플레인 수(항상1): 2바이트 */
    uint16_t biBitCount;        /* 픽셀당 비트 수: 2바이트 */
    uint32_t biCompression;     /* 압축 유형: 4바이트 */
    uint32_t biSizeImage;       /* 이미지의 크기(압축 전 바이트 단위): 4바이트 */
    uint32_t biXPelsPerMeter;   /* 가로 해상도: 4바이트 */
    uint32_t biYPelsPerMeter;   /* 세로 해상도: 4바이트 */
    uint32_t biClrUsed;         /* 실제 사용되는 색상 수: 4바이트 */
    uint32_t biClrImportant;    /* 중요한 색상 인덱스(0인 경우 전체): 4바이트 */
} BITMAPINFOHEADER;             /* BMP 이미지 데이터를 위한 구조체 */

typedef struct {
    uint8_t rgbBlue;            /* 파란색을 위한 요소 */
    uint8_t rgbGreen;           /* 녹색을 위한 요소 */
    uint8_t rgbRed;             /* 빨간색을 위한 요소 */
    uint8_t rgbReserved;        /* 투명도(알파값) 등을 위한 예약 공간 */
} RGBQUAD;                      /* 색상 팔레트를 위한 구조체 */

#endif /* __BMP_FILE_H__ */
