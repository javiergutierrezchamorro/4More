// 4MoreZip.cpp — archive browse helpers for 4More (miniz, no DLL)
// Unicode paths: CreateFileW + custom mz_file_read_func (MINIZ_NO_STDIO).
// 9.19: ZIP + TAR (512-byte headers) + gzip via tinfl. Same Zip* API so the
// viewer’s list / extract path is reused unchanged.
// 10.05: simplify archive ext tests; TAR isDir without strlen.
// 10.01: gzip inflate retries with trailer if needed; fast zero-block check.
#include "miniz_config.h"
#include "miniz.h"

#include "4MoreZip.h"
#include <shlwapi.h>

#include <stdlib.h>
#include <string.h>
#include <new>

enum { ZIP_KIND_ZIP = 0, ZIP_KIND_TAR = 1, ZIP_KIND_GZ = 2 };
enum { kArcMemMax = 256u * 1024u * 1024u };

struct TarEnt {
    char name[256];
    ULONGLONG size;
    ULONGLONG ofs;
    int isDir;
};

struct ZipArc {
    int kind;
    mz_zip_archive za;
    HANDLE hFile;
    LONGLONG llPos;
    BYTE* pMem;
    size_t cbMem;
    int memOwn;                 // 1 = mz_free / malloc, 2 = delete[]
    TarEnt* pEnt;
    unsigned nEnt;
};

static void MemFree(BYTE* p, int own)
{
    if (p == NULL) return;
    if (own == 1) mz_free(p);
    else if (own == 2) delete[] p;
}

static size_t ZipIoRead(void* opaque, mz_uint64 file_ofs, void* buf, size_t n)
{
    ZipArc* z = (ZipArc*)opaque;
    if (z == NULL || z->hFile == INVALID_HANDLE_VALUE || buf == NULL || n == 0)
        return 0;
    if (n > 0xFFFFFFFFu) n = 0xFFFFFFFFu;
    const LONGLONG ofs = (LONGLONG)file_ofs;
    if (z->llPos != ofs)
    {
        LARGE_INTEGER li;
        li.QuadPart = ofs;
        if (!SetFilePointerEx(z->hFile, li, NULL, FILE_BEGIN))
        {
            z->llPos = -1;
            return 0;
        }
        z->llPos = ofs;
    }
    DWORD got = 0;
    if (!ReadFile(z->hFile, buf, (DWORD)n, &got, NULL))
    {
        z->llPos = -1;
        return 0;
    }
    z->llPos += got;
    return (size_t)got;
}

static const WCHAR* const kArchiveExts[] = {
    L".zip", L".zipx", L".jar", L".apk", L".wsz", L".cbz", L".nupkg", L".whl",
    L".tar", L".tgz", L".gz", L".svgz",
    NULL
};
static const WCHAR* const kDocExts[] = {
    L".docx", L".xlsx", L".pptx", L".odt", L".ods", L".odp", L".epub",
    NULL
};

static int ExtInTable(LPCWSTR psz, const WCHAR* const* kExts)
{
    if (psz == NULL || psz[0] == L'\0') return 0;
    const WCHAR* dot = PathFindExtensionW(psz);
    if (dot == NULL || *dot == 0) return 0;
    for (int i = 0; kExts[i]; i++)
        if (lstrcmpiW(dot, kExts[i]) == 0) return 1;
    return 0;
}

static int ExtIsTarGz(LPCWSTR psz)
{
    if (psz == NULL || psz[0] == L'\0') return 0;
    size_t n = 0;
    while (psz[n]) n++;
    if (n < 7) return 0;
    return lstrcmpiW(psz + n - 7, L".tar.gz") == 0 ? 1 : 0;
}

static int ExtIsTar(LPCWSTR psz)
{
    const WCHAR* dot = PathFindExtensionW(psz);
    return (dot != NULL && lstrcmpiW(dot, L".tar") == 0) ? 1 : 0;
}

static int ExtIsGzFamily(LPCWSTR psz)
{
    // .tar.gz is covered: PathFindExtension returns ".gz".
    const WCHAR* dot = PathFindExtensionW(psz);
    if (dot == NULL) return 0;
    return (lstrcmpiW(dot, L".gz") == 0 || lstrcmpiW(dot, L".tgz") == 0 ||
            lstrcmpiW(dot, L".svgz") == 0) ? 1 : 0;
}

