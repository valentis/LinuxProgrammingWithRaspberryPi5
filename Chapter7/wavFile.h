#ifndef __WAVHEADER_H
#define __WAVHEADER_H

#include <stdint.h>

typedef struct wavFile_t {
    uint8_t riffID[4];          /* "RIFF" : riffID[ ] = {',R 'I', 'F', 'F'}; */
    uint32_t riffLen;           /* 다음에 나오는 데이터의 크기 */
    uint8_t waveID[4];          /* "WAVE" : waveID[ ] = {',W 'A', 'V', 'E'}; */
    uint8_t fmtID[4];           /* "fmt " : fmtID[ ] = {',f ''m', 't', ' '}; */
    uint32_t fmtLen;            /* 일반적으로 16 */
    uint16_t fmtTag;            /* 일반적으로 PCM(1) */
    uint16_t nChannels;         /* 채널의 수 */
    uint32_t sampleRate;        /* 샘플링 레이트 */
    uint32_t avgBytesPerSec;    /* 초당 바이트수(Bytes / sec) */
    uint16_t nblockAlign;       /* 한 샘플당 바이트 수: 일반적으로 1 */
    uint16_t bitsPerSample;     /* 샘플당 비트 수(Bits / sample) */
    uint8_t dataID[4];          /* "data" : dataID[ ] = {',d 'a', 't', 'a'}; */
    uint32_t dataLen;           /* 데이터의 크기 */
} WAVHEADER;

#endif
