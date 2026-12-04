#!/bin/sh
# Builds libuvc's frame converters (frame.c, frame-mjpeg.c) and descriptor parsing (device.c)
# on the host with AddressSanitizer and UBSan, and runs frame_test.c and desc_test.c.
# Usage: run.sh [path to libuvc/src/main/jni]  (default: this checkout's)
# Needs clang and Homebrew jpeg-turbo; no device.
set -eu
T=$(cd "$(dirname "$0")" && pwd); J=${1:-$T/../../main/jni}; JT=$(brew --prefix jpeg-turbo)
clang -std=gnu11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -w \
  -D__ANDROID__ -DLOG_NDEBUG -Dgettid=getpid -include unistd.h -DLIBUVC_HAS_JPEG -I"$T/stub" -I"$J" -I"$J/libuvc/include" -I"$J/libusb" -I"$JT/include" \
  "$J/libuvc/src/frame.c" "$J/libuvc/src/frame-mjpeg.c" "$T/frame_test.c" -L"$JT/lib" -ljpeg -o "$T/frame_test"
"$T/frame_test"
clang -std=gnu11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -w \
  -D__ANDROID__ -DLOG_NDEBUG -Dgettid=getpid -include unistd.h -I"$T/stub" -I"$J" -I"$J/libuvc/include" -I"$J/libusb" \
  "$J/libuvc/src/device.c" "$T/libusb_stubs.c" "$T/desc_test.c" -o "$T/desc_test"
"$T/desc_test"
