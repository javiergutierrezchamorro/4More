// 4MoreZip.cpp — miniz wrapper for 4More (static link, no DLL)
// Unicode paths: CreateFileW + custom mz_file_read_func (MINIZ_NO_STDIO).
// 9.02: ZipEntryStat (one parse per list row), file-position cache in the IO
// callback (skip the seek when miniz reads sequentially), ZipExtIsArchive owns
// the extension table (ExtIsZip only adds the Office/ODF/EPUB set).
// 9.04: one shared extension-table scan (ExtInTable); the legacy accessors
// (ZipEntryName / ZipEntryIsDir / ZipEntrySize) are thin wrappers over
// ZipEntryStat — one implementation of the central-directory parse, not four.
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
    LONGLONG llPos;                    // 9.02: cached file position (sequential reads skip the seek)
    /* path lives in the caller (g_szZipPath); not stored here */
};

static size_t ZipIoRead(void* opaque, mz_uint64 file_ofs, void* buf, size_t n)
{
    ZipArc* z = (ZipArc*)opaque;
    if (z == NULL || z->hFile == INVALID_HANDLE_VALUE || buf == NULL || n == 0)
        return 0;
    if (n > 0xFFFFFFFFu)
        n = 0xFFFFFFFFu;
    const LONGLONG ofs = (LONGLONG)file_ofs;
    if (z->llPos != ofs)               // miniz walks the archive: usually already there
    {
        LARGE_INTEGER li;
        li.QuadPart = ofs;
        if (!SetFilePointerEx(z->hFile, li, NULL, FILE_BEGIN))
            return 0;
        z->llPos = ofs;
    }
    DWORD got = 0;
    if (!ReadFile(z->hFile, buf, (DWORD)n, &got, NULL))
        return 0;
    z->llPos += got;                   // ReadFile advanced the position by the bytes read
    return (size_t)got;
}

// 9.02: the "real archive" table lives here (ZipExtIsArchive); the ZIP *open*
// path adds only the document containers that also browse (Office / ODF / EPUB).
// 9.04: one shared extension scan — ZipExtIsArchive and ExtIsZip repeated the
// same null-check / PathFindExtensionW / lstrcmpiW loop for two tables.
static const WCHAR* const kArchiveExts[] = {
    L".zip", L".zipx", L".jar", L".apk", L".wsz", L".cbz", L".nupkg", L".whl",
    NULL
};

static const WCHAR* const kDocExts[] = {
    L".docx", L".xlsx", L".pptx", L".odt", L".ods", L".odp", L".epub",
    NULL
};

static int ExtInTable(LPCWSTR psz, const WCHAR* const* kExts)
{
    if (psz == NULL || psz[0] == L'\0')
        return 0;
    const WCHAR* dot = PathFindExtensionW(psz);
    if (dot == NULL || *dot == 0)
        return 0;
    for (int i = 0; kExts[i]; i++)
        if (lstrcmpiW(dot, kExts[i]) == 0)
            return 1;
    return 0;
}

int ZipExtIsArchive(LPCWSTR psz)
{
    return ExtInTable(psz, kArchiveExts);
}

static int ExtIsZip(LPCWSTR psz)
{
    // The document containers are tested first: they are the rare case.
    return ExtInTable(psz, kDocExts) || ExtInTable(psz, kArchiveExts);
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
    z->za.m_pIO_opaque = z;            // 9.02: the wrapper (position cache), not the bare HANDLE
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
    // 9.04: one wrapper over ZipEntryStat instead of a second copy of the
    // file_stat / truncate code (each legacy accessor kept its own).
    if (buf == NULL || cchBuf == 0)
        return 0;
    buf[0] = 0;
    int isDir = 0;
    ULONGLONG cb = 0;
    ZipEntryStat(z, i, buf, cchBuf, &isDir, &cb);
    return (unsigned)lstrlenA(buf);
}

// 9.02: everything a list row needs, one central-directory parse.
void ZipEntryStat(ZipArc* z, unsigned i, char* buf, unsigned cchBuf, int* pIsDir, ULONGLONG* pSize)
{
    if (buf != NULL && cchBuf != 0)
        buf[0] = 0;
    if (pIsDir) *pIsDir = 0;
    if (pSize) *pSize = 0;
    if (z == NULL)
        return;
    mz_zip_archive_file_stat st;
    if (!mz_zip_reader_file_stat(&z->za, i, &st))
        return;
    if (buf != NULL && cchBuf != 0)
        lstrcpynA(buf, st.m_filename, (int)cchBuf);
    if (pIsDir) *pIsDir = st.m_is_directory ? 1 : 0;
    if (pSize) *pSize = (ULONGLONG)st.m_uncomp_size;
}

int ZipEntryIsDir(ZipArc* z, unsigned i)
{
    // 9.04: delegate to ZipEntryStat (one implementation of the parse).
    int isDir = 0;
    ZipEntryStat(z, i, NULL, 0, &isDir, NULL);
    return isDir;
}

ULONGLONG ZipEntrySize(ZipArc* z, unsigned i)
{
    ULONGLONG cb = 0;
    ZipEntryStat(z, i, NULL, 0, NULL, &cb);
    return cb;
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
    if (need > 0 && !mz_zip_reader_extract_to_mem(&z->za, i, out, need, 0))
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
