// 4MoreZip.h — ZIP archive browse/view helpers (miniz, no DLL)
// Build 9.00: open a .zip, list entries, extract one entry to a heap buffer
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

int     ZipEntryIsDir(ZipArc* z, unsigned i);
ULONGLONG ZipEntrySize(ZipArc* z, unsigned i);

// Extract to new[] buffer (caller delete[]). Caps uncompressed size at maxBytes.
BYTE*   ZipExtract(ZipArc* z, unsigned i, size_t maxBytes, size_t* pOutSize, const char** pErr);

int     ZipLooksLikeZip(LPCWSTR pszPath);

#ifdef __cplusplus
}
#endif
#endif
