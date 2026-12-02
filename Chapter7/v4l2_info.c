#include <linux/videodev2.h> /* V4L2 관련 헤더 파일 */
#include <stdio.h> /* 표준 입출력 함수 헤더 파일 */
#include <fcntl.h> /* 파일 제어 함수 헤더 파일 */
#include <unistd.h> /* POSIX 운영체제 API 헤더 파일 */
#include <sys/ioctl.h> /* 장치 제어 함수 헤더 파일 */
#include <string.h> /* 문자열 처리 함수 헤더 파일 */

int main()
{
    int fd; /* 파일 디스크립터 */

    /* 비디오 장치 열기 */
    fd = open("/dev/video0", O_RDONLY);
    if (fd == -1) {
        perror("Error opening video device"); /* 오류 메시지 출력 */
        return 1; /* 오류 발생 시 1 반환 */
    }

    struct v4l2_capability cap; /* V4L2 장치 기능 정보를 담을 구조체 */
    /* 장치 기능 정보 가져오기 */
    if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == -1) {
        perror("Error querying capabilities"); /* 오류 메시지 출력 */
        close(fd); /* 파일 디스크립터 닫기 */
        return 1; /* 오류 발생 시 1 반환 */
    }

    /* 장치 정보 출력 */
    printf("driver: %s\n", cap.driver); /* 드라이버 이름 출력 */
    printf("card: %s\n", cap.card); /* 장치 이름 출력 */
    printf("bus_info: %s\n", cap.bus_info); /* 버스 정보 출력 */
    printf("version: %u\n", cap.version); /* 드라이버 버전 출력 */
    printf("capabilities: %x\n", cap.capabilities); /* 지원 기능 플래그 출력 */
    printf("Supported Capabilities:\n"); /* 지원 기능 목록 출력 */

    /* 비디오 캡처 기능 지원 여부 확인 및 출력 */
    if (cap.capabilities & V4L2_CAP_VIDEO_CAPTURE)
        printf(" - V4L2_CAP_VIDEO_CAPTURE: Video capture\n");

    /* 오디오 캡처 기능 지원 여부 확인 및 출력 */
    if (cap.capabilities & V4L2_CAP_AUDIO)
        printf(" - V4L2_CAP_AUDIO: Audio\n");

    close(fd); /* 파일 디스크립터 닫기 */

    return 0;
}
