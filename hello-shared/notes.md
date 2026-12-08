# Notes — Cross-Compiled Shared Library (hello-shared)

- Toolchain: aarch64-linux-gnu- (aarch64-linux-gnu-gcc 11.4.0 and aarch64-linux-gnu-readelf on an x86_64 Ubuntu 22.04 host).
- Build command:
    export CROSS_COMPILE=aarch64-linux-gnu-
    make clean && make
- Runtime loader choice ($ORIGIN): Built hello  with  -Wl,-rpath,'$$ORIGIN' in the Makefile so RUNPATH records $ORIGIN. When hello and libmessage.so are in the same directory on the target system, the dynamic loader resolves libmessage.so relative to hello's directory without a hardcoded host path or manual LD_LIBRARY_PATH.
- Issues solved:
  - Replaced invalid preprocessor macro message.h in message.h with MESSAGE_H and added #endif.
  - Fixed main.c to call outer_msg() directly instead of passing its void return value to printf.
  - Added <stdio.h> and a trailing newline to the message string in message.c.
  - Compiled message.o with -fPIC and linked libmessage.so with -shared, then linked hello against -L. -lmessage.

## Verification Commands (Host)

    export CROSS_COMPILE=aarch64-linux-gnu-
    make clean && make
    file hello libmessage.so
    ${CROSS_COMPILE}readelf -d hello
    ${CROSS_COMPILE}readelf -d libmessage.so
    ${CROSS_COMPILE}readelf -sW hello | grep outer_msg
    ${CROSS_COMPILE}readelf -sW libmessage.so | grep -E "outer_msg|printf"

## Optional — ARM64 Hardware Only (Not Required for Grading)

Copy hello and libmessage.so into the same directory on the ARM64 target and run:

    ./hello
