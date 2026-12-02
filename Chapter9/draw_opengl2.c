#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <math.h>
#include <gbm.h> /* GBM을 사용하기 위해서 */
#include <xf86drmMode.h> /* DRM을 사용하기 위해서 */
#include <GLES2/gl2.h> /* OpenGL ES 2.0을 사용하기 위해서 */
#include <EGL/egl.h> /* EGL을 사용하기 위해서 */

/* 셰이더 객체를 생성하여 셰이더 소스를 로드한 후, 셰이더를 컴파일 */
GLuint LoadShader(GLenum type, const char *shaderSrc)
{
    GLuint shaderId;
    GLint compiled;
    if((shaderId = glCreateShader(type)) == 0) return 0;
    glShaderSource(shaderId, 1, &shaderSrc, NULL);
    glCompileShader(shaderId);

    glGetShaderiv(shaderId, GL_COMPILE_STATUS, &compiled);
    if(!compiled) {
        GLint infoLen = 0;
        glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &infoLen);
        if(infoLen > 1) {
            char* infoLog = malloc(sizeof(char) * infoLen);
            glGetShaderInfoLog(shaderId, infoLen, NULL, infoLog);
            free(infoLog);
        }
        glDeleteShader(shaderId);
        return 0;
    }
    return shaderId;
}

