#!/bin/bash
i=1
sum=0
printf "Input a number : "
read -r j # 사용자에게서 숫자를 입력받는다.
for ((i=1; i<=j; i++)) # for 문의 사용
do
    if [ $[i%2] -eq 1 ] # if 문의 사용: 2로 나눠서 나머지가 1인 경우
    then
        printf "$i\n"
        sum=$(($sum + $i))
    fi
done
printf "$sum\n"
