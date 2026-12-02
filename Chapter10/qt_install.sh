#!/bin/sh
sudo apt install -y make cmake build-essential gcc git bison flex python3 gperf pkg-config nodejs npm clang libclang-dev ninja-build libfontconfig1-dev libfreetype6-dev libx11-dev libx11-xcb-dev libxextdev libxfixes-dev libxi-dev libxrender-dev libxcb1-dev libxcb-cursor-dev libxcb-composite0-dev libxcb-glx0-dev libxcb-keysyms1-dev libxcb-image0-dev libxcb-shm0-dev libxcb-icccm4-dev libxcb-sync-dev libxcb-xfixes0-dev libxcb-shape0-dev libxcb-randr0-dev libxcb-render-util0-dev libxcb-util-dev libxcb-xinerama0-dev libxcb-xkb-dev libxkbcommon-dev libxkbcommon-x11-dev libatspi2.0-dev libgl1-mesa-dev libglu1-mesa-dev freeglut3-dev libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev gstreamer1.0-tools gstreamer1.0-plugins-good gstreamer1.0-plugins-bad mesa-vulkan-drivers libxshmfence-dev libasound2-dev libjsoncpp-dev liblcms2-dev libminizip-dev libopus-dev libpulse-dev libxslt1-dev libcups2-dev libxcb-xinput-dev
git clone git://code.qt.io/qt/qt5.git qt6
cd qt6
git switch 6.6.3
./init-repository
cd cmake
../configure -release -optimize-size -prefix /usr/local/qt6 -qt-pcre \
-gbm -opengl es2 -nomake examples -nomake tests -skip qtwebengine -skip qtwebchannel -skip qtwebview -skip qt3d -skip qtmultimedia -skip qtconnectivity -skip qtlocation -skip qttranslations -skip qtdoc -skip qtspeech -Wno-dev
cmake --build . -j$(nproc)
sudo cmake --install .
/usr/local/qt6/bin/qmake -v