int main(int argc, char **argv)
{
    int device = open("/dev/dri/card1", O_RDWR);

    EGLDisplay gDisplay;
    EGLSurface gSurface;
    EGLContext gContext;
    EGLConfig *gConfigs;
    EGLint cfgCnt, cfgIdx, count = 0;
    uint32_t currFB;

    //EGLBoolean result;
    //EGLint num_config;

    static const EGLint attribute_list[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 0,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };

    static const EGLint context_attributes[] = {
        EGL_CONTEXT_CLIENT_VERSION, 2,
        EGL_NONE
    };

    GLfloat g_vertex_data[] = {
        -0.5f, -0.5f, -0.5f,
        0.5f, -0.5f, -0.5f,
        0.5f, 0.5f, -0.5f,
        -0.5f, 0.5f, -0.5f,
        -0.5f, -0.5f, 0.5f,
        0.5f, -0.5f, 0.5f,
        0.5f, 0.5f, 0.5f,
        -0.5f, 0.5f, 0.5f,
    };

    static GLubyte front[ ] = {2, 1, 3, 0};
    static GLubyte back[ ] = {5, 6, 4, 7};
    static GLubyte top[ ] = {6, 2, 7, 3};
    static GLubyte bottom[ ] = {1, 5, 0 ,4};
    static GLubyte left[ ] = {3, 0, 7, 4};
    static GLubyte right[ ] = {6, 5, 2, 1};

    // --- [수정 1] 버텍스 셰이더에 행렬 uniform 변수 추가 ---
    GLbyte vShaderStr[] =
        "attribute vec4 vPosition; \n"
        "uniform mat4 uMVPMatrix; \n"      // MVP 행렬을 받을 uniform 변수 선언
        "void main( ) \n"
        "{ \n"
        "   gl_Position = uMVPMatrix * vPosition; \n" // 행렬을 곱하여 최종 위치 계산
        "} \n";

    GLbyte fShaderStr[] =
        "void main( ) \n"
        "{ \n"
        "   gl_FragColor = vec4(0.5, 0.5, 0.0, 1.0); \n"
        "} \n";

    GLuint vertexShader;
    GLuint fragmentShader;
    GLuint programID;
    GLint linked;

    drmModeRes *resources = drmModeGetResources(device);
    drmModeConnector *connector = drmModeGetConnector(device, resources->connectors[0]);
    drmModeModeInfo modeInfo = connector->modes[0];

    drmModeEncoder *encoder = drmModeGetEncoder(device, connector->encoder_id);
    drmModeCrtc *crtc = drmModeGetCrtc(device, encoder->crtc_id);
    uint32_t connector_id = connector->connector_id;

    struct gbm_device *gbmDev = gbm_create_device(device);
    struct gbm_surface *gbmSurface = gbm_surface_create(gbmDev,
            modeInfo.hdisplay, modeInfo.vdisplay,
            GBM_FORMAT_XRGB8888,
            GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);

    gDisplay = eglGetDisplay(gbmDev);
    eglInitialize(gDisplay, NULL, NULL);
    eglGetConfigs(gDisplay, NULL, 0, &count);
    eglBindAPI(EGL_OPENGL_ES_API);
    gConfigs = malloc(count * sizeof *gConfigs);

    eglChooseConfig(gDisplay, attribute_list, gConfigs, count, &cfgCnt);

    for(cfgIdx = 0; cfgIdx < cfgCnt; cfgIdx++) {
        EGLint id;
        if(!eglGetConfigAttrib(gDisplay, gConfigs[cfgIdx], EGL_NATIVE_VISUAL_ID, &id)) continue;
        if(id == GBM_FORMAT_XRGB8888) break;
    }

    gContext = eglCreateContext(gDisplay, gConfigs[cfgIdx], EGL_NO_CONTEXT, context_attributes);
    gSurface = eglCreateWindowSurface(gDisplay, gConfigs[cfgIdx], gbmSurface, NULL);
    free(gConfigs);
    eglMakeCurrent(gDisplay, gSurface, gSurface, gContext);

    uint32_t screenWidth = modeInfo.hdisplay, screenHeight = modeInfo.vdisplay;
    glClearColor(0.15f, 0.25f, 0.35f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport((screenWidth-screenHeight)/2, 0, screenHeight, screenHeight);

    vertexShader = LoadShader(GL_VERTEX_SHADER, (const char*)vShaderStr);
    fragmentShader = LoadShader(GL_FRAGMENT_SHADER, (const char*)fShaderStr);

    programID = glCreateProgram( );
    if(programID == 0) {
        printf("Error : glCreateProgram\n");
        return 0;
    }

    glAttachShader(programID, vertexShader);
    glAttachShader(programID, fragmentShader);
    glBindAttribLocation(programID, 0, "vPosition");
    glLinkProgram(programID);
    glGetProgramiv(programID, GL_LINK_STATUS, &linked);
    glUseProgram(programID);

    // --- [수정 2] glFrustum을 대체하는 원근 투영 행렬 직접 계산 및 전달 ---
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    GLfloat nearp = 1.0f, farp = 500.0f;
    GLfloat hht = nearp * (GLfloat)tan(45.0 / 2.0 / 180.0 * M_PI);
    // ★ 뷰포트가 정방형(screenHeight x screenHeight)이므로 종횡비 = 1.0
    GLfloat hwd = hht;   // 원래 screenWidth/screenHeight 였음

    GLfloat frustumLeft   = -hwd;
    GLfloat frustumRight  =  hwd;
    GLfloat frustumBottom = -hht;
    GLfloat frustumTop    =  hht;

    // 원근 투영 행렬 (column-major)
    GLfloat projectionMatrix[16] = {
        (2.0f * nearp) / (frustumRight - frustumLeft), 0.0f, 0.0f, 0.0f,
        0.0f, (2.0f * nearp) / (frustumTop - frustumBottom), 0.0f, 0.0f,
        (frustumRight + frustumLeft) / (frustumRight - frustumLeft),
        (frustumTop + frustumBottom) / (frustumTop - frustumBottom),
        -(farp + nearp) / (farp - nearp), -1.0f,
        0.0f, 0.0f, -(2.0f * farp * nearp) / (farp - nearp), 0.0f
    };

    // ★ 뷰 행렬: 카메라를 z축 뒤로 3.0 이동 (column-major)
    //   eye_z = world_z - 3.0
    //   → 큐브(z=-0.5~0.5)가 eye 좌표계 z = -3.5 ~ -2.5 로 이동 (near=1.0 뒤쪽)
    GLfloat viewMatrix[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, -3.0f, 1.0f
    };

    // MVP = P * V (모두 column-major 이므로 아래와 같이 곱셈)
    GLfloat mvpMatrix[16];
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            GLfloat sum = 0.0f;
            for (int k = 0; k < 4; k++) {
                sum += projectionMatrix[k * 4 + row] * viewMatrix[col * 4 + k];
            }
            mvpMatrix[col * 4 + row] = sum;
        }
    }

    GLint mvpMatrixLoc = glGetUniformLocation(programID, "uMVPMatrix");
    glUniformMatrix4fv(mvpMatrixLoc, 1, GL_FALSE, mvpMatrix);

    // 정점 데이터 설정
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, g_vertex_data);
    glEnableVertexAttribArray(0);

    // 정육면체의 6개 면을 그림
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, front);
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, back);
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, top);
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, bottom);
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, left);
    glDrawElements(GL_TRIANGLE_STRIP, 4, GL_UNSIGNED_BYTE, right);

    eglSwapBuffers(gDisplay, gSurface);

    struct gbm_bo *currBo = gbm_surface_lock_front_buffer(gbmSurface);
    uint32_t handle = gbm_bo_get_handle(currBo).u32;
    uint32_t pitch = gbm_bo_get_stride(currBo);
    drmModeAddFB(device, modeInfo.hdisplay, modeInfo.vdisplay, 24, 32, pitch,
            handle, &currFB);
    drmModeSetCrtc(device, crtc->crtc_id, currFB, 0, 0, &connector_id, 1, &modeInfo);

    getchar( );

    drmModeSetCrtc(device, crtc->crtc_id, crtc->buffer_id, crtc->x, crtc->y,
            &connector_id, 1, &crtc->mode);
    drmModeFreeCrtc(crtc);

    if(currBo) {
        drmModeRmFB(device, currFB);
        gbm_surface_release_buffer(gbmSurface, currBo);
    }

    gbm_surface_destroy(gbmSurface);
    gbm_device_destroy(gbmDev);

    drmModeFreeConnector(connector);
    drmModeFreeResources(resources);

    close(device);
    return 0;
}
