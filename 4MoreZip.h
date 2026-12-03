// 4MoreZip.h — archive browse/view helpers (miniz, no DLL)
// Build 9.19: ZIP + TAR + gzip (.gz / .tar.gz / .tgz / .svgz). Same API as
// the ZIP-only 9.02 surface: open, list by index, extract one entry to a
// heap buffer without writing anything to disk.
#pragma once
#ifndef _4MORE_ZIP_H_
#define _4MORE_ZIP_H_

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ZipArc ZipArc;

ZipArc* ZipOpen(LPCWSTR pszPath, const char** pErr);
// Open archive from a memory buffer (nested ZIP / gzip→ZIP). own: 1=mz_free, 2=delete[].
ZipArc* ZipOpenMem(BYTE* data, size_t len, int own, const char** pErr);
void    ZipClose(ZipArc* z);

unsigned ZipCount(ZipArc* z);

// UTF-8 entry name into buf (always NUL-terminated). Returns length without NUL.
unsigned ZipEntryName(ZipArc* z, unsigned i, char* buf, unsigned cchBuf);

// One central-directory / tar-header parse for everything a list row needs
// (UTF-8 name truncated to cchBuf on a UTF-8 boundary, directory flag,
// uncompressed size). Any output pointer may be NULL.
void    ZipEntryStat(ZipArc* z, unsigned i, char* buf, unsigned cchBuf, int* pIsDir, ULONGLONG* pSize);

int     ZipEntryIsDir(ZipArc* z, unsigned i);

// Extract to new[] buffer (caller delete[]). Caps uncompressed size at maxBytes.
// Oversized members return their FIRST maxBytes (caller compares sizes).
BYTE*   ZipExtract(ZipArc* z, unsigned i, size_t maxBytes, size_t* pOutSize, const char** pErr);

int     ZipLooksLikeZip(LPCWSTR pszPath);

// Extension-only test for real archives the Lister marks like directories.
// Includes .zip family, .tar, .tgz / .tar.gz, .gz, .svgz.
int     ZipExtIsArchive(LPCWSTR pszPath);

// Extension-only: archives + Office/ODF containers (.docx/.xlsx/…). No I/O.
// Use for Enter → list without opening the file for a magic probe.
int     ZipExtIsOpenable(LPCWSTR pszPath);

#ifdef __cplusplus
}
#endif
#endif
