#include <fcntl.h>
#include <unistd.h>
#include <linux/fb.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <opencv2/opencv.hpp>

using namespace cv;

#define FBDEV "/dev/fb0"
#define CAMERA_COUNT 1
#define CAM_WIDTH 640
#define CAM_HEIGHT 480

/* RGB565 변환 함수 */
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

int main(int argc, char** argv)
{
    struct fb_var_screeninfo vinfo; /* 프레임버퍼 정보 처리를 위한 구조체 */
    uint16_t *pfbmap;
    size_t screensize;

    VideoCapture vc(0); /* 카메라를 위한 변수 */
    
    /* [수정] Mat 생성자는 (rows, cols) 순서이므로 (높이, 너비) 순으로 수정 */
    Mat image(CAM_HEIGHT, CAM_WIDTH, CV_8UC3, Scalar(255)); 
    
    if (!vc.isOpened()) {
        perror("OpenCV : open WebCam\n");
        return EXIT_FAILURE;
    }

    /* 캡처할 영상의 속성을 설정한다. */
    vc.set(CAP_PROP_FRAME_WIDTH, CAM_WIDTH);
    vc.set(CAP_PROP_FRAME_HEIGHT, CAM_HEIGHT);

    /* 프레임버퍼 열기 */
    int fbfd = open(FBDEV, O_RDWR);
    if(fbfd == -1) {
        perror("open() : framebuffer device");
        return EXIT_FAILURE;
    }

    /* 프레임버퍼의 정보 가져오기 */
    if(ioctl(fbfd, FBIOGET_VSCREENINFO, &vinfo) == -1) {
        perror("Error reading variable information.");
        close(fbfd);
        return EXIT_FAILURE;
    }

    /* mmap() : 프레임버퍼를 위한 메모리 공간 확보 */
    screensize = vinfo.xres * vinfo.yres * vinfo.bits_per_pixel / 8;
    pfbmap = (uint16_t*)mmap(NULL, screensize, PROT_READ | PROT_WRITE, MAP_SHARED, fbfd, 0);
    if(pfbmap == (uint16_t*)-1) {
        perror("mmap() : framebuffer device to memory");
        close(fbfd);
        return EXIT_FAILURE;
    }
    memset(pfbmap, 0, screensize);

    for(int i = 0; i < CAMERA_COUNT; i++) {
        vc >> image; /* 카메라로부터 한 장의 영상을 가져온다. */
        if(image.empty()) {
            fprintf(stderr, "Error: Blank frame grabbed\n");
            break;
        }

        uint8_t* buffer = image.data; /* Mat 클래스의 영상 데이터 획득 */
        int width = image.cols;
        int height = image.rows;

        for(int y = 0; y < height; y++) {
            for(int x = 0; x < width; x++) {
                if(x >= (int)vinfo.xres || y >= (int)vinfo.yres) continue;
                
                uint8_t b = *(buffer + (y * width + x) * 3 + 0);
                uint8_t g = *(buffer + (y * width + x) * 3 + 1);
                uint8_t r = *(buffer + (y * width + x) * 3 + 2);
                
                uint16_t rgb16 = rgb565(r, g, b); /* RGB565 변환 */
                pfbmap[y * vinfo.xres + x] = rgb16;
            }
        }
    }

    /* 사용이 끝난 자원과 메모리를 해제한다. */
    munmap(pfbmap, screensize);
    close(fbfd);

    return 0;
}
