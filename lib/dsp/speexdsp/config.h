#ifndef ROOMIE_SPEEXDSP_CONFIG_H
#define ROOMIE_SPEEXDSP_CONFIG_H

/**
 * Hand-written stand-in for the autoconf-generated config.h (normally
 * produced by ./configure). Picked up via -DHAVE_CONFIG_H in
 * platformio.ini, which makes mdf.c/preprocess.c/fftwrap.c/smallft.c/
 * filterbank.c/os_support.h each do `#include "config.h"`.
 *
 * See VENDORING.md in this directory for what was vendored and why.
 */

#define FLOATING_POINT /* ESP32-S3 has a hardware FPU; no fixed-point build needed */
#define USE_SMALLFT    /* self-contained FFT backend; avoids vendoring kiss_fft */
#define EXPORT         /* static-lib build, no DLL symbol visibility needed */

#endif /* ROOMIE_SPEEXDSP_CONFIG_H */
