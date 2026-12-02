#!/bin/sh
./test-launch "libcamerasrc ! video/x-raw,colorimetry=bt709,format=NV12,width=640,height=400,framerate=30/1 ! queue ! x264enc tune=zerolatency bitrate=500 speed-preset=ultrafast ! h264parse ! rtph264pay name=pay0 pt=96"
