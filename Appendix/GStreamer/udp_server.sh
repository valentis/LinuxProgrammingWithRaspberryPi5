#!/bin/sh
gst-launch-1.0 libcamerasrc ! \
video/x-raw,colorimetry=bt709,format=NV12,width=640,height=400,framerate=30/1 ! \
queue ! jpegenc ! multipartmux ! udpsink host=172.30.1.87 port=5000
