#!/bin/sh
gst-launch-1.0 -v udpsrc port=5000 ! multipartdemux ! \
jpegdec ! videoconvert ! autovideosink
