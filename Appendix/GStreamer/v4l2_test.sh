#!/bin/sh
#gst-launch-1.0 v4l2src device=/dev/video0 ! videoconvert ! autovideosink
WAYLAND_DISPLAY=wayland-1 gst-launch-1.0 libcamerasrc ! videoconvert ! autovideosink
