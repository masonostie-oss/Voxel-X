/* SPDX-License-Identifier: MIT */
#ifndef OW_CRC_H
#define OW_CRC_H
#include <stdint.h>
#include <stddef.h>
/* CRC-32 (IEEE, as zip and PNG); chain calls by passing the previous result, start with 0 */
uint32_t ow_crc32(uint32_t crc, const void *data, size_t n);
#endif
