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
#include <linux/videodev2.h>    /* Video4Linux2를 위한 헤더 파일 */
#include <gbm.h>                /* GBM을 위한 헤더 파일 */
#include <xf86drmMode.h>        /* DRM을 위한 헤더 파일 */
#include <EGL/egl.h>            /* EGL을 위한 헤더 파일 */
#include <GLES2/gl2.h>          /* OpenGL을 위한 헤더 파일 */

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

static volatile int cond = 1;           /* 종료 플래그: 시그널 핸들러에서 변경 */
static struct fb_var_screeninfo vinfo;  /* 프레임버퍼의 정보 저장을 위한 구조체 */
static uint8_t *pixels = NULL;          /* 텍스처 매핑에 사용되는 이미지를 위한 변수 */
static int device;                      /* DRM 장치를 위한 변수 */
static EGLDisplay gDisplay;             /* EGL 디스플레이 객체를 저장하는 변수 */
static EGLSurface gSurface;             /* EGL 윈도 서피스 객체를 저장하는 변수 */
static EGLContext gContext;             /* EGL 렌더링 콘텍스트 객체를 저장하는 변수 */
static drmModeRes *resources;           /* DRM 리소스 정보를 저장하는 포인터 변수 */
static drmModeModeInfo modeInfo;        /* 디스플레이 모드 정보의 저장을 위한 구조체 */
static drmModeCrtc *crtc;               /* DRM CRTC 객체를 위한 변수 */
static struct gbm_device *gbmDev;       /* GBM 디바이스 객체를 저장하는 포인터 변수 */
static struct gbm_surface *gbmSurface;  /* GBM 서피스 객체를 저장하는 포인터 변수 */
static struct gbm_bo *prevBo = NULL;    /* 이전에 사용했던 GBM 버퍼 객체를 저장 */
static EGLint prevFB;                   /* 이전에 사용했던 프레임버퍼 ID를 저장 */
static uint32_t connector_id;           /* 디스플레이 커넥터 ID를 저장하는 변수 */
static drmModeConnector *connector;     /* DRM 커넥터 객체를 저장하는 포인터 변수 */
static GLuint programObject;            /* 텍스처 매핑을 위한 변수 */
static GLuint texYUYV = 0;              /* YUYV 텍스처 ID */

static int initEGL(void)
{
    /* EGL을 위한 변수 선언 */
    EGLConfig *gConfigs;       /* EGL 설정 객체와 설정 객체 배열을 위한 변수 */
    EGLint cfgCnt, cfgIdx, count = 0;

    /* eglChooseConfig( ) 함수에서 사용할 설정값 */
    static const EGLint attribute_list[ ] = {
        EGL_RED_SIZE, 8,                /* 빨간색 채널의 크기: 8비트 */
        EGL_GREEN_SIZE, 8,              /* 녹색 채널의 크기: 8비트 */
        EGL_BLUE_SIZE, 8,               /* 파란색 채널의 크기: 8비트 */
        EGL_ALPHA_SIZE, 0,              /* 알파 채널의 크기: 0비트 (투명도 사용 안 함) */
        EGL_NONE                        /* 속성 목록 끝 표시 */
    };

    /* eglCreateContext( ) 함수에서 사용할 설정값 */
    static const EGLint context_attributes[] = {
        EGL_CONTEXT_CLIENT_VERSION, 2,  /* OpenGL ES 1.x: 1, OpenGL ES 2/3: 2 */
        EGL_NONE                        /* 속성 목록 끝 표시 */
    };

    /* DRM(Direct Rendering Manager) 초기화 */
    resources = drmModeGetResources(device);            /* DRM 리소스를 획득 */

    /* 첫 번째 커넥터 정보 획득하고 모드 정보와 커넥터에 연결된 인코더 정보 획득 */
    connector = drmModeGetConnector(device, resources->connectors[0]);
    modeInfo = connector->modes[0];
    drmModeEncoder *encoder = drmModeGetEncoder(device, connector->encoder_id);
    crtc = drmModeGetCrtc(device, encoder->crtc_id);    /* 인코더에 연결된 CRTC 정보 획득 */
    connector_id = connector->connector_id;             /* 커넥터 ID 저장 */

    /* GBM(Generic Buffer Manager) 초기화 */
    gbmDev = gbm_create_device(device);                 /* GBM 디바이스 생성 */

    gbmSurface = gbm_surface_create(gbmDev, modeInfo.hdisplay, modeInfo.vdisplay,
            GBM_FORMAT_XRGB8888,
            GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);

    /* EGL 초기화 */
    gDisplay = eglGetDisplay(gbmDev);           /* GBM 디바이스로 EGL 디스플레이 획득 */
    eglInitialize(gDisplay, NULL, NULL);        /* EGL 초기화 */
    eglGetConfigs(gDisplay, NULL, 0, &count);   /* 사용 가능한 EGL 설정 개수 획득 */
    eglBindAPI(EGL_OPENGL_ES_API);              /* EGL과 OpenGL ES를 연결 */
    gConfigs = malloc(count * sizeof *gConfigs); /* EGL 설정을 저장할 메모리 할당 */
    eglChooseConfig(gDisplay, attribute_list, gConfigs, count, &cfgCnt); /* EGL 설정 선택 */

    /* 현재 사용 가능한 채널 획득 */
    for(cfgIdx = 0; cfgIdx < cfgCnt; cfgIdx++) {
        EGLint id;
        if(!eglGetConfigAttrib(gDisplay, gConfigs[cfgIdx], EGL_NATIVE_VISUAL_ID, &id))
            continue;
        if(id == GBM_FORMAT_XRGB8888) break;
    }

    /* EGL 서피스 생성 */
    gContext = eglCreateContext(gDisplay, gConfigs[cfgIdx], /* EGL 콘텍스트 생성 */
            EGL_NO_CONTEXT, context_attributes);
    gSurface = eglCreateWindowSurface(gDisplay, gConfigs[cfgIdx], gbmSurface, NULL);
    free(gConfigs);

    eglMakeCurrent(gDisplay, gSurface, gSurface, gContext); /* OpenGL ES 콘텍스트 활성화 */

    return EXIT_SUCCESS;
}

