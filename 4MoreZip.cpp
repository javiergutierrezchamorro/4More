// 4MoreZip.cpp — miniz wrapper for 4More 9.00 (static link, no DLL)
// Unicode paths: CreateFileW + custom mz_file_read_func (MINIZ_NO_STDIO).
#include "miniz_config.h"
#include "miniz.h"

#include "4MoreZip.h"
#include <shlwapi.h>

#include <stdlib.h>
#include <string.h>
#include <new>

struct ZipArc {
    mz_zip_archive za;
    HANDLE hFile;
    /* path lives in the caller (g_szZipPath); not stored here */
};

static size_t ZipIoRead(void* opaque, mz_uint64 file_ofs, void* buf, size_t n)
{
    HANDLE h = (HANDLE)opaque;
    if (h == INVALID_HANDLE_VALUE || buf == NULL || n == 0)
        return 0;
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)file_ofs;
    if (!SetFilePointerEx(h, li, NULL, FILE_BEGIN))
        return 0;
    if (n > 0xFFFFFFFFu)
        n = 0xFFFFFFFFu;
    DWORD got = 0;
    if (!ReadFile(h, buf, (DWORD)n, &got, NULL))
        return 0;
    return (size_t)got;
}

static int ExtIsZip(LPCWSTR psz)
{
    if (psz == NULL || psz[0] == L'\0')
        return 0;
    const WCHAR* dot = PathFindExtensionW(psz);
    if (dot == NULL || *dot == 0)
        return 0;
    static const WCHAR* kExts[] = {
        L".zip", L".zipx", L".jar", L".apk", L".wsz",
        L".docx", L".xlsx", L".pptx", L".odt", L".ods", L".odp",
        L".epub", L".cbz", L".nupkg", L".whl",
        NULL
    };
    for (int i = 0; kExts[i]; i++)
        if (lstrcmpiW(dot, kExts[i]) == 0)
            return 1;
    return 0;
}

int ZipLooksLikeZip(LPCWSTR pszPath)
{
    if (pszPath == NULL || pszPath[0] == L'\0')
        return 0;
    if (ExtIsZip(pszPath))
        return 1;
    HANDLE h = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    BYTE b[4] = {};
    DWORD rd = 0;
    BOOL ok = ReadFile(h, b, 4, &rd, NULL);
    CloseHandle(h);
    if (!ok || rd < 4)
        return 0;
    // Local header / empty EOCD / span marker
    return (b[0] == 0x50 && b[1] == 0x4B &&
            ((b[2] == 0x03 && b[3] == 0x04) ||
             (b[2] == 0x05 && b[3] == 0x06) ||
             (b[2] == 0x07 && b[3] == 0x08))) ? 1 : 0;
}

ZipArc* ZipOpen(LPCWSTR pszPath, const char** pErr)
{
    if (pErr) *pErr = NULL;
    if (pszPath == NULL || pszPath[0] == L'\0')
    {
        if (pErr) *pErr = "empty path";
        return NULL;
    }
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    z->hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (z->hFile == INVALID_HANDLE_VALUE)
    {
        free(z);
        if (pErr) *pErr = "cannot open file";
        return NULL;
    }
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(z->hFile, &sz) || sz.QuadPart <= 0)
    {
        CloseHandle(z->hFile);
        free(z);
        if (pErr) *pErr = "empty or unreadable file";
        return NULL;
    }
    mz_zip_zero_struct(&z->za);
    z->za.m_pRead = ZipIoRead;
    z->za.m_pIO_opaque = z->hFile;
    if (!mz_zip_reader_init(&z->za, (mz_uint64)sz.QuadPart, 0))
    {
        if (pErr)
        {
            const char* s = mz_zip_get_error_string(mz_zip_get_last_error(&z->za));
            *pErr = (s != NULL) ? s : "not a valid ZIP archive";
        }
        CloseHandle(z->hFile);
        free(z);
        return NULL;
    }
    return z;
}

void ZipClose(ZipArc* z)
{
    if (z == NULL)
        return;
    mz_zip_reader_end(&z->za);
    if (z->hFile != NULL && z->hFile != INVALID_HANDLE_VALUE)
        CloseHandle(z->hFile);
    free(z);
}

unsigned ZipCount(ZipArc* z)
{
    return z ? mz_zip_reader_get_num_files(&z->za) : 0;
}

unsigned ZipEntryName(ZipArc* z, unsigned i, char* buf, unsigned cchBuf)
{
    if (buf == NULL || cchBuf == 0)
        return 0;
    buf[0] = 0;
    if (z == NULL)
        return 0;
    mz_zip_archive_file_stat st;
    memset(&st, 0, sizeof(st));
    if (!mz_zip_reader_file_stat(&z->za, i, &st))
        return 0;
    unsigned n = 0;
    while (st.m_filename[n] && n + 1 < cchBuf)
    {
        buf[n] = st.m_filename[n];
        n++;
    }
    buf[n] = 0;
    return n;
}

int ZipEntryIsDir(ZipArc* z, unsigned i)
{
    return (z != NULL && mz_zip_reader_is_file_a_directory(&z->za, i)) ? 1 : 0;
}

ULONGLONG ZipEntrySize(ZipArc* z, unsigned i)
{
    if (z == NULL)
        return 0;
    mz_zip_archive_file_stat st;
    memset(&st, 0, sizeof(st));
    if (!mz_zip_reader_file_stat(&z->za, i, &st))
        return 0;
    return (ULONGLONG)st.m_uncomp_size;
}

BYTE* ZipExtract(ZipArc* z, unsigned i, size_t maxBytes, size_t* pOutSize, const char** pErr)
{
    if (pOutSize) *pOutSize = 0;
    if (pErr) *pErr = NULL;
    if (z == NULL)
    {
        if (pErr) *pErr = "no archive";
        return NULL;
    }
    if (mz_zip_reader_is_file_a_directory(&z->za, i))
    {
        if (pErr) *pErr = "entry is a directory";
        return NULL;
    }
    if (mz_zip_reader_is_file_encrypted(&z->za, i))
    {
        if (pErr) *pErr = "encrypted entry (not supported)";
        return NULL;
    }
    if (!mz_zip_reader_is_file_supported(&z->za, i))
    {
        if (pErr) *pErr = "unsupported compression method";
        return NULL;
    }
    mz_zip_archive_file_stat st;
    memset(&st, 0, sizeof(st));
    if (!mz_zip_reader_file_stat(&z->za, i, &st))
    {
        if (pErr) *pErr = "cannot read entry metadata";
        return NULL;
    }
    if (st.m_uncomp_size > (mz_uint64)maxBytes)
    {
        if (pErr) *pErr = "entry larger than the view page limit";
        return NULL;
    }
    size_t need = (size_t)st.m_uncomp_size;
    // One allocation owned by 4More (delete[]). Avoid extract_to_heap + copy.
    BYTE* out = new (std::nothrow) BYTE[need ? need : 1];
    if (out == NULL)
    {
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    if (need == 0)
    {
        if (pOutSize) *pOutSize = 0;
        return out;
    }
    if (!mz_zip_reader_extract_to_mem(&z->za, i, out, need, 0))
    {
        if (pErr)
        {
            const char* s = mz_zip_get_error_string(mz_zip_get_last_error(&z->za));
            *pErr = (s != NULL) ? s : "decompression failed";
        }
        delete[] out;
        return NULL;
    }
    if (pOutSize) *pOutSize = need;
    return out;
}
