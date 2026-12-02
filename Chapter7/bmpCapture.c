#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>              /* 저수준(Low level) I/O를 위해 사용 */
#include <sys/mman.h>
#include <sys/ioctl.h>          /* 디바이스 파일의 제어를 위해 사용 */
#include <linux/fb.h>           /* 프레임버퍼를 위한 헤더 파일 */
#include <linux/videodev2.h>    /* Video4Linux2를 위한 헤더 파일 */

#include "bmpHeader.h"

#define VIDEODEV    "/dev/video0" /* 카메라를 위한 디바이스 파일 */
#define FBDEV       "/dev/fb0"  /* 프레임버퍼를 위한 디바이스 파일 */
#define WIDTH       800         /* 캡처할 영상의 가로 해상도 */
#define HEIGHT      600         /* 캡처할 영상의 세로 해상도 */
#define BUFFER_COUNT 4          /* V4L2 버퍼 개수 */
#define NUMCOLOR    3

/* 클리핑 매크로 (0 이하는 0, 255 이상은 255로 제한) */
#define CLIP(x) ((x) < 0 ? 0 : ((x) > 255 ? 255 : (x)))

/* Video4Linux에서 사용할 영상을 저장하기 위한 버퍼를 위한 구조체 */
struct buffer {
    void * start; /* 버퍼 시작 주소 */
    size_t length; /* 버퍼 길이 */
};

static volatile int cond = 1; /* 종료 플래그: 시그널 핸들러에서 변경 */
static struct fb_var_screeninfo vinfo; /* 프레임버퍼의 정보 저장을 위한 구조체 */

static void sigHandler(int signo) /* 시그널 핸들러 함수(Ctrl+C 처리) */
{
    cond = 0; /* 종료 플래그 설정 */
}

void saveImage(uint8_t *bmp_data)
{
    FILE *fp;
    int padding_bytes = (4 - ((WIDTH * NUMCOLOR) % 4)) % 4;
    int row_size = (WIDTH * NUMCOLOR) + padding_bytes;
    uint32_t image_size = row_size * HEIGHT;
    uint32_t file_size = image_size + sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    BITMAPFILEHEADER bmpFileHeader;
    BITMAPINFOHEADER bmpInfoHeader;

    /* BITMAPFILEHEADER 구조체에 BMP 파일 정보 설정 */
    memset(&bmpFileHeader, 0, sizeof(BITMAPFILEHEADER));
    bmpFileHeader.bfType = 0x4d42;      /* (uint16_t )('B' | 'M' << 8와 같다. */
    bmpFileHeader.bfSize = file_size;
    bmpFileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

    /* BITMAPINFOHEADER 구조체에 BMP 이미지 정보 설정 */
    memset(&bmpInfoHeader, 0, sizeof(BITMAPINFOHEADER));
    bmpInfoHeader.biSize = sizeof(BITMAPINFOHEADER);    /* 40바이트의 크기 */
    bmpInfoHeader.biWidth = WIDTH;
    bmpInfoHeader.biHeight = HEIGHT;
    bmpInfoHeader.biPlanes = 1;
    bmpInfoHeader.biBitCount = NUMCOLOR*8;
    bmpInfoHeader.biSizeImage= image_size;

    /* 저장을 위한 이미지 파일 오픈 */
    if((fp = fopen("capture.bmp", "wb")) == NULL) {
        fprintf(stderr, "Error : Failed to open file...\n");

        exit(EXIT_FAILURE);
    }

    /* BMP 파일(BITMAPFILEHEADER) 정보 저장 */
    fwrite((void*)&bmpFileHeader, sizeof(bmpFileHeader), 1, fp);

    /* BMP 이미지(BITMAPINFOHEADER) 정보 저장 */
    fwrite((void*)&bmpInfoHeader, sizeof(bmpInfoHeader), 1, fp);

    /* BMP 데이터 저장 */
    fwrite(bmp_data, sizeof(uint8_t ), image_size, fp);
    fclose(fp);
}

