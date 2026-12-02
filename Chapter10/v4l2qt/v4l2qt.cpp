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
#include <pthread.h> /* PThread를 위한 헤더 파일 */

/* Qt에서 사용할 헤더 파일과 전역변수들을 정의한다. */
#include <QApplication> /* Qt 클래스의 헤더 파일 */
#include <QLabel>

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
static QLabel* label; /* 비디오 영상 출력을 위한 QLabel 객체 */

static void sigHandler(int signo) /* 시그널 핸들러 함수(Ctrl+C 처리) */
{
    cond = 0; /* 종료 플래그 설정 */
}

/* YUYV를 RGB로 변환한다. */
/* YUYV 데이터를 RGB565로 변환하고 프레임버퍼에 출력하는 함수 */
void display_frame(uint16_t *fbp, uint8_t *data)
{
    int x_offset, y_offset; /* 화면 중앙 정렬을 위한 오프셋 */
    uint8_t Y1, U, Y2, V; /* YUYV 색상값 */
    int R1, G1, B1, R2, G2, B2; /* RGB 색상값 */
    uint16_t pixel1, pixel2; /* RGB565 픽셀값 */

    uint8_t *image = (uint8_t*)malloc(WIDTH*HEIGHT*3*sizeof(uint8_t)); /* 이미지 데이터 */
    int count = 0; /* 데이터의 위치 */

    /* 화면 중앙 정렬을 위한 오프셋 계산 */
    x_offset = (vinfo.xres - WIDTH) / 2; /* 수평 오프셋 */
    y_offset = (vinfo.yres - HEIGHT) / 2; /* 수직 오프셋 */

    /* YUYV 데이터를 RGB565로 변환하여 프레임버퍼에 출력 */
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x += 2) {
            /* YUYV 픽셀 데이터 추출 */
            Y1 = data[(y * WIDTH + x) * 2] ; /* 첫 번째 Y값 */
            U = data[(y * WIDTH + x) * 2 + 1]; /* U값 */
            Y2 = data[(y * WIDTH + x + 1) * 2]; /* 두 번째 Y값 */
            V = data[(y * WIDTH + x + 1) * 2 + 1 ];/* V 값 */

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
            //pixel1 = ((R1 & 0xF8) << 8) | ((G1 & 0xFC) << 3) | (B1 >> 3);
            //pixel2 = ((R2 & 0xF8) << 8) | ((G2 & 0xFC) << 3) | (B2 >> 3);

            /* 프레임버퍼에 RGB565 픽셀 데이터 저장 */
            //fbp[(y + y_offset) * vinfo.xres + (x + x_offset)] = pixel1; /* 첫 번째 픽셀 */
            //fbp[(y + y_offset) * vinfo.xres + (x + x_offset + 1)] = pixel2; /* 두 번째 픽셀 */

            image[count++] = R1; /* RGB 순으로 이미지 데이터 저장 */
            image[count++] = G1;
            image[count++] = B1;

            image[count++] = R2;
            image[count++] = G2;
            image[count++] = B2;
        }
    }

    /* 이미지 데이터를 QPixmap 클래스로 변환하고 QLabel 위젯에 표시 */
    label->setPixmap(QPixmap::fromImage(QImage(image, WIDTH, HEIGHT,
                    QImage::Format_RGB888)));

    free(image);
}

void *thread_function(void *arg) /* 스레드 함수 프로토타입 선언 */
    //int main(int argc, char **argv)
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
        //display_frame(rgbBuffer, buffers[buf.index].start);
        display_frame(rgbBuffer, reinterpret_cast<uint8_t*>(buffers[buf.index].start));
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

    pthread_exit(NULL);
    //return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
    /* Qt 애플리케이션 객체 생성 (힙 메모리 할당) */
    QApplication* app = new QApplication(argc, argv);

    /* 레이블 위젯 생성 (힙 메모리 할당, 부모 위젯 없음 = 최상위 창) */
    label = new QLabel(0);
    label->resize(WIDTH, HEIGHT); /* 레이블 크기를 WIDTH x HEIGHT로 설정 */
    label->show( ); /* 레이블을 화면에 표시 */

    /* 스레드 생성 */
    pthread_t thread; /* 스레드 ID를 저장할 변수 */
    pthread_create(&thread, NULL, thread_function, NULL); /* 새 스레드 생성 */
    pthread_detach(thread); /* 스레드를 detach 상태로 설정 */
    return app->exec( ); /* Qt 애플리케이션 이벤트 루프 시작 */
}

static void rgb2rgba(int width, int height, unsigned char *src, unsigned char *dst)
{
    unsigned int x, y, p;
    for(y = 0; y < (unsigned int)height; y++) {
        for(x = 0; x < (unsigned int)width; x++) {
            for(p = 0; p < 3; p++)
                dst[4*(y*width+x)+p] = src[3*(y*width+x)+p]; /*R , G, B 채널의 복사 */
            dst[4*(y*width+x)+3] = 0; /* 알파 채널을 위한 설정 */
        }
    }
}
