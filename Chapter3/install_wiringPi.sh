#!/bin/sh
git clone https://github.com/WiringPi/WiringPi.git
cd WiringPi
./build debian
sudo apt install ./debian-template/wiringpi_3.20_arm64.deb
