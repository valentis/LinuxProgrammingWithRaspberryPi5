#include <stdio.h>

int main(int argc, char** argv)
{
    char line[BUFSIZ];
    FILE* pfp = popen("date", "r"); /* date 명령의 실행 결과 읽기 */
    while (fgets(line, sizeof(line), pfp) != NULL) { /* 결과를 버퍼에 읽어서 출력 */
        printf("%s", line);
    }
    pclose(pfp); /* 자원 해제 */

    return 0;
}