/* 셰이더 객체를 생성하고, 셰이더 소스를 로드한 후, 셰이더를 컴파일 */
GLuint LoadShader(GLenum type, const char *shaderSrc)
{
    GLuint shaderId;        /* 셰이더의 ID를 저장할 변수 */
    GLint compiled;         /* 셰이더 컴파일 상태를 저장할 변수 */
    if((shaderId = glCreateShader(type)) == 0) return 0;    /* 셰이더 객체의 생성 */
    glShaderSource(shaderId, 1, &shaderSrc, NULL);          /* 셰이더 소스 로드 */
    glCompileShader(shaderId);                              /* 셰이더 컴파일 */

    /* 컴파일 상태 검사 */
    glGetShaderiv(shaderId, GL_COMPILE_STATUS, &compiled);
    if(!compiled) {
        GLint infoLen = 0;
        glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &infoLen);      /* 에러 로그의 길이 획득 */
        if(infoLen > 1) {
            char* infoLog = malloc(sizeof(char) * infoLen);
            glGetShaderInfoLog(shaderId, infoLen, NULL, infoLog);   /* 셰이더 에러 로그 획득 */
            fprintf(stderr, "Link error:\n%s\n", infoLog);
            free(infoLog);
        }

        glDeleteShader(shaderId);   /* 에러 시에 셰이더 삭제 */

        return 0;                   /* 에러 시에 0 반환 */
    }

    return shaderId;    /* 컴파일 성공 시에 셰이더 객체 ID를 반환 */
}

