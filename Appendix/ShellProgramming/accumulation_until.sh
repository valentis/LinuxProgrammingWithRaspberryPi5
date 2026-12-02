#!/bin/sh
i=1
sum=0
until [ $i -le 0 ] || [ $i -gt 10 ] # until 문의 사용
do
    printf "$i\n"
    sum=$(($sum + $i))
    i=$((i + 1))
done # 순환문의 끝을 지정
printf "$sum\n"
