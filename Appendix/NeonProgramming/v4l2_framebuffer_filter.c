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
#include <arm_neon.h> /* ARM NEON 프로그래밍을 위한 헤더 파일 */

#define VIDEODEV    "/dev/video0" /* 카메라를 위한 디바이스 파일 */
#define FBDEV       "/dev/fb0"  /* 프레임버퍼를 위한 디바이스 파일 */
#define WIDTH       800         /* 캡처할 영상의 가로 해상도 */
#define HEIGHT      600         /* 캡처할 영상의 세로 해상도 */
#define BUFFER_COUNT 4          /* V4L2 버퍼 개수 */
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

/* YUYV 데이터를 RGB565로 변환하고 프레임버퍼에 출력하는 함수 */
void display_frame(uint16_t *fbp, uint8_t *data)
{
    const int width = WIDTH; /* 입력 이미지 너비 */
    const int height = HEIGHT; /* 입력 이미지 높이 */
    int bytes_per_pixel = vinfo.bits_per_pixel / 8; /* 출력 픽셀당 바이트 수 (RGB565 = 2) */

    const uint8_t* in = (const uint8_t*)data; /* 입력 YUYV 데이터 포인터 */
    int16x8_t const half = vdupq_n_s16(128); /* NEON 상수: U, V 오프셋 계산용 (128) */

    for (int i = 0, j = 0; i < width * height * 2; i += 32, j += (16 * bytes_per_pixel)) {
        /* 라인 끝 처리(프레임버퍼 패딩 건너뛰기): YUYV 한 줄의 크기는 width * 2 바이트*/
        if (i > 0 && (i % (width * 2)) == 0) {
            j += (vinfo.xres - width) * bytes_per_pixel; /* 다음 줄의 시작 위치로 이동 */
        }

        const uint8_t *tmpData = in + i; /* 현재 처리할 YUYV 데이터의 시작 주소 */
        uint8_t *out_ptr_byte = (uint8_t *)fbp + j; /* 출력 위치 계산 */
        uint8x8x4_t yuyv = vld4_u8(tmpData); /* YUYV 성분 로드 및 분리 */

        /* 데이터 타입 확장 (uint8 -> int16) 및 U/V 오프셋 계산 */
        int16x8_t y0 = (int16x8_t)vmovl_u8(yuyv.val[0]); /* 홀수 픽셀 Y */
        int16x8_t y1 = (int16x8_t)vmovl_u8(yuyv.val[2]); /* 짝수 픽셀 Y */

        /* U, V 값들을 int16로 확장하고 128을 빼서 오프셋 계산 (U' = U-128, V=' V-128) */
        int16x8_t u = vsubq_s16((int16x8_t)vmovl_u8(yuyv.val[1]), half); /* U' */
        int16x8_t v = vsubq_s16((int16x8_t)vmovl_u8(yuyv.val[3]), half); /* V' */

        /* YUV -> RGB 중간값 계산 (int32 정밀도, 기존 코드 계수 유지) */
        /* Blue Term = (coeff * U') >> 8 */
        int32x4_t bL = vshrq_n_s32(vmull_n_s16(vget_low_s16(u), 517), 8);
        int32x4_t bH = vshrq_n_s32(vmull_n_s16(vget_high_s16(u), (int16_t)512), 8);

        /* Green Term = (coeff1 * U' + coeff2 * V') >> 8 */
        int32x4_t gL_u_part = vmull_n_s16(vget_low_s16(u), -86);
        int32x4_t gL_v_part = vmull_n_s16(vget_low_s16(v), -179);
        int32x4_t gL = vshrq_n_s32(vaddq_s32(gL_u_part, gL_v_part), 8);

        int32x4_t gH_u_part = vmull_n_s16(vget_high_s16(u), (int16_t)-100);
        int32x4_t gH_v_part = vmull_n_s16(vget_high_s16(v), (int16_t)-208);
        int32x4_t gH = vshrq_n_s32(vaddq_s32(gH_u_part, gH_v_part), 8);

        /* Red Term = (coeff * V') >> 8 */
        int32x4_t rL = vshrq_n_s32(vmull_n_s16(vget_low_s16(v), 409), 8);
        int32x4_t rH = vshrq_n_s32(vmull_n_s16(vget_high_s16(v), (int16_t)409), 8);

        /* Y 요소 처리(int16 -> int32 확장) */
        int32x4_t y0L = vmovl_s16(vget_low_s16(y0)); /* Y0 하위 */
        int32x4_t y0H = vmovl_s16(vget_high_s16(y0)); /* Y0 상위 */
        int32x4_t y1L = vmovl_s16(vget_low_s16(y1)); /* Y1 하위 */
        int32x4_t y1H = vmovl_s16(vget_high_s16(y1)); /* Y1 상위 */

        /* 최종 RGB 값 계산 및 클램핑 (0-255), uint8로 변환 */
        /* 홀수 픽셀 (Y0 기반) RGB 값 계산 */
        uint8x8_t c0 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y0L, bL)),
                    vqmovun_s32(vaddq_s32(y0H, bH)))); /* B = Y0 + Blue */
        uint8x8_t c1 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y0L, gL)),
                    vqmovun_s32(vaddq_s32(y0H, gH)))); /* G = Y0 + Green */
        uint8x8_t c2 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y0L, rL)),
                    vqmovun_s32(vaddq_s32(y0H, rH)))); /* R = Y0 + Red */
        c2 = vcgt_u8(c2, vmov_n_u8(64)); /* Red의 값이 64보다 크면 255, 아니면 0 */

        /* 짝수 픽셀(Y1 기반) RGB값 계산 */
        uint8x8_t c3 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y1L, bL)),
                    vqmovun_s32(vaddq_s32(y1H, bH)))); /* B = Y1 + Blue */
        uint8x8_t c4 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y1L, gL)),
                    vqmovun_s32(vaddq_s32(y1H, gH)))); /* G = Y1 + Green */
        uint8x8_t c5 = vmovn_u16(vcombine_u16(vqmovun_s32(vaddq_s32(y1L, rL)),
                    vqmovun_s32(vaddq_s32(y1H, rH)))); /* R = Y1 + Red */
        c5 = vcgt_u8(c5, vmov_n_u8(64)); /* Red의 값이 64보다 크면 255, 아니면 0 */

        /* RGB888 -> RGB565 변환 */
        uint16x8_t r0_u16 = vshlq_n_u16(vshrq_n_u16(vmovl_u8(c2), 3), 11); /* 홀수 픽셀 */
        uint16x8_t g0_u16 = vshlq_n_u16(vshrq_n_u16(vmovl_u8(c1), 2), 5);
        uint16x8_t b0_u16 = vshrq_n_u16(vmovl_u8(c0), 3);
        uint16x8_t rgb565_0 = vorrq_u16(vorrq_u16(r0_u16, g0_u16), b0_u16); /* 비트 시프트 및 결합 */

        uint16x8_t r1_u16 = vshlq_n_u16(vshrq_n_u16(vmovl_u8(c5), 3), 11); /* 짝수 픽셀 */
        uint16x8_t g1_u16 = vshlq_n_u16(vshrq_n_u16(vmovl_u8(c4), 2), 5);
        uint16x8_t b1_u16 = vshrq_n_u16(vmovl_u8(c3), 3);
        uint16x8_t rgb565_1 = vorrq_u16(vorrq_u16(r1_u16, g1_u16), b1_u16);

        /* RGB565 픽셀 데이터를 프레임버퍼로 복사 */
        uint16x8x2_t pixels_to_store;
        pixels_to_store.val[0] = rgb565_0; /* 홀수 픽셀 결과 */
        pixels_to_store.val[1] = rgb565_1; /* 짝수 픽셀 결과 */

        /* 계산된 바이트 출력 주소(out_ptr_byte)를 uint16_t 포인터로 캐스팅하여 저장*/
        vst2q_u16((uint16_t *)out_ptr_byte, pixels_to_store);
    }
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
