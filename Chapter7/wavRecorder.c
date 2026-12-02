#define ALSA_PCM_NEW_HW_PARAMS_API
#include <alsa/asoundlib.h> /* ALSA 라이브러리를 위한 헤더 파일 */
#include <signal.h> /* 시그널 핸들링을 위한 헤더 */

#include "wavFile.h"

WAVHEADER wavheader;

volatile sig_atomic_t stop_recording = 0; /* 녹음 종료 플래그 */

/* 시그널 핸들러 함수 */
void signal_handler(int signum)
{
    if (signum == SIGINT) {
        printf("\nCtrl+C received, stopping recording...\n");
        stop_recording = 1; /* 녹음 종료 플래그 설정 */
    }
}

int main(int argc, char** argv)
{
    int fd = -1; /* WAV 파일을 위한 파일 디스크립터 */
    int rc, buf_size, dir;
    int format; /* 오디오 디바이스 설정을 위한 포맷 */
    long count = 0; /* 전체 오디오 데이터의 크기 */
    char *buffer; /* 오디오 출력을 위한 데이터 버퍼 */
    snd_pcm_t *handle; /* ALSA 디바이스 설정을 위한 구조체 */

    if(argc <= 1) { /* 저장할 오디오 파일을 명령행 인자로 받는다. */
        printf("usage : %s filename\n", argv[0]);
        return -1;
    }

    /* Wav 파일 열기 */
    if((fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR)) == -1) {
        printf("Could not open the specified wave file : %s\n", argv[1]);
        return -1;
    }

    /* WAV 헤더 초기화 */
    memset(&wavheader, 0, sizeof(WAVHEADER));

    /* WAV 헤더 설정 : 매직넘버 설정 */
    memcpy(wavheader.riffID, "RIFF", 4);
    memcpy(wavheader.waveID, "WAVE", 4);
    memcpy(wavheader.fmtID, "fmt ", 4);
    memcpy(wavheader.dataID, "data", 4);

    /* WAV 헤더 설정 : FMT chunk의 설정 */
    wavheader.fmtLen = 16; /* FMT 길이 */
    wavheader.fmtTag = 1; /* PCM */
    wavheader.nChannels = 1; /* 모노(mono) */
    wavheader.nblockAlign = 1; /* 8비트 */

    /* 오디오 데이터 속성 설정 */
    wavheader.sampleRate = 8000; /* 샘플링 레이트 : 8kHz */
    wavheader.bitsPerSample = 8; /* 샘플당 비트의 수 : 8(byte) */
    wavheader.nblockAlign = wavheader.nChannels * (wavheader.bitsPerSample / 8); // 1 * 1 = 1
    wavheader.avgBytesPerSec = wavheader.sampleRate * wavheader.nblockAlign;    // 8000 * 1 = 8000

    /* 오디오 포맷 설정 */
    format = SND_PCM_FORMAT_U8; /* 모노 8비트 */

    /* WAV 파일에 헤더 쓰기 */
    write(fd, &wavheader, sizeof(WAVHEADER));

    /* 녹음을 위한 ALSA PCM 디바이스 열기 */
    rc = snd_pcm_open(&handle, "default", SND_PCM_STREAM_CAPTURE, 0);

    /* ALSA 하드웨어 파라미터 설정 */
    rc = snd_pcm_set_params(handle, format, SND_PCM_ACCESS_RW_INTERLEAVED, 1, wavheader.sampleRate, 1, 500000);

    /* 하나의 주기에 필요한 가장 큰 버퍼의 사이즈 얻기 */
    snd_pcm_uframes_t frames;
    snd_pcm_hw_params_t *hwparams;
    snd_pcm_hw_params_alloca(&hwparams);
    snd_pcm_hw_params_current(handle, hwparams);
    snd_pcm_hw_params_get_period_size(hwparams, &frames, &dir);

    /* 버퍼의 크기 = 프레임의 수 x 채널 x 바이트/샘플 */
    buf_size = frames * wavheader.nChannels * ((format == SND_PCM_FORMAT_S16_LE)?2:1);
    buffer = (char*)malloc(buf_size); /* 녹화를 위한 버퍼 공간 확보 */

    /* 시그널 핸들러 등록 */
    signal(SIGINT, signal_handler);

    /* 사운드 카드로 부터 들어온 데이터를 WAV 파일에 녹화하기 */
    while(!stop_recording) { /* 종료 플래그 확인 */
        rc = snd_pcm_readi(handle, buffer, frames);
        if(rc == -EPIPE) {
            /* 오버런(EPIPE)을 경우의 처리 */
            fprintf(stderr, "Overrun occurred\n");
            snd_pcm_prepare(handle);
            continue ; /* EPIPE 발생 시 현재 루프를 건너뛰고 다음 루프를 진행 */
        } else if (rc < 0) {
            fprintf(stderr, "error from read: %s\n", snd_strerror(rc));
            break;
        }

        rc = write(fd, buffer, buf_size);
        count += rc;
    }

    /* WAVE 파일의 크기 변경 (riffLen = 오프셋 4) */
    uint32_t file_size = count + sizeof(WAVHEADER) - 8;
    lseek(fd, 4, SEEK_SET);
    write(fd, &file_size, 4);

    /* data chunk 크기 업데이트 (dataLen = 오프셋 40) */
    lseek(fd, 40, SEEK_SET);
    write(fd, &count, 4);

    close(fd); /* 사용이 끝난 파일 닫기 */
    snd_pcm_close(handle); /* 사용이 끝난 디바이스 닫기 */
    free(buffer);

    return 0;
}
