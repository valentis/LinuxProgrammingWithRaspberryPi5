#!/bin/sh
gst-launch-1.0 libcamerasrc ! \
video/x-raw,colorimetry=bt709,format=NV12,width=1280,height=720,framerate=30/1 ! \
queue ! jpegenc ! multipartmux ! tcpserversink host=라즈베리_파이의_IP주소port=5000