int ZipExtIsArchive(LPCWSTR psz)
{
    // .tar.gz → extension ".gz", which is in kArchiveExts. ExtIsTarGz is only
    // needed in ZipOpen to choose inflate→TAR vs inflate→single-file.
    return ExtInTable(psz, kArchiveExts);
}

int ZipExtIsOpenable(LPCWSTR psz)
{
    return ExtInTable(psz, kDocExts) || ExtInTable(psz, kArchiveExts);
}

int ZipLooksLikeZip(LPCWSTR pszPath)
{
    if (pszPath == NULL || pszPath[0] == L'\0') return 0;
    // Extension first (no I/O). ZipExtIsOpenable covers .gz/.tgz/.svgz/.tar
    // and Office/ODF containers; magic probe only when the name is unknown.
    if (ZipExtIsOpenable(pszPath)) return 1;
    HANDLE h = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    BYTE b[4] = {};
    DWORD rd = 0;
    BOOL ok = ReadFile(h, b, 4, &rd, NULL);
    CloseHandle(h);
    if (!ok || rd < 2) return 0;
    if (rd >= 4 && b[0] == 0x50 && b[1] == 0x4B &&
        ((b[2] == 0x03 && b[3] == 0x04) || (b[2] == 0x05 && b[3] == 0x06) ||
         (b[2] == 0x07 && b[3] == 0x08)))
        return 1;
    if (b[0] == 0x1F && b[1] == 0x8B) return 1;
    return 0;
}

static int AsciiEndsWithI(const char* s, const char* suf)
{
    size_t ns = 0, nf = 0;
    while (s[ns]) ns++;
    while (suf[nf]) nf++;
    if (nf > ns) return 0;
    const char* a = s + ns - nf;
    for (size_t i = 0; i < nf; i++)
    {
        char ca = a[i], cb = suf[i];
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return 0;
    }
    return 1;
}

/* ---------- gzip ---------- */

static int GzSkipHeader(const BYTE* p, size_t n, size_t* pBody)
{
    if (pBody) *pBody = 0;
    if (n < 10 || p[0] != 0x1F || p[1] != 0x8B || p[2] != 8) return 0;
    const BYTE flg = p[3];
    size_t i = 10;
    if (flg & 4)
    {
        if (i + 2 > n) return 0;
        i += 2 + ((size_t)p[i] | ((size_t)p[i + 1] << 8));
    }
    if (flg & 8) { while (i < n && p[i]) i++; if (i >= n) return 0; i++; }
    if (flg & 16) { while (i < n && p[i]) i++; if (i >= n) return 0; i++; }
    if (flg & 2) { if (i + 2 > n) return 0; i += 2; }
    if (i >= n) return 0;
    if (pBody) *pBody = i;
    return 1;
}