/* YUYV 데이터를 RGB565로 변환하고 프레임버퍼에 출력하는 함수 */
void display_frame(uint16_t *fbp, uint8_t *data)
{
    int x_offset, y_offset;                         /* 화면 중앙 정렬을 위한 오프셋 */
    uint8_t Y1, U, Y2, V;                           /* YUYV 색상값 */
    int R1, G1, B1, R2, G2, B2;                     /* RGB 색상값 */
    uint16_t pixel1, pixel2;                        /* RGB565 픽셀값 */
    int bmp_offset;
    uint8_t bmp_data[NUMCOLOR*WIDTH*HEIGHT];        /* 이미지 저장을 위한 변수 */

    /* 화면 중앙 정렬을 위한 오프셋 계산 */
    x_offset = (vinfo.xres - WIDTH) / 2;            /* 수평 오프셋 */
    y_offset = (vinfo.yres - HEIGHT) / 2;           /* 수직 오프셋 */

    /* YUYV 데이터를 RGB565로 변환하여 프레임버퍼에 출력 */
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x += 2) {
            /* YUYV 픽셀 데이터 추출 */
            Y1 = data[(y * WIDTH + x) * 2] ;        /* 첫 번째 Y값 */
            U = data[(y * WIDTH + x) * 2 + 1];      /* U값 */
            Y2 = data[(y * WIDTH + x + 1) * 2];     /* 두 번째 Y값 */
            V = data[(y * WIDTH + x + 1) * 2 + 1 ]; /* V 값 */

            /* YUV에서 RGB로 변환하는 수식 적용 */
            R1 = Y1 + 1.402 * (V - 128);
            G1 = Y1 - 0.344136 * (U - 128) - 0.714136 * (V - 128);
            B1 = Y1 + 1.772 * (U - 128);

            R2 = Y2 + 1.402 * (V - 128);
            G2 = Y2 - 0.344136 * (U - 128) - 0.714136 * (V - 128);
            B2 = Y2 + 1.772 * (U - 128);

            /* 클리핑(Clipping) 적용: 0~255 사이로 제한 */ 
            R1 = CLIP(R1); G1 = CLIP(G1); B1 = CLIP(B1); 
            R2 = CLIP(R2); G2 = CLIP(G2); B2 = CLIP(B2);

            /* RGB 값을 RGB565 16비트값으로 변환 */
            pixel1 = ((R1 & 0xF8) << 8) | ((G1 & 0xFC) << 3) | (B1 >> 3);
            pixel2 = ((R2 & 0xF8) << 8) | ((G2 & 0xFC) << 3) | (B2 >> 3);

            /* 프레임버퍼에 RGB565 픽셀 데이터 저장 */
            fbp[(y + y_offset) * vinfo.xres + (x + x_offset)] = pixel1;     /* 첫 번째 픽셀 */
            fbp[(y + y_offset) * vinfo.xres + (x + x_offset + 1)] = pixel2; /* 두 번째 픽셀 */

            /* BMP 이미지 데이터 */
            bmp_offset = ((HEIGHT - y - 1) * WIDTH + x) * 3;
            bmp_data[bmp_offset + 0] = (uint8_t)B1;
            bmp_data[bmp_offset + 1] = (uint8_t)G1;
            bmp_data[bmp_offset + 2] = (uint8_t)R1;

            bmp_offset = ((HEIGHT - y - 1) * WIDTH + x + 1) * 3;
            bmp_data[bmp_offset + 0] = (uint8_t)B2;
            bmp_data[bmp_offset + 1] = (uint8_t)G2;
            bmp_data[bmp_offset + 2] = (uint8_t)R2;
        }
    }

    /* 이미지 데이터를 BMP 파일로 저장한다. */
    saveImage(bmp_data);
}


