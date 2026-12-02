#!/bin/sh
i=1
sum=0
while [ $i -le 10 ] # while 문의 사용
do
    printf "$i\n"
    sum=$(($sum + $i))
    i=$((i + 1))
done # 순환문의 끝을 지정
printf "$sum\n"