static BYTE* GzInflate(const BYTE* src, size_t srcLen, size_t* pOutLen, const char** pErr)
{
    if (pOutLen) *pOutLen = 0;
    size_t body = 0;
    if (!GzSkipHeader(src, srcLen, &body))
    {
        if (pErr) *pErr = "not a gzip stream";
        return NULL;
    }
    // Prefer body without the 8-byte CRC32+ISIZE trailer; if that fails
    // (truncated gzip / exotic stream), retry with the full remainder.
    size_t deflateLen = srcLen - body;
    const size_t deflateLenFull = deflateLen;
    if (deflateLen > 8) deflateLen -= 8;

    size_t outLen = 0;
    void* out = tinfl_decompress_mem_to_heap(src + body, deflateLen, &outLen,
        TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    if ((out == NULL || outLen == 0) && deflateLenFull != deflateLen)
    {
        if (out) { mz_free(out); out = NULL; }
        outLen = 0;
        out = tinfl_decompress_mem_to_heap(src + body, deflateLenFull, &outLen,
            TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    }
    if (out == NULL || outLen == 0)
    {
        if (pErr) *pErr = "gzip inflate failed";
        if (out) mz_free(out);
        return NULL;
    }
    // Cap logical size at kArcMemMax. tinfl allocates via malloc (same as
    // MZ_MALLOC), so realloc can shrink in place — no second peak allocation
    // and no full-buffer memcpy of the clipped region.
    if (outLen > kArcMemMax)
    {
        void* shrunk = realloc(out, kArcMemMax);
        if (shrunk != NULL)
            out = shrunk;
        // If realloc fails, keep the large block but still report the cap:
        // callers never read past outLen.
        outLen = kArcMemMax;
    }
    if (pOutLen) *pOutLen = outLen;
    return (BYTE*)out;
}

/* ---------- TAR ---------- */

static ULONGLONG TarParseOctal(const char* p, int n)
{
    ULONGLONG v = 0;
    int i = 0;
    while (i < n && p[i] == ' ') i++;          // leading pad spaces
    for (; i < n; i++)
    {
        const char c = p[i];
        if (c == 0 || c == ' ') break;
        if (c < '0' || c > '7') break;
        v = (v << 3) + (ULONGLONG)(c - '0');
    }
    return v;
}

static int TarIsZeroBlock(const BYTE* h)
{
    // Fast reject without assuming 8-byte alignment (ARM-safe).
    for (int i = 0; i < 512; i += 8)
    {
        unsigned long long v;
        memcpy(&v, h + i, 8);
        if (v != 0) return 0;
    }
    return 1;
}

static int MemLooksLikeTar(const BYTE* p, size_t n)
{
    if (n < 512 || TarIsZeroBlock(p)) return 0;
    if (n >= 262 && memcmp(p + 257, "ustar", 5) == 0) return 1;
    int printable = 0;
    for (int i = 0; i < 100; i++)
    {
        const BYTE c = p[i];
        if (c == 0) break;
        if (c < 32 || c >= 127) return 0;
        printable++;
    }
    for (int i = 124; i < 135; i++)
    {
        const BYTE c = p[i];
        if (c == 0 || c == ' ') continue;
        if (c < '0' || c > '7') return 0;
    }
    return printable > 0;
}

// Single-pass parse: grow the entry table as headers are found.
static int TarParse(ZipArc* z, const char** pErr)
{
    if (z->pMem == NULL || z->cbMem < 512)
    {
        if (pErr) *pErr = "empty or truncated tar";
        return 0;
    }
    TarEnt* ent = NULL;
    unsigned n = 0, cap = 0;
    size_t off = 0;
    while (off + 512 <= z->cbMem)
    {
        const BYTE* h = z->pMem + off;
        if (TarIsZeroBlock(h)) break;
        if (n >= 200000u) break;
        if (n == cap)
        {
            const unsigned ncap = (cap == 0) ? 64u : cap * 2u;
            TarEnt* neu = (TarEnt*)realloc(ent, (size_t)ncap * sizeof(TarEnt));
            if (neu == NULL)
            {
                free(ent);
                if (pErr) *pErr = "out of memory";
                return 0;
            }
            ent = neu;
            cap = ncap;
        }
        TarEnt* e = &ent[n];
        memset(e, 0, sizeof(*e));

        char name[256];
        memcpy(name, h, 100);
        name[100] = 0;
        if (off + 500 <= z->cbMem && memcmp(h + 257, "ustar", 5) == 0)
        {
            char prefix[156];
            memcpy(prefix, h + 345, 155);
            prefix[155] = 0;
            if (prefix[0] != 0)
            {
                const size_t lp = strlen(prefix), ln = strlen(name);
                if (lp + 1 + ln < sizeof(name))
                {
                    memmove(name + lp + 1, name, ln + 1);
                    memcpy(name, prefix, lp);
                    name[lp] = '/';
                }
            }
        }
        memcpy(e->name, name, sizeof(e->name));
        e->name[sizeof(e->name) - 1] = 0;
        e->size = TarParseOctal((const char*)h + 124, 12);
        {
            const char tf = (char)h[156];
            int isDir = (tf == '5');
            if (!isDir)
            {
                // trailing '/' without a full strlen
                const char* s = e->name;
                if (s[0])
                {
                    while (s[1]) s++;
                    if (*s == '/') isDir = 1;
                }
            }
            e->isDir = isDir;
        }
        e->ofs = (ULONGLONG)off + 512;

        off += 512;
        const ULONGLONG blocks = (e->size + 511ull) / 512ull;
        if (off + blocks * 512ull > z->cbMem)
        {
            if (e->ofs < z->cbMem)
                e->size = (ULONGLONG)z->cbMem - e->ofs;
            else
                e->size = 0;
            n++;
            break;
        }
        off += (size_t)(blocks * 512ull);
        n++;
    }
    if (n == 0)
    {
        free(ent);
        if (pErr) *pErr = "no tar entries";
        return 0;
    }
    z->pEnt = ent;
    z->nEnt = n;
    z->kind = ZIP_KIND_TAR;
    return 1;
}

static BYTE* ReadWholeFile(HANDLE h, size_t* pLen, size_t maxBytes, const char** pErr)
{
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0)
    {
        if (pErr) *pErr = "empty or unreadable file";
        return NULL;
    }
    if ((ULONGLONG)sz.QuadPart > (ULONGLONG)maxBytes)
    {
        if (pErr) *pErr = "file too large for in-memory archive";
        return NULL;
    }
    const size_t n = (size_t)sz.QuadPart;
    BYTE* buf = new (std::nothrow) BYTE[n ? n : 1];
    if (buf == NULL)
    {
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    LARGE_INTEGER zero; zero.QuadPart = 0;
    SetFilePointerEx(h, zero, NULL, FILE_BEGIN);
    size_t got = 0;
    while (got < n)
    {
        DWORD chunk = 0;
        const DWORD want = (DWORD)((n - got > 0x100000u) ? 0x100000u : (n - got));
        if (!ReadFile(h, buf + got, want, &chunk, NULL) || chunk == 0)
        {
            delete[] buf;
            if (pErr) *pErr = "read failed";
            return NULL;
        }
        got += chunk;
    }
    if (pLen) *pLen = n;
    return buf;
}


static ZipArc* ZipOpenZipMem(BYTE* mem, size_t cb, int memOwn, const char** pErr)
{
    if (mem == NULL || cb < 4)
    {
        if (pErr) *pErr = "empty buffer";
        MemFree(mem, memOwn);
        return NULL;
    }
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        if (pErr) *pErr = "out of memory";
        MemFree(mem, memOwn);
        return NULL;
    }
    z->kind = ZIP_KIND_ZIP;
    z->hFile = INVALID_HANDLE_VALUE;
    z->llPos = -1;
    z->pMem = mem;
    z->cbMem = cb;
    z->memOwn = memOwn;
    mz_zip_zero_struct(&z->za);
    if (!mz_zip_reader_init_mem(&z->za, mem, cb, MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
    {
        if (pErr)
        {
            const char* s = mz_zip_get_error_string(mz_zip_get_last_error(&z->za));
            *pErr = (s != NULL) ? s : "not a valid ZIP archive";
        }
        z->pMem = NULL;
        free(z);
        MemFree(mem, memOwn);   // we own the buffer on this path
        return NULL;
    }
    return z;
}

static ZipArc* ZipOpenTarMem(BYTE* mem, size_t cb, int memOwn, const char** pErr)
{
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        MemFree(mem, memOwn);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    z->kind = ZIP_KIND_TAR;
    z->hFile = INVALID_HANDLE_VALUE;
    z->llPos = -1;
    z->pMem = mem;
    z->cbMem = cb;
    z->memOwn = memOwn;
    if (!TarParse(z, pErr))
    {
        z->pMem = NULL;
        free(z);
        MemFree(mem, memOwn);
        return NULL;
    }
    return z;
}

static ZipArc* ZipOpenGzSingle(BYTE* mem, size_t cb, int memOwn, LPCWSTR pszPath, const char** pErr)
{
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        MemFree(mem, memOwn);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    z->kind = ZIP_KIND_GZ;
    z->hFile = INVALID_HANDLE_VALUE;
    z->llPos = -1;
    z->pMem = mem;
    z->cbMem = cb;
    z->memOwn = memOwn;
    TarEnt* e = (TarEnt*)calloc(1, sizeof(TarEnt));
    if (e == NULL)
    {
        MemFree(mem, memOwn);
        free(z);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    char nm[256] = "content";
    if (pszPath != NULL)
    {
        const WCHAR* leaf = PathFindFileNameW(pszPath);
        if (leaf != NULL && leaf[0] != L'\0')
        {
            char tmp[256];
            tmp[0] = 0;
            if (WideCharToMultiByte(CP_UTF8, 0, leaf, -1, tmp, (int)sizeof(tmp), NULL, NULL) > 0)
            {
                tmp[sizeof(tmp) - 1] = 0;
                if (AsciiEndsWithI(tmp, ".svgz")) tmp[strlen(tmp) - 5] = 0;
                else if (AsciiEndsWithI(tmp, ".tgz")) tmp[strlen(tmp) - 4] = 0;
                else if (AsciiEndsWithI(tmp, ".gz")) tmp[strlen(tmp) - 3] = 0;
                if (tmp[0]) { memcpy(nm, tmp, sizeof(nm)); nm[sizeof(nm) - 1] = 0; }
            }
        }
    }
    memcpy(e->name, nm, sizeof(e->name));
    e->size = (ULONGLONG)cb;
    e->ofs = 0;
    e->isDir = 0;
    z->pEnt = e;
    z->nEnt = 1;
    return z;
}

ZipArc* ZipOpen(LPCWSTR pszPath, const char** pErr)
{
    if (pErr) *pErr = NULL;
    if (pszPath == NULL || pszPath[0] == L'\0')
    {
        if (pErr) *pErr = "empty path";
        return NULL;
    }

    const WCHAR* ext = PathFindExtensionW(pszPath);
    const int bTarGz = ExtIsTarGz(pszPath) ||
        (ext != NULL && lstrcmpiW(ext, L".tgz") == 0);
    const int bGz = ExtIsGzFamily(pszPath);
    const int bTar = ExtIsTar(pszPath);

    HANDLE hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        if (pErr) *pErr = "cannot open file";
        return NULL;
    }

    BYTE head[8] = {};
    DWORD rd = 0;
    ReadFile(hFile, head, 8, &rd, NULL);
    LARGE_INTEGER zero; zero.QuadPart = 0;
    SetFilePointerEx(hFile, zero, NULL, FILE_BEGIN);

    const int magicGz = (rd >= 2 && head[0] == 0x1F && head[1] == 0x8B);
    const int magicZip = (rd >= 4 && head[0] == 0x50 && head[1] == 0x4B);

    if (bTarGz || bGz || magicGz)
    {
        size_t rawLen = 0;
        BYTE* raw = ReadWholeFile(hFile, &rawLen, kArcMemMax, pErr);
        CloseHandle(hFile);
        if (raw == NULL) return NULL;
        size_t outLen = 0;
        const char* gerr = NULL;
        BYTE* inflated = GzInflate(raw, rawLen, &outLen, &gerr);
        delete[] raw;
        if (inflated == NULL)
        {
            if (pErr) *pErr = gerr ? gerr : "gzip inflate failed";
            return NULL;
        }
        if (bTarGz || MemLooksLikeTar(inflated, outLen))
            return ZipOpenTarMem(inflated, outLen, 1, pErr);
        // 10.11: gzip payload may itself be a ZIP (file.zip.gz).
        if (outLen >= 4 && inflated[0] == 0x50 && inflated[1] == 0x4B)
            return ZipOpenZipMem(inflated, outLen, 1, pErr);
        return ZipOpenGzSingle(inflated, outLen, 1, pszPath, pErr);
    }

    if (bTar)
    {
        size_t len = 0;
        BYTE* mem = ReadWholeFile(hFile, &len, kArcMemMax, pErr);
        CloseHandle(hFile);
        if (mem == NULL) return NULL;
        return ZipOpenTarMem(mem, len, 2, pErr);
    }

    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        CloseHandle(hFile);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    z->kind = ZIP_KIND_ZIP;
    z->hFile = hFile;
    z->llPos = -1;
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
    z->za.m_pIO_opaque = z;
    if (!mz_zip_reader_init(&z->za, (mz_uint64)sz.QuadPart, MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
    {
        if (!magicZip)
        {
            size_t len = 0;
            BYTE* mem = ReadWholeFile(z->hFile, &len, kArcMemMax, NULL);
            CloseHandle(z->hFile);
            free(z);
            if (mem != NULL && MemLooksLikeTar(mem, len))
                return ZipOpenTarMem(mem, len, 2, pErr);
            delete[] mem;
            if (pErr) *pErr = "not a valid ZIP archive";
            return NULL;
        }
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


ZipArc* ZipOpenMem(BYTE* data, size_t len, int own, const char** pErr)
{
    if (pErr) *pErr = NULL;
    if (data == NULL || len == 0)
    {
        if (pErr) *pErr = "empty buffer";
        MemFree(data, own);
        return NULL;
    }
    if (len >= 2 && data[0] == 0x1F && data[1] == 0x8B)
    {
        size_t outLen = 0;
        const char* gerr = NULL;
        BYTE* inflated = GzInflate(data, len, &outLen, &gerr);
        MemFree(data, own);
        if (inflated == NULL)
        {
            if (pErr) *pErr = gerr ? gerr : "gzip inflate failed";
            return NULL;
        }
        if (MemLooksLikeTar(inflated, outLen))
            return ZipOpenTarMem(inflated, outLen, 1, pErr);
        if (outLen >= 4 && inflated[0] == 0x50 && inflated[1] == 0x4B)
            return ZipOpenZipMem(inflated, outLen, 1, pErr);
        // plain gzip text → single synthetic entry
        return ZipOpenGzSingle(inflated, outLen, 1, L"content", pErr);
    }
    if (len >= 4 && data[0] == 0x50 && data[1] == 0x4B)
        return ZipOpenZipMem(data, len, own, pErr);
    if (MemLooksLikeTar(data, len))
        return ZipOpenTarMem(data, len, own, pErr);
    if (pErr) *pErr = "not a recognised archive";
    MemFree(data, own);
    return NULL;
}

void ZipClose(ZipArc* z)
{
    if (z == NULL) return;
    if (z->kind == ZIP_KIND_ZIP)
        mz_zip_reader_end(&z->za);
    if (z->hFile != NULL && z->hFile != INVALID_HANDLE_VALUE)
        CloseHandle(z->hFile);
    MemFree(z->pMem, z->memOwn);
    free(z->pEnt);
    free(z);
}

unsigned ZipCount(ZipArc* z)
{
    if (z == NULL) return 0;
    if (z->kind == ZIP_KIND_ZIP) return mz_zip_reader_get_num_files(&z->za);
    return z->nEnt;
}

static void ZipCopyName(char* buf, unsigned cchBuf, const char* src)
{
    if (buf == NULL || cchBuf == 0) return;
    buf[0] = 0;
    if (src == NULL) return;
    size_t n = strlen(src);
    if (n > (size_t)cchBuf - 1)
    {
        // Truncate on a UTF-8 character boundary: back up over any
        // continuation bytes (10xxxxxx), then drop the lead byte of the
        // incomplete multi-byte sequence so the buffer is always valid UTF-8.
        n = (size_t)cchBuf - 1;
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) n--;
        if (n > 0 && ((unsigned char)src[n] & 0xC0) == 0xC0) n--;
    }
    memcpy(buf, src, n);
    buf[n] = 0;
}

void ZipEntryStat(ZipArc* z, unsigned i, char* buf, unsigned cchBuf, int* pIsDir, ULONGLONG* pSize, FILETIME* pFt)
{
    if (buf != NULL && cchBuf != 0) buf[0] = 0;
    if (pIsDir) *pIsDir = 0;
    if (pSize) *pSize = 0;
    if (pFt) { pFt->dwLowDateTime = 0; pFt->dwHighDateTime = 0; }
    if (z == NULL) return;
    if (z->kind == ZIP_KIND_ZIP)
    {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z->za, i, &st)) return;
        if (buf != NULL && cchBuf != 0) ZipCopyName(buf, cchBuf, st.m_filename);
        if (pIsDir) *pIsDir = st.m_is_directory ? 1 : 0;
        if (pSize) *pSize = (ULONGLONG)st.m_uncomp_size;
#ifndef MINIZ_NO_TIME
        // 4More ships with MINIZ_NO_TIME (miniz_config.h): m_time is not present.
        // When time is enabled, convert seconds-since-1970 UTC to FILETIME.
        if (pFt && st.m_time)
        {
            const ULONGLONG t = (ULONGLONG)st.m_time;
            const ULONGLONG ll = t * 10000000ULL + 116444736000000000ULL;
            pFt->dwLowDateTime = (DWORD)ll;
            pFt->dwHighDateTime = (DWORD)(ll >> 32);
        }
#endif
        return;
    }
    if (i >= z->nEnt || z->pEnt == NULL) return;
    const TarEnt* e = &z->pEnt[i];
    if (buf != NULL && cchBuf != 0) ZipCopyName(buf, cchBuf, e->name);
    if (pIsDir) *pIsDir = e->isDir;
    if (pSize) *pSize = e->size;
}

int ZipEntryIsDir(ZipArc* z, unsigned i)
{
    if (z == NULL) return 0;
    if (z->kind == ZIP_KIND_ZIP)
        return mz_zip_reader_is_file_a_directory(&z->za, i) ? 1 : 0;
    if (i >= z->nEnt || z->pEnt == NULL) return 0;
    return z->pEnt[i].isDir ? 1 : 0;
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
    if (z->kind == ZIP_KIND_ZIP)
    {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z->za, i, &st))
        {
            if (pErr) *pErr = "cannot read entry metadata";
            return NULL;
        }
        if (st.m_is_directory) { if (pErr) *pErr = "entry is a directory"; return NULL; }
        if (st.m_is_encrypted) { if (pErr) *pErr = "encrypted entry (not supported)"; return NULL; }
        if (!st.m_is_supported) { if (pErr) *pErr = "unsupported compression method"; return NULL; }
        const bool bTrunc = (st.m_uncomp_size > (mz_uint64)maxBytes);
        size_t need = bTrunc ? maxBytes : (size_t)st.m_uncomp_size;
        BYTE* out = new (std::nothrow) BYTE[need ? need : 1];
        if (out == NULL) { if (pErr) *pErr = "out of memory"; return NULL; }
        if (bTrunc)
        {
            // Cap at maxBytes. Accept any got > 0: the central-directory
            // uncompressed size can be wrong/overstated, and requiring
            // got == need used to fail a successful partial fill.
            size_t got = 0;
            mz_zip_reader_extract_iter_state* it = mz_zip_reader_extract_iter_new(&z->za, i, 0);
            if (it != NULL)
            {
                got = mz_zip_reader_extract_iter_read(it, out, need);
                mz_zip_reader_extract_iter_free(it);
            }
            if (got == 0)
            {
                if (pErr) *pErr = "decompression failed";
                delete[] out;
                return NULL;
            }
            if (pOutSize) *pOutSize = got;
            return out;
        }
        else if (need > 0 && !mz_zip_reader_extract_to_mem(&z->za, i, out, need, 0))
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

    if (i >= z->nEnt || z->pEnt == NULL || z->pMem == NULL)
    {
        if (pErr) *pErr = "cannot read entry metadata";
        return NULL;
    }
    const TarEnt* e = &z->pEnt[i];
    if (e->isDir) { if (pErr) *pErr = "entry is a directory"; return NULL; }
    // Compare in ULONGLONG first: casting a >4GB size to size_t on x86
    // truncates and could under-request the buffer.
    size_t need = (e->size > (ULONGLONG)maxBytes) ? maxBytes : (size_t)e->size;
    if (e->ofs >= (ULONGLONG)z->cbMem) { if (pErr) *pErr = "entry data missing"; return NULL; }
    const size_t avail = z->cbMem - (size_t)e->ofs;
    if (need > avail) need = avail;
    BYTE* out = new (std::nothrow) BYTE[need ? need : 1];
    if (out == NULL) { if (pErr) *pErr = "out of memory"; return NULL; }
    if (need > 0) memcpy(out, z->pMem + (size_t)e->ofs, need);
    if (pOutSize) *pOutSize = need;
    return out;
}
