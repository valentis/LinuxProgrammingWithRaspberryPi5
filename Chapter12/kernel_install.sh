#!/bin/sh

git clone --depth=1 https://github.com/raspberrypi/linux
sudo apt install libncurses5-dev bc bison flex libssl-dev make
sudo mv linux /usr/src
cd /usr/src/linux
KERNEL=kernel_2712
sudo make mrproper && sudo make bcm2712_defconfig
sudo make menuconfig
sudo make -j6 Image.gz modules dtbs
sudo make modules_install
sudo cp /boot/firmware/$KERNEL.img /boot/firmware/$KERNEL-backup.img
sudo cp arch/arm64/boot/Image.gz /boot/firmware/$KERNEL.img
sudo cp arch/arm64/boot/dts/broadcom/*.dtb /boot/firmware/
sudo cp arch/arm64/boot/dts/overlays/*.dtb* /boot/firmware/overlays/
sudo cp arch/arm64/boot/dts/overlays/README /boot/firmware/overlays/
sudo reboot