static int initOpenGL(void)
{
    /* 화면의 크기를 저장하기 위한 변수 */
    //uint32_t screenWidth = modeInfo.hdisplay, screenHeight = modeInfo.vdisplay;

    /* 버텍스 셰이더(Shader)를 위한 소스 코드 */
    char vShaderStr[] =
        "precision mediump float; \n"
        "attribute vec3 a_position; \n"
        "attribute vec2 a_texCoord; \n"
        "varying vec2 v_texCoord; \n"
        " \n"
        "void main() \n"
        "{ \n"
        " gl_Position = vec4(a_position, 1); \n"
        " v_texCoord = a_texCoord; \n"
        "} \n";

    /* 프래그먼트 셰이더(Shader)를 위한 소스 코드 */
    char fShaderStr[] =
        "precision mediump float; \n"
        "uniform sampler2D yuyv_tex; \n"
        "varying vec2 v_texCoord; \n"
        " \n"
        "void main() \n"
        "{ \n"
        " vec4 yuyv = texture2D(yuyv_tex, v_texCoord); \n"
        "    float u = yuyv.g - 0.5; \n"
        "    float v = yuyv.a - 0.5; \n"
        "    float y = (mod(floor(v_texCoord.x * 800.0), 2.0) < 1.0) ? yuyv.r : yuyv.b; \n"
        "    y = 1.1643 * (y - 0.0625); \n"
        "    float r = y + 1.5958 * v; \n"
        "    float g = y - 0.39173 * u - 0.81290 * v; \n"
        "    float b = y + 2.018 * u; \n"
        "    gl_FragColor = vec4(clamp(vec3(r, g, b), 0.0, 1.0), 1.0); \n"
        "} \n";

    /* 버텍스 셰이더와 프래그먼트 셰이더 불러오기 */
    GLuint vertexShader = LoadShader(GL_VERTEX_SHADER, vShaderStr);
    GLuint fragmentShader = LoadShader(GL_FRAGMENT_SHADER, fShaderStr);

    /* 프로그램 객체 생성 */
    programObject = glCreateProgram();
    if(programObject == 0) {
        return 0;
    }

    /* 버텍스 셰이더와 프래그먼트 셰이더를 프로그램 객체와 연결 */
    glAttachShader(programObject, vertexShader);
    glAttachShader(programObject, fragmentShader);
    glBindAttribLocation(programObject, 0, "a_position"); 
    glBindAttribLocation(programObject, 1, "a_texCoord");   

    /* 버택스 셰이더에서 사용하고 있는 vPosition 변수에 인덱스(0)를 대입 */
    GLint linked;
    glLinkProgram(programObject);       /* 프로그램을 링크 */
    glGetProgramiv(programObject, GL_LINK_STATUS, &linked); /* 링크의 상태를 검사 */

    /* 텍스처 설정 */
    glActiveTexture(GL_TEXTURE0);
    glGenTextures(1, &texYUYV); /* 텍스처 객체 생성 */
    glBindTexture(GL_TEXTURE_2D, texYUYV); /* 텍스처 객체와 연결 */

    /* 필터링 모드 설정 */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glUseProgram(programObject);        /* 프로그램에 연결한 셰이더를 사용 */
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);   /* 배경색을 설정 */

    /* 사용한 세이터 삭제 */
    glDeleteShader(fragmentShader);
    glDeleteShader(vertexShader);

    /* 뷰포트를 사용하기 위해 현재 윈도의 크기를 질의 */
    EGLint surface_width = WIDTH;
    EGLint surface_height = HEIGHT;
    eglQuerySurface(gDisplay, gSurface, EGL_WIDTH, &surface_width);
    eglQuerySurface(gDisplay, gSurface, EGL_HEIGHT, &surface_height);

    /* 현재 윈도에서 OpenGL을 표시하기 위한 영역의 설정 */
    glViewport(0, 0, surface_width, surface_height);

    return EXIT_SUCCESS;
}

/* 카메라 영상을 텍스처 매핑 */
static void render(uint8_t *data)
{
    GLint verAttrib = 0, texAttrib = 1;
    GLfloat vVertices[] = {
        -1.0f, 1.0f, 0.0f,  /* 위치 0: 왼쪽 위 */
        0.0f, 0.0f,         /* 텍스처 0 */
        1.0f, 1.0f, 0.0f,   /* 위치 1: 오른쪽 위 */
        1.0f, 0.0f,         /* 텍스처 1 */
        1.0f, -1.0f, 0.0f,  /* 위치 2: 오른쪽 아래 */
        1.0f, 1.0f,         /* 텍스처 2 */
        -1.0f, -1.0f, 0.0f, /* 위치 3: 왼쪽 아래 */
        0.0f, 1.0f          /* 텍스처 3 */
    };

    GLshort indices[] = {0, 1, 2, 2, 3, 0};

    glUseProgram(programObject); /* 프로그램에 연결한 셰이더를 사용 */

    glClear(GL_COLOR_BUFFER_BIT); /* 화면 지우기 */

    /* 버텍스의 위치 불러오기 */
    glVertexAttribPointer(verAttrib, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), vVertices);

    /* 텍스처의 위치 불러오기 */
    glVertexAttribPointer(texAttrib, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), &vVertices[3]);

    /* 버텍스와 텍스처 가능 설정 */
    glEnableVertexAttribArray(verAttrib);
    glEnableVertexAttribArray(texAttrib);

    /* YUYV 데이터를 텍스처에 로드 */
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(programObject, "yuyv_tex"), 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, WIDTH / 2, HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

    /* 삼각형들을 이용해서 객체 그리기: 2개의 삼각형 = 1개의 사각형 */
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, indices);
}

static void sigHandler(int signo) /* 시그널 핸들러 함수(Ctrl+C 처리) */
{
    cond = 0; /* 종료 플래그 설정 */
}

