#!/bin/sh
sudo mknod /dev/gpioled c 200 0
ls -al /dev/gpioled
sudo chmod 666 /dev/gpioled

echo ">> LED On and Wait for 3 seconds"
./gpio 1
dmesg | tail -4
sleep 3

echo ">> Off the LED"
./gpio 0
dmesg | tail -4
