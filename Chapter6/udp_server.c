#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#define UDP_PORT 5100

int main(int argc, char **argv)
{
    int sockfd, n;
    struct sockaddr_in servaddr, cliaddr;
    socklen_t len;
    char mesg[BUFSIZ];

    sockfd = socket(AF_INET, SOCK_DGRAM, 0); /* UDP를 위한 소켓 생성 */

    /* 접속되는 클라이언트를 위한 주소 설정 후 운영체제에 서비스 등록 */
    memset(&servaddr, 0, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
    servaddr.sin_port = htons(UDP_PORT);
    bind(sockfd, (struct sockaddr *)&servaddr, sizeof(servaddr));

    /* 클라이언트로부터 메시지를 받아서 다시 클라이언트로 전송 */
    do {
        char addr[BUFSIZ];
        len = sizeof(cliaddr);
        n = recvfrom(sockfd, mesg, BUFSIZ, 0, (struct sockaddr *)&cliaddr, &len);
        sendto(sockfd, mesg, n, 0, (struct sockaddr *)&cliaddr, sizeof(cliaddr));
        mesg[n] = '\0';
        inet_ntop(AF_INET, &cliaddr.sin_addr, addr, BUFSIZ);
        printf("Received data(%s) : %s", addr, mesg);
    } while(strncmp(mesg, "q", 1));

    close(sockfd); /* 사용이 끝난 후 소켓 닫기 */

    return 0;
}
