.PHONY: all clean

CC = gcc
CFLAGS = -g -Wall -I/usr/include/libdrm
COMMON_LIBS = -ldrm -lgbm -lEGL -lGL
GLES1_LIBS = $(COMMON_LIBS) -lGLESv1_CM
GLES2_LIBS = $(COMMON_LIBS) -lGLESv2

# 그룹별 타겟 분류
DRM_ONLY_TARGETS = init_drm

GLES1_TARGETS = draw_drm \
                draw_triangle \
                draw_ortho \
                draw_viewport \
                draw_cube \
                draw_rotate \
                draw_color \
                draw_cube_animation

GLES2_TARGETS = draw_opengl2 \
                draw_opengl2_rotate \
                draw_opengl2_animation

CAMERA_TARGETS = draw_camera \
                 draw_camera_shader

ALL_TARGETS = $(DRM_ONLY_TARGETS) $(GLES1_TARGETS) $(GLES2_TARGETS) $(CAMERA_TARGETS)

all: $(ALL_TARGETS)

# 1. DRM/GBM 단독
$(DRM_ONLY_TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $< -ldrm -lgbm

# 2. OpenGL ES 1.1 기반
$(GLES1_TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $< $(GLES1_LIBS)

# 3. OpenGL ES 2.0 기반 (draw_opengl2 포함)
$(GLES2_TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $< $(GLES2_LIBS)

# 4. 카메라 예제 (-O3 최적화 적용)
$(CAMERA_TARGETS): %: %.c
	$(CC) -O3 -Wall -I/usr/include/libdrm -o $@ $< $(GLES2_LIBS)

clean:
	$(RM) $(ALL_TARGETS) *.o core
