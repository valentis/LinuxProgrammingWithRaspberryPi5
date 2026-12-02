#include <stdlib.h>
#include <linux/unistd.h>
#include <sys/syscall.h>    /* syscall( ) 함수 정의 */
#include <unistd.h>         /* syscall 번호를 포함 */

int helloworld(void)
{
    return syscall(__NR_helloworld);
};

int main(int argc, char** argv)
{
    int ret = helloworld();
    return ret;
}
