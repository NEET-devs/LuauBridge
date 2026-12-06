#!/bin/bash

PLATFORM="win32" ARCH="x64" CC="x86_64-w64-mingw32ucrt-gcc" CXX="x86_64-w64-mingw32ucrt-g++" MAKE_LUAU=true ./compile.sh

PLATFORM="linux" ARCH="x64" CC="gcc" CXX="g++" MAKE_LUAU=true ./compile.sh

PLATFORM="linux" ARCH="aarch64" CC="aarch64-linux-gnu-gcc" CXX="aarch64-linux-gnu-g++" MAKE_LUAU=true ./compile.sh
