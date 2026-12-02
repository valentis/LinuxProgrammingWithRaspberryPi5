#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define SERVER_PORT 5100
#define MAX_CLIENTS 10

int ssock;
int client_fds[MAX_CLIENTS];

/* 소켓을 비동기(O_ASYNC) 및 비차단(O_NONBLOCK) 모드로 설정하는 함수 */
void set_async_nonblock(int fd) {
    // 1. 소켓 이벤트를 수신할 프로세스(자신) 지정
    fcntl(fd, F_SETOWN, getpid());

    // 2. 비차단(O_NONBLOCK) 및 비동기(O_ASYNC) 플래그 설정
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_ASYNC | O_NONBLOCK);
}

/* SIGIO 발생 시 실행되는 시그널 핸들러 */
void sigio_handler(int signo) {
    (void)signo;
    struct sockaddr_in cliaddr;
    socklen_t clen = sizeof(cliaddr);
    char mesg[BUFSIZ];
    int i, n;

    // A. 듣기 소켓(ssock)에 이벤트가 발생했는지 확인 (신규 접속 처리)
    while (1) {
        int csock = accept(ssock, (struct sockaddr*)&cliaddr, &clen);
        if (csock < 0) {
            // EWOULDBLOCK / EAGAIN 은 더 이상 대기 중인 접속 요청이 없음을 의미
            if (errno == EWOULDBLOCK || errno == EAGAIN) break;
            perror("accept()");
            break;
        }

        printf("[SIGIO] New Client Connected! (fd: %d)\n", csock);

        // 신규 소켓도 SIGIO를 발생시키도록 비동기/비차단 설정
        set_async_nonblock(csock);

        // 배열에 추가
        int added = 0;
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (client_fds[i] < 0) {
                client_fds[i] = csock;
                added = 1;
                break;
            }
        }
        if (!added) {
            printf("Client limit reached. Closing connection.\n");
            close(csock);
        }
    }

    // B. 클라이언트 소켓들에서 이벤트가 발생했는지 확인 (데이터 수신/종료 처리)
    for (i = 0; i < MAX_CLIENTS; i++) {
        int fd = client_fds[i];
        if (fd < 0) continue;

        while (1) {
            memset(mesg, 0, sizeof(mesg));
            n = read(fd, mesg, sizeof(mesg) - 1);

            if (n < 0) {
                // 더 이상 읽을 데이터가 없으면 루프 탈출
                if (errno == EWOULDBLOCK || errno == EAGAIN) break;
                // 에러 발생 시 소켓 닫기
                close(fd);
                client_fds[i] = -1;
                break;
            } else if (n == 0) {
                // 클라이언트 연결 종료
                printf("[SIGIO] Client disconnected (fd: %d)\n", fd);
                close(fd);
                client_fds[i] = -1;
                break;
            } else {
                // Echo 데이터 전송
                printf("[SIGIO] Received (fd %d): %s", fd, mesg);
                write(fd, mesg, n);
            }
        }
    }
}

int main() {
    struct sockaddr_in servaddr;
    int i;

    for (i = 0; i < MAX_CLIENTS; i++) client_fds[i] = -1;

    // 1. SIGIO 시그널 핸들러 등록
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigio_handler;
    sa.sa_flags = SA_RESTART; // 시스템 호출 자동 재시도
    sigaction(SIGIO, &sa, NULL);

    // 2. 서버 소켓 생성 및 바인딩
    if ((ssock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket()");
        return -1;
    }

    int opt = 1;
    setsockopt(ssock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(SERVER_PORT);

    if (bind(ssock, (struct sockaddr*)&servaddr, sizeof(servaddr)) < 0) {
        perror("bind()");
        return -1;
    }

    if (listen(ssock, 8) < 0) {
        perror("listen()");
        return -1;
    }

    // 3. 서버 듣기 소켓을 비동기/비차단 모드로 설정
    set_async_nonblock(ssock);

    printf("Signal-driven Async Server started on port %d...\n", SERVER_PORT);

    // 4. 메인 루프: I/O 대기를 하지 않고 자기 할 일을 함 (여기서는 단순 대기)
    while (1) {
        // select()나 poll() 없이 무한 루프나 pause() 등으로 대기 가능
        pause(); // 시그널이 도착할 때까지 프로세스 휴식
    }

    close(ssock);
    return 0;
}
