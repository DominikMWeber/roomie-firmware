/** @file speexdsp_config_types.h
 *
 * @brief Hand-written stand-in for the autoconf-generated
 * speexdsp_config_types.h (normally produced from speexdsp_config_types.h.in
 * by ./configure). This project doesn't run autotools, so these typedefs are
 * filled in directly from <stdint.h>, which the xtensa toolchain has.
 *
 * @par
 * See VENDORING.md in this directory for details.
 */
#ifndef __SPEEX_TYPES_H__
#define __SPEEX_TYPES_H__

#include <stdint.h>

typedef int16_t  spx_int16_t;
typedef uint16_t spx_uint16_t;
typedef int32_t  spx_int32_t;
typedef uint32_t spx_uint32_t;

#endif
