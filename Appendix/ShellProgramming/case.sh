#!/bin/sh
# 명령행 인자의 사용: 인자가 없는 경우에 메시지를 출력하고 스크립트를 종료한다.
if [ $# -le 0 ]
then
    printf "usage : $0 number\n"
    exit 1;
fi

case $1 # case 문의 사용
in
    0) # 조건이 0인 경우
       printf "일요일\n" ;;
    1) # 조건이 1인 경우
       printf "월요일\n" ;;
    2) # 조건이 2인 경우
       printf "화요일\n" ;;
    3) # 조건이 3인 경우
       printf "수요일\n" ;;
    4) # 조건이 4인 경우
       printf "목요일\n" ;;
    5) # 조건이 5인 경우
       printf "금요일\n" ;;
    6 | *) # 조건이 6이거나 앞의 조건이 아닌 경우
       printf "토요일\n" ;;
esac
