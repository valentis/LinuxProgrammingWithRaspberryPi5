#include <stdio.h>
#include <unistd.h>
#include <stdlib.h> /* exit( ) 함수를 위해 사용 */
#include <string.h> /* strsignal( ) 함수를 위해 사용 */
#include <signal.h> /* signal( ) 함수를 위해 사용 */
#include <sys/sem.h> /* 세마포어를 위한 헤더 파일 */

static int cnt = 0; /* 세마포어에서 사용할 임계 구역 변수 */
static int semid; /* 세마포어를 위한 전역 변수 */

void p( ) /* 세마포어의 P 연산 */
{
    struct sembuf pbuf;
    pbuf.sem_num = 0;
    pbuf.sem_op = -1;
    pbuf.sem_flg = SEM_UNDO;

    if(semop(semid, &pbuf, 1) == -1) /* 세마포어의 감소 연산을 수행한다. */
        perror("p : semop( )");
    else
        printf("p : %d\n", ++cnt); /* 전역 변수 cnt값을 증가 */
}

void v( ) /* 세마포어의 V 연산 */
{
    struct sembuf vbuf;
    vbuf.sem_num = 0;
    vbuf.sem_op = 1;
    vbuf.sem_flg = SEM_UNDO;
    if(semop(semid, &vbuf, 1) == -1) /* 세마포어의 증가 연산을 수행한다. */
        perror("v : semop( )");
    else
        printf("v : %d\n", --cnt); /* 전역 변수 cnt값을 감소 */
}

static void sigHandler(int signo) /* 시그널 번호를 인자로 받아 처리. */
{
    if(signo == SIGINT) { /* Ctrl + C 키를 눌렀을 때 처리 */
        v( );
    } else if (signo == SIGTSTP) { /* Ctrl + Z 키를 눌렀을 때 처리 */
        p( );
    } else {
        fprintf(stderr, "Catched signal : %s\n", strsignal(signo));
    }
}

int main(int argc, char **argv)
{
    union semun { /* semun 공용체 */
        int val;
        struct semid_ds *buf;
        unsigned short *arrary;
    } arg;

    /* SIGINT의 처리를 위한 핸들러 등록 */
    if(signal(SIGINT, sigHandler) == SIG_ERR) {
        perror("signal( ) : SIGINT");
        return -1;
    }
    signal(SIGTSTP, sigHandler);

    /* 세마포어에 대한 채널 얻기 */
    if((semid = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666)) == -1) {
        perror("semget( )");
        return -1;
    }

    arg.val = 8; /* 세마포어값을 8로 설정 */
    if(semctl(semid, 0, SETVAL, arg) == -1) {
        perror("semctl( ) : SETVAL");
        return -1;
    }

    p( );
    for(int i = 0; cnt != 0; i++) {
        printf("\r%d", i); /* 현재 줄에 덮어쓰면서 출력 */
        fflush(NULL); /* 개행 문자가 없으므로 바로 출력하지 않기 때문에 강제로 출력 */
        usleep(1000000);
    }

    /* 세마포어에 대한 채널 삭제 */
    if(semctl(semid, 0, IPC_RMID, arg) == -1) {
        perror("semctl( ) : IPC_RMID");
        return -1;
    }

    return 0;
}