/* unsigned char 범위가 벗어나지 않도록 클리핑(제한) */
uint8_t clip(int value, int min, int max)
{
    return(value > max ? max : value < min ? min : value);
}

#if 1           /* OPENGL */
/* YUYV 데이터를 RGB565로 변환하고 프레임버퍼에 출력하는 함수 */
void display_frame(uint16_t *fbp, uint8_t *data)
{
    int x, y, cnt = 0;          /* 루프 카운터 */
    uint8_t Y1, U, Y2, V;       /* YUYV 색상값 */

    /* YUYV 데이터를 RGB565로 변환하여 프레임버퍼에 출력 */
    for (y = 0; y < HEIGHT; y++) {
        for (x = 0; x < WIDTH; x += 2) {
            /* YUYV 픽셀 데이터 추출 */
            Y1 = data[(y * WIDTH + x) * 2];     /* 첫 번째 Y값 */
            U = data[(y * WIDTH + x) * 2 + 1];  /* U값 */

            Y2 = data[(y * WIDTH + x + 1) * 2];     /* 두 번째 Y값 */
            V = data[(y * WIDTH + x + 1) * 2 + 1 ]; /* V값 */

            /* YUV에서 RGB로 변환하는 수식을 적용하고 0~255 범위로 클리핑 */
            pixels[cnt++] = clip(Y1+1.402*(V-128), 0, 255); /* Red */
            pixels[cnt++] = clip(Y1-0.344136*(U-128)-0.714136*(V-128) , 0, 255); /* Green */
            pixels[cnt++] = clip(Y1+1.772*(U-128) , 0, 255); /* Blue */

            pixels[cnt++] = clip(Y2+1.402*(V-128) , 0, 255); /* Red */
            pixels[cnt++] = clip(Y2-0.344136*(U-128)-0.714136*(V-128) , 0, 255); /* Green */
            pixels[cnt++] = clip(Y2+1.772*(U-128) , 0, 255); /* Blue */
        }
    }

    render(data);              /* OpenGL ES를 사용하여 렌더링하는 함수 호출 */

    int rc = eglSwapBuffers(gDisplay, gSurface); /* 렌더링된 프레임을 화면에 출력 */
    if(rc != EGL_TRUE) {
        fprintf(stderr, "eglSwapBuffers failed\n");
        exit(EXIT_FAILURE);
    }

    /* GBM을 사용하여 프론트 버퍼를 잠그고, 버퍼 핸들 및 피치 정보를 가져오고, */
    /* DRM을 사용하여 프레임버퍼를 등록하고, CRTC를 사용하여 화면에 표시 */
    uint32_t currFB;
    struct gbm_bo *currBo = gbm_surface_lock_front_buffer(gbmSurface);
    uint32_t handle = gbm_bo_get_handle(currBo).u32;
    uint32_t pitch = gbm_bo_get_stride(currBo);
    drmModeAddFB(device, modeInfo.hdisplay, modeInfo.vdisplay, 24, 32, pitch, handle, &currFB);
    drmModeSetCrtc(device, crtc->crtc_id, currFB, 0, 0, &connector_id, 1, &modeInfo);

    /* 사용한 버퍼 해제 : 이전에 사용한 프레임버퍼와 GBM 버퍼를 해제 */
    if(prevBo) {
        drmModeRmFB(device, prevFB);
        gbm_surface_release_buffer(gbmSurface, prevBo);
    }

    prevBo = currBo; /* 현재 버퍼 정보를 다음 프레임을 위해 저장 */
    prevFB = currFB;
}
#else
/* YUYV 데이터를 RGB565로 변환하고 프레임버퍼에 출력하는 함수 */
void display_frame(uint16_t *fbp, uint8_t *data)
{
    int x_offset, y_offset; /* 화면 중앙 정렬을 위한 오프셋 */
    uint8_t Y1, U, Y2, V; /* YUYV 색상값 */
    int R1, G1, B1, R2, G2, B2; /* RGB 색상값 */
    uint16_t pixel1, pixel2; /* RGB565 픽셀값 */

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
            pixel1 = ((R1 & 0xF8) << 8) | ((G1 & 0xFC) << 3) | (B1 >> 3);
            pixel2 = ((R2 & 0xF8) << 8) | ((G2 & 0xFC) << 3) | (B2 >> 3);

            /* 프레임버퍼에 RGB565 픽셀 데이터 저장 */
            fbp[(y + y_offset) * vinfo.xres + (x + x_offset)] = pixel1; /* 첫 번째 픽셀 */
            fbp[(y + y_offset) * vinfo.xres + (x + x_offset + 1)] = pixel2; /* 두 번째 픽셀 */
        }
    }
}
#endif

