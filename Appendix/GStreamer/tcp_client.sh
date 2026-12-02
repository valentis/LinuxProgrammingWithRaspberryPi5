#!/bin/sh
gst-launch-1.0 tcpclientsrc host=172.30.1.87 port=5000 ! \
multipartdemux ! jpegdec ! autovideosink
