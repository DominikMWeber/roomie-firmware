#ifndef __VERSION_H__
#define __VERSION_H__

#include "generated/fw_version.h"

#ifndef FW_VERSION_STRING
#define FW_VERSION_STRING "unknown"
#endif

/* Shared with fw_update.c so the marker literal can't drift between the
 * embedding side (this header / version.c) and the scanning side. */
#define FW_VERSION_MARKER_PREFIX "@(#)FW_VERSION:"

#ifdef __cplusplus
extern "C"
{
#endif

    /* Searchable marker so the version can be extracted from a raw .bin via
     * `strings firmware.bin | grep FW_VERSION`. */
    extern const char fw_version_marker[];

#ifdef __cplusplus
}
#endif

#endif // __VERSION_H__
