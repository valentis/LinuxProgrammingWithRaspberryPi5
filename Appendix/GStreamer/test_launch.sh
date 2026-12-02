#!/bin/sh
gst-launch-1.0 playbin uri=https://test-videos.co.uk/vids/bigbuckbunny/mp4/h264/720/Big_Buck_Bunny_720_10s_30MB.mp4
gst-launch-1.0 videotestsrc pattern=0 ! autovideosink
gst-launch-1.0 audiotestsrc ! audioresample ! autoaudiosink
