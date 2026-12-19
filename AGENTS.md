# LSWF

## Build

Use 8 parallel jobs:

    make -j8 sample widget_sample login_sample multi_window_sample calculator_sample
    ./build/calculator_sample

To check a sample without a window, add a timeout. Exit code 124 means it ran until the timeout:

    SDL_VIDEO_DRIVER=offscreen timeout 4 ./build/login_sample

## Windows (MinGW, run under Wine)

One-time install:

    sudo dnf install mingw64-gcc mingw64-SDL3 wine

Build and run:

    make -f Makefile.win32 -j8
    make -f Makefile.win32 run-calculator_sample

Output goes to `build-win32/`, separate from the Linux `build/`.

## Sanitizers (AddressSanitizer and UBSan)

One-time install:

    sudo dnf install libasan libubsan

Build and run:

    make clean
    make CFLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g" \
         LDFLAGS="-fsanitize=address,undefined" \
         sample widget_sample login_sample multi_window_sample
    ASAN_OPTIONS=detect_leaks=0 SDL_VIDEO_DRIVER=offscreen timeout 4 ./build/login_sample

Leak detection stays off. SDL3 allocates about 22 KB when it first creates a renderer, and it
never frees it. A program that only calls SDL reports the same amount.

Run `make clean` before a normal build, because sanitizer objects don't link into a normal build.
