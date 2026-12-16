/* ow-core little-endian byte access. Every ow-core file format is little-endian, field by field.
 * SPDX-License-Identifier: MIT */
#ifndef OW_BYTES_H
#define OW_BYTES_H
#include <stdint.h>

static inline void ow_w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void ow_w32(uint8_t *p, uint32_t v) { ow_w16(p, v); ow_w16(p + 2, v >> 16); }
static inline void ow_w64(uint8_t *p, uint64_t v) { ow_w32(p, (uint32_t)v); ow_w32(p + 4, (uint32_t)(v >> 32)); }
static inline uint32_t ow_r16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static inline uint32_t ow_r32(const uint8_t *p) { return ow_r16(p) | (ow_r16(p + 2) << 16); }
static inline uint64_t ow_r64(const uint8_t *p) { return (uint64_t)ow_r32(p) | ((uint64_t)ow_r32(p + 4) << 32); }
#endif