int main(int argc, char **argv)
{
    uint16_t *rgbBuffer;    /* RGB 데이터를 저장할 버퍼 포인터 */
    uint16_t *fbPtr;        /* 프레임버퍼 메모리 포인터 */
    int v4l2_fd, fb_fd;     /* V4L2 장치 및 프레임버퍼 파일 디스크립터 */
    int fbSize;             /* 프레임버퍼 메모리 크기 */
    struct buffer buffers[BUFFER_COUNT]; /* V4L2 버퍼 배열 */
    struct v4l2_buffer buf;             /* V4L2 버퍼 정보 구조체 */
    struct v4l2_format format;          /* V4L2 포맷 설정 구조체 */
    struct v4l2_requestbuffers reqbuf;  /* V4L2 버퍼 요청 구조체 */
    enum v4l2_buf_type type;            /* V4L2 버퍼 타입 */

    signal(SIGINT, sigHandler); /* 시그널 핸들러 등록 (Ctrl+C 처리) */

    /* 프레임버퍼 설정 */
    fb_fd = open(FBDEV, O_RDWR);        /* 프레임버퍼 장치 열기 */
    ioctl(fb_fd, FBIOGET_VSCREENINFO, &vinfo); /* 프레임버퍼 정보 가져오기 */

    /* 프레임버퍼 크기 계산 */
    fbSize = vinfo.yres_virtual * vinfo.xres_virtual * vinfo.bits_per_pixel / 8;

    /* 프레임버퍼를 메모리에 매핑 */
    fbPtr = (uint16_t *)mmap(0, fbSize, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);

    device = open("/dev/dri/card1", O_RDWR);    /* DRI 장치 열기 */
    pixels = (uint8_t*)malloc(WIDTH * HEIGHT * vinfo.bits_per_pixel/8 * sizeof(uint8_t));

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

    int rc = initEGL( );                /* EGL 초기화 */
    if(rc != EXIT_SUCCESS) {
        return EXIT_FAILURE;
    }

    rc = initOpenGL( );             /* OpenGL 초기화 */
    if(rc != EXIT_SUCCESS) {
        return EXIT_FAILURE;
    }

    while (cond) { /* 영상 캡처 및 출력 루프 */
        memset(&buf, 0, sizeof(buf)); /* 버퍼 정보 초기화 */
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE; /* 캡처 타입 설정 */
        buf.memory = V4L2_MEMORY_MMAP; /* 메모리 매핑 방식 설정 */
        ioctl(v4l2_fd, VIDIOC_DQBUF, &buf); /* 큐에서 버퍼 가져오기 */

        /* YUYV → RGB565 변환 후 프레임버퍼에 출력 */
        display_frame(rgbBuffer, buffers[buf.index].start);
        //memcpy(fbPtr, rgbBuffer, fbSize); /* 프레임버퍼에 데이터 복사 */
        ioctl(v4l2_fd, VIDIOC_QBUF, &buf); /* 버퍼를 큐에 넣기 */
    }

    printf("\nGood Bye!!!\n");

    type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ioctl(v4l2_fd, VIDIOC_STREAMOFF, &type); /* 캡처 종료 */

    for (int i = 0; i < BUFFER_COUNT; i++) { /* 메모리 매핑 해제 */
        munmap(buffers[i].start, buffers[i].length);
    }
    munmap(fbPtr, fbSize);

    /* 사용한 EGL 정리 작업 */
    eglMakeCurrent(gDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(gDisplay, gSurface);
    eglDestroyContext(gDisplay, gContext);
    eglTerminate(gDisplay);
    eglReleaseThread( );

    drmModeSetCrtc(device, crtc->crtc_id, crtc->buffer_id, crtc->x, crtc->y, &connector_id, 1, &crtc->mode);
    drmModeFreeCrtc(crtc);

    if(prevBo) {
        drmModeRmFB(device, prevFB);
        gbm_surface_release_buffer(gbmSurface, prevBo);
    }

    /* GBM 장치 정리 */
    gbm_surface_destroy(gbmSurface);
    gbm_device_destroy(gbmDev);

    /* DRM 장치 정리 */
    drmModeFreeConnector(connector);
    drmModeFreeResources(resources);

    free(rgbBuffer); /* 메모리 해제 */
    close(v4l2_fd); /* 파일 디스크립터 닫기 */
    close(fb_fd);

    return EXIT_SUCCESS;
}