int main(int argc, char **argv)
{
    uint16_t *rgbBuffer; /* RGB 데이터를 저장할 버퍼 포인터 */
    uint16_t *fbPtr; /* 프레임버퍼 메모리 포인터 */
    int v4l2_fd, fb_fd; /* V4L2 장치 및 프레임버퍼 파일 디스크립터 */
    int fbSize; /* 프레임버퍼 메모리 크기 */
    struct buffer buffers[BUFFER_COUNT]; /* V4L2 버퍼 배열 */
    struct v4l2_buffer buf; /* V4L2 버퍼 정보 구조체 */
    struct v4l2_format format; /* V4L2 포맷 설정 구조체 */
    struct v4l2_requestbuffers reqbuf; /* V4L2 버퍼 요청 구조체 */
    enum v4l2_buf_type type; /* V4L2 버퍼 타입 */

    signal(SIGINT, sigHandler); /* 시그널 핸들러 등록 (Ctrl+C 처리) */

    /* 프레임버퍼 설정 */
    fb_fd = open(FBDEV, O_RDWR); /* 프레임버퍼 장치 열기 */
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo); /* 프레임버퍼 정보 가져오기 */

    /* 프레임버퍼 크기 계산 */
    fbSize = vinfo.yres_virtual * vinfo.xres_virtual * vinfo.bits_per_pixel / 8;

    /* 프레임버퍼를 메모리에 매핑 */
    fbPtr = (uint16_t *)mmap(0, fbSize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);

    /* V4L2 설정 */
    v4l2_fd = open(VIDEODEV, O_RDWR); /* V4L2 비디오 장치 열기 */
    memset(&format, 0, sizeof(format)); /* 포맷 구조체 초기화 */
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; /* 캡처 타입 설정 */
    format.fmt.pix.width = WIDTH; /* 영상 가로 해상도 */
    format.fmt.pix.height = HEIGHT; /* 영상 세로 해상도 */
    format.fmt.pix.pixelformat = V4L2_PIX_FMT_YUYV; /* YUYV 포맷 설정 */
    format.fmt.pix.field = V4L2_FIELD_NONE; /* 필드 설정 */

    ioctl(v4l2_fd, VIDIOC_S_FMT, &format); /* 포맷 설정 적용 */
    memset(&reqbuf, 0, sizeof(reqbuf)); /* 버퍼 요청 구조체 초기화 */
    reqbuf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; /* 캡처 타입 설정 */
    reqbuf.memory = V4L2_MEMORY_MMAP; /* 메모리 매핑 방식 설정 */
    reqbuf.count = BUFFER_COUNT; /* 버퍼 개수 설정 */

    ioctl(v4l2_fd, VIDIOC_REQBUFS, &reqbuf); /* 버퍼 요청 */
    for (int i = 0; i < BUFFER_COUNT; i++) { /* V4L2 버퍼 매핑 */
        memset(&buf, 0, sizeof(buf)); /* 버퍼 정보 구조체 초기화 */
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; /* 캡처 타입 설정 */
        buf.memory = V4L2_MEMORY_MMAP; /* 메모리 매핑 방식 설정 */
        buf.index = i; /* 버퍼 인덱스 설정 */
        ioctl(v4l2_fd, VIDIOC_QUERYBUF, &buf); /* 버퍼 정보 획득 */
        buffers[i].length = buf.length; /* 버퍼 크기 저장 */
        buffers[i].start = mmap(0, buf.length, PROT_READ | PROT_WRITE, \
                MAP_SHARED, v4l2_fd, buf.m.offset);
        ioctl(v4l2_fd, VIDIOC_QBUF, &buf); /* 큐에 버퍼 넣기 */
    }

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(v4l2_fd, VIDIOC_STREAMON, &type); /* 캡처 시작 */

    rgbBuffer = (uint16_t *)malloc(fbSize); /* RGB 데이터 저장할 버퍼 생성 */
    while (cond) { /* 영상 캡처 및 출력 루프 */
    memset(&buf, 0, sizeof(buf)); /* 버퍼 정보 초기화 */
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; /* 캡처 타입 설정 */
    buf.memory = V4L2_MEMORY_MMAP; /* 메모리 매핑 방식 설정 */
    ioctl(v4l2_fd, VIDIOC_DQBUF, &buf); /* 큐에서 버퍼 가져오기 */

    /* YUYV → RGB565 변환 후 프레임버퍼에 출력 */
    display_frame(rgbBuffer, buffers[buf.index].start);
    memcpy(fbPtr, rgbBuffer, fbSize); /* 프레임버퍼에 데이터 복사 */
    ioctl(v4l2_fd, VIDIOC_QBUF, &buf); /* 버퍼를 큐에 넣기 */
    }

    printf("\nGood Bye!!!\n");

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(v4l2_fd, VIDIOC_STREAMOFF, &type); /* 캡처 종료 */

    for (int i = 0; i < BUFFER_COUNT; i++) { /* 메모리 매핑 해제 */
        munmap(buffers[i].start, buffers[i].length);
    }
    munmap(fbPtr, fbSize);
    free(rgbBuffer); /* 메모리 해제 */
    close(v4l2_fd); /* 파일 디스크립터 닫기 */
    close(fb_fd);

    return EXIT_SUCCESS;
}
