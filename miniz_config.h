/* miniz_config.h — 4More (Visual C, ZIP/GZ read-only), Build 13.30
 *
 * Include / force-include *before* miniz.h and before compiling miniz.c
 * (same defines in every TU that touches miniz).
 *
 * 4More: list + extract ZIP, inflate for .gz; Unicode paths via CreateFileW
 * and custom mz_file_read_func. Never writes archives, never compresses,
 * never uses stdio fopen on the archive path.
 *
 * --- Feature strip (must keep tinfl + mz_zip_reader_*) ---
 *   MINIZ_NO_STDIO                  no fopen/fread helpers
 *   MINIZ_NO_TIME                   no time()/mktime in the reader: ZIP dates are read raw
 *                                   through mz4_zip_dos_time() (miniz_build.c)
 *   MINIZ_NO_DEFLATE_APIS           no tdefl / compress / PNG writer path
 *   MINIZ_NO_ARCHIVE_WRITING_APIS   no mz_zip_writer_*
 *   MINIZ_NO_ZLIB_APIS              no compress()/uncompress() wrappers
 *   MINIZ_NO_ZLIB_COMPATIBLE_NAMES  no inflate/deflate symbol aliases
 *
 * Do NOT define:
 *   MINIZ_NO_INFLATE_APIS   — kills tinfl (extract + .gz)
 *   MINIZ_NO_ARCHIVE_APIS   — kills mz_zip_reader_*
 *   MINIZ_NO_MALLOC         — reader needs heap for central directory
 *
 * --- CPU / MSVC (x86 and x64; Win32 is little-endian) ---
 * Force endian + unaligned paths so MSVC does not depend on __BYTE_ORDER__
 * (often unset). Unaligned loads help tinfl/ZIP LE16/LE32 parsing.
 * MINIZ_UNALIGNED_USE_MEMCPY keeps loads defined (memcpy) if you prefer
 * zero UB risk; omit it for slightly tighter codegen on x64 MSVC.
 */
#pragma once
#ifndef MINIZ_CONFIG_H_
#define MINIZ_CONFIG_H_

/* ---- API surface: read-only ---- */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES

/* ---- Target: Visual C on Windows x86/x64 ---- */
#ifndef MINIZ_LITTLE_ENDIAN
#define MINIZ_LITTLE_ENDIAN 1
#endif

#ifndef MINIZ_USE_UNALIGNED_LOADS_AND_STORES
#define MINIZ_USE_UNALIGNED_LOADS_AND_STORES 1
#endif

/* Prefer memcpy-based unaligned access (safe + still fast under MSVC).
 * Comment out the next line if you want direct *(uint16/32*) loads. */
#define MINIZ_UNALIGNED_USE_MEMCPY

/* 64-bit registers: auto-set by miniz for _M_X64 / _WIN64.
 * Optional explicit force for x64-only builds:
 */
#if defined(_M_X64) || defined(_WIN64)
#ifndef MINIZ_HAS_64BIT_REGISTERS
#define MINIZ_HAS_64BIT_REGISTERS 1
#endif
#endif

#endif /* MINIZ_CONFIG_H_ */
