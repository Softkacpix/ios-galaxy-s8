#!/bin/bash
# Compile one xnu source file on a Linux host with clang, using the patched
# tree and generated headers from a CI artifact. This catches C errors in
# minutes instead of a full macOS build.
#
#   tools/localcheck.sh BUILDTREE_FILE [...]
#
# BUILDTREE_FILE is a path under the unpacked buildtree.tgz, for example
# xnu/bsd/dev/s8_gpu.c. The tree must be at $TREE (default /tmp/bt).
set -euo pipefail
TREE=${TREE:-/tmp/bt}
O=$TREE/build/xnu.obj/DEVELOPMENT_ARM64_A5XELTE
MODE=${MODE:--fsyntax-only}
clang $MODE -o /tmp/localcheck.o -target arm64-apple-ios15.0 -mkernel -nostdinc -nostdlibinc \
 -DKERNEL -DKERNEL_PRIVATE -DXNU_KERNEL_PRIVATE -DPRIVATE=1 -DXNU_TARGET_OS_IOS \
 -DARM64_BOARD_CONFIG_A5XELTE -DDEVELOPMENT -DDREAMLTE \
 -I "$TREE/stub" -I "$TREE/xnu/EXTERNAL_HEADERS" -I "$TREE/build/xnu.obj/EXPORT_HDRS" \
 -I "$TREE/xnu/bsd" -I "$TREE/xnu/osfmk" -I "$TREE/xnu/libkern" -I "$TREE/xnu/pexpert" \
 -I "$TREE/xnu/iokit" -I "$TREE/xnu/security" -I "$TREE/xnu/libsa" \
 -I "$O/bsd/DEVELOPMENT" -I "$O/osfmk/DEVELOPMENT" -I "$O/libkern/DEVELOPMENT" \
 -I "$O/pexpert/DEVELOPMENT" -I "$O/iokit/DEVELOPMENT" -I "$O/security/DEVELOPMENT" \
 -I "$O/libsa/DEVELOPMENT" -I "$TREE/fakeroot/usr/local/include" "$@"
echo "localcheck: OK"
