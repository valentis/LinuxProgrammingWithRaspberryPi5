#include <stdio.h> /* 표준 입출력 함수 사용을 위한 헤더 파일 */
#include <unistd.h> /* POSIX API 함수 사용을 위한 헤더 파일 */
#include <pthread.h> /* POSIX 스레드를 위한 헤더 파일 */

int g_var = 0; /* 여러 스레드와 공유하는 전역 변수 */
pthread_mutex_t mutex; /* 스레드 간의 상호 배제를 위한 뮤텍스 */
pthread_cond_t cond; /* 스레드 간의 동기화를 위한 조건 변수 */

void *inc_function(void *);
void *dec_function(void *);

int main(int argc, char **argv)
{
    pthread_t ptInc, ptDec; /* 스레드 ID를 저장할 변수 선언 */

    /* 뮤텍스와 조건 변수 초기화 */
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&cond, NULL);

    /* 증가 및 감소 스레드 생성 */
    pthread_create(&ptInc, NULL, inc_function, NULL);
    pthread_create(&ptDec, NULL, dec_function, NULL);

    /* 스레드 종료 대기 */
    pthread_join(ptInc, NULL);
    pthread_join(ptDec, NULL);

    /* 뮤텍스와 조건 변수 해제 */
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond);

    return 0;
}

/* 증가 스레드 함수 */
void *inc_function(void *)
{
    while (1) {
        pthread_mutex_lock(&mutex); /* 뮤텍스 잠금 */

        printf("Inc : %d < Before\n", g_var);
        g_var++;
        printf("Inc : %d > After\n", g_var);
        usleep(100000); /* (다른 스레드가 실행될 수 있도록) 0.1초 대기 */

        /* g_var값이 8 이상일 경우, 조건 변수를 사용하여 감소 스레드를 깨우고 자신은 대기 */
        if (g_var >= 8) {
            pthread_cond_signal(&cond); /* 조건 변수에 시그널을 보내 감소 스레드를 깨움 */
            pthread_cond_wait(&cond, &mutex); /* 조건 변수를 기다리며, 뮤텍스 해제 및 대기 */
        }

        pthread_mutex_unlock(&mutex); /* 뮤텍스 잠금 해제 */
    }
    
    return NULL;
}

/* 감소 스레드 함수 */
void *dec_function(void *)
{
    while (1) {
        pthread_mutex_lock(&mutex);

        printf("Dec : %d < Before\n", g_var);
        g_var--;
        printf("Dec : %d > After\n", g_var);

        /* g_var값이 0 이하일 경우, 조건 변수를 사용하여 증가 스레드를 깨우고 자신은 대기 */
        if (g_var <= 0) {
            pthread_cond_signal(&cond); /* 조건 변수에 시그널을 보내 증가 스레드를 깨움 */
            pthread_cond_wait(&cond, &mutex);
        }

        usleep(100000);

        pthread_mutex_unlock(&mutex);
    }

    return NULL;
}
