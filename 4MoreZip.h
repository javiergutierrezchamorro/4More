// 4MoreZip.h — ZIP archive browse/view helpers (miniz, no DLL)
// Build 9.02: open a .zip, list entries, extract one entry to a heap buffer
// without writing anything to disk.
#pragma once
#ifndef _4MORE_ZIP_H_
#define _4MORE_ZIP_H_

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ZipArc ZipArc;

ZipArc* ZipOpen(LPCWSTR pszPath, const char** pErr);
void    ZipClose(ZipArc* z);

unsigned ZipCount(ZipArc* z);

// UTF-8 entry name into buf (always NUL-terminated). Returns length without NUL.
unsigned ZipEntryName(ZipArc* z, unsigned i, char* buf, unsigned cchBuf);

// 9.02: one central-directory parse for everything a list row needs (UTF-8
// name truncated to cchBuf on a UTF-8 boundary, directory flag, uncompressed
// size). Any output pointer may be NULL.
void    ZipEntryStat(ZipArc* z, unsigned i, char* buf, unsigned cchBuf, int* pIsDir, ULONGLONG* pSize);

int     ZipEntryIsDir(ZipArc* z, unsigned i);   // 9.05: asks miniz directly (no stat)

// Extract to new[] buffer (caller delete[]). Caps uncompressed size at maxBytes.
BYTE*   ZipExtract(ZipArc* z, unsigned i, size_t maxBytes, size_t* pOutSize, const char** pErr);

int     ZipLooksLikeZip(LPCWSTR pszPath);

// 9.01: extension-only test for real archives (.zip .jar ...), no file I/O. The Lister marks
// them like directories; Office / EPUB / ODF files stay plain files.
int     ZipExtIsArchive(LPCWSTR pszPath);

#ifdef __cplusplus
}
#endif
#endif
