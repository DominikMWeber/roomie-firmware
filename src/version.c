/** @file version.c
 *
 * @brief Searchable firmware version marker, embedded in the binary.
 *
 * @par
 * COPYRIGHT NOTICE: (c) 2025 Dominik Weber. All rights reserved.
 */

#include "version.h"

const char fw_version_marker[] = FW_VERSION_MARKER_PREFIX FW_VERSION_STRING;
