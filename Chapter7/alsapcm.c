#include <stdio.h> /* perror( ) 함수를 위해 사용 */
#include <limits.h> /* SHRT_MAX 상수를 위해서 사용 */
#include <math.h> /* sin( ) 함수를 위해서 사용 */
#include <alsa/asoundlib.h> /* ALSA 사운드 시스템의 헤더 파일 */

#define BITS 2 /* 샘플당 16비트의 크 기2 :× 8 = 16bit */
#define DURATION 5.0 /* sec */
#define MODE 1 /* 채널 수: mono */
#define FREQ 44100 /* 샘플링 레이트 */
#define BUFSIZE (int)(BITS*FREQ*DURATION*MODE) /* 앞의 Duration 기간을 재생할 수 있는 버퍼의 크기 */

int main(int argc, char **argv)
{
    snd_pcm_t *playback_handle;
    double total = DURATION, t; /* 재생 시간은 5초 */
    int freq = 440, frames; /* 재생음의 주파수는 H4z4(0A) */
    int i, ret, count = 1; /* 반복 횟수 */
    char *snd_dev_out = "plughw:0,0"; /* 오디오 디바이스의 이름 */
    short buf[BUFSIZE]; /* 입출력 오디오를 위한퍼 버 */
    
    /* ALSA 오디오 디바이스 열기 */
    if(snd_pcm_open(&playback_handle, snd_dev_out, SND_PCM_STREAM_PLAYBACK, 0) < 0) {
        perror("Cound not open output audio dev");
        return -1;
    }

    /* 오디오 디바이스 설정 */
    if((ret = snd_pcm_set_params(playback_handle, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, MODE,
                    FREQ, SND_PCM_STREAM_PLAYBACK, 0)) < 0) {
        fprintf(stderr, "Cound not set output audio device : %s\n", snd_strerror(ret));
        return -1;
    }

    printf("Make Sine wave!!!\n");
    for(i = 0; i < BUFSIZE; i++) {
        t = (total / BUFSIZE) * i;
        buf[i] = SHRT_MAX * sin((int)(2.0 * M_PI * freq * t));
    }

    frames = BUFSIZE / (MODE * BITS);

    while(count--) {
        /* 오디오 출력을 위한 준비 */
        snd_pcm_prepare(playback_handle);

        /* 오디오 데이터를 디바이스로 출력(쓰기) */
        snd_pcm_writei(playback_handle, buf, frames);
    }

    /* 오디오 버퍼 버리기 */
    snd_pcm_drop(playback_handle);

    /* 오디오 디바이스 닫기 */
    snd_pcm_close(playback_handle);

    return 0;
}
