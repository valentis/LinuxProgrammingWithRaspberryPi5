#!/bin/sh
./darknet detector demo cfg/coco.data cfg/yolov3.cfg yolov3.weights test.mp4 -ext_output -out_filename yolo_test.avi
