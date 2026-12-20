// 4MoreZip.cpp — archive browse helpers for 4More (miniz, no DLL)
// Unicode paths: CreateFileW + custom mz_file_read_func (MINIZ_NO_STDIO).
// ZIP + TAR (512-byte headers, GNU long names / pax "path", GNU base-256 sizes) + gzip
// (.gz / .tgz / .svgz, inflated through tinfl under a hard 256 MB cap) behind one Zip* API,
// so the viewer's list / extract path is shared. Version-by-version history: README.md.
#include "miniz_config.h"
#include "miniz.h"

#include "4MoreZip.h"
#include <shlwapi.h>

#include <stdlib.h>
#include <string.h>
#include <new>

// miniz_build.c: raw DOS time/date of one central-directory entry (no mktime, no time_t).
extern "C" int mz4_zip_dos_time(mz_zip_archive* pZip, mz_uint file_index, mz_uint* pTime, mz_uint* pDate);

enum { kArcMemMax = 256u * 1024u * 1024u };

struct TarEnt {
    char name[256];
    ULONGLONG size;
    ULONGLONG ofs;
    int isDir;
};

struct ZipArc {
    bool bZip;                  // true: za is live (file or memory ZIP); false: TAR / single gzip member (pEnt)
    mz_zip_archive za;
    HANDLE hFile;               // NULL = none (CreateFileW never returns NULL)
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
    // The offset travels in OVERLAPPED: one syscall per read (the handle is synchronous).
    OVERLAPPED ov = {};
    ov.Offset = (DWORD)file_ofs;
    ov.OffsetHigh = (DWORD)(file_ofs >> 32);
    DWORD got = 0;
    if (!ReadFile(((ZipArc*)opaque)->hFile, buf, (DWORD)n, &got, &ov))
        return 0;
    return (size_t)got;
}

static const WCHAR* const kArchiveExts[] = {
    L".zip", L".zipx", L".jar", L".apk", L".wsz", L".cbz", L".nupkg", L".whl",
    L".tar", L".tgz", L".gz", L".svgz",
    NULL
};
static const WCHAR* const kDocExts[] = {
    L".docx", L".docm", L".dotx", L".dotm", L".xlsx", L".xlsm", L".xltx", L".xltm",
    L".pptx", L".pptm", L".potx", L".potm", L".ppsx", L".odt", L".ods", L".odp", L".ott", L".ots", L".epub",
    NULL
};

static int ExtInTable(LPCWSTR psz, const WCHAR* const* kExts)
{
    if (psz == NULL) return 0;
    const WCHAR* dot = PathFindExtensionW(psz);     // never NULL: the terminator when there is no extension
    if (*dot == 0) return 0;
    for (int i = 0; kExts[i]; i++)
        if (lstrcmpiW(dot, kExts[i]) == 0) return 1;
    return 0;
}

// dot = PathFindExtensionW result. .tar.gz is covered: its extension is ".gz".
static int ExtIsGz(const WCHAR* dot)
{
    return lstrcmpiW(dot, L".gz") == 0 || lstrcmpiW(dot, L".tgz") == 0 || lstrcmpiW(dot, L".svgz") == 0;
}

int ZipExtIsArchive(LPCWSTR psz)
{
    return ExtInTable(psz, kArchiveExts);
}

int ZipExtIsOpenable(LPCWSTR psz)
{
    return ExtInTable(psz, kDocExts) || ExtInTable(psz, kArchiveExts);
}

// 13.43: ONE spelling of the 4-byte "PK..." signature (empty / spanned /
// multipart member variants) — ZipLooksLikeZip, the gzip payload probe and
// ZipOpenMem share it. 18.17: defined BEFORE its first caller — the 18.16
// definition sat below ZipLooksLikeZip, and a forward declaration next to the
// definition still leaves the call site C3861 (3 platforms = 3 errors).
static int MemIsZip(const BYTE* p, size_t cb)
{
    return cb >= 4 && p[0] == 0x50 && p[1] == 0x4B &&
        ((p[2] == 0x03 && p[3] == 0x04) || (p[2] == 0x05 && p[3] == 0x06) ||
         (p[2] == 0x07 && p[3] == 0x08));
}

int ZipLooksLikeZip(LPCWSTR pszPath)
{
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
    // 18.16 (unify): the PK signature test is MemIsZip's — one spelling, as
    // 13.43 already did for the two memory-side probes (the gzip payload and
    // ZipOpenMem). MemIsZip re-checks rd >= 4 itself.
    if (MemIsZip(b, rd))
        return 1;
    return b[0] == 0x1F && b[1] == 0x8B;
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
    // Bounded inflate. tinfl_decompress_mem_to_heap has no output cap: a few KB of
    // "gzip bomb" made it allocate gigabytes before any later clip could apply. Here the
    // buffer doubles up to kArcMemMax and the stream is simply cut there. The 8-byte
    // CRC32+ISIZE trailer is left unread: tinfl stops at the final deflate block.
    size_t cap = srcLen - body;
    cap = (cap < (size_t)kArcMemMax / 8u) ? cap * 8u : (size_t)kArcMemMax;
    if (cap < 65536u) cap = 65536u;
    if (cap > (size_t)kArcMemMax / 4u) cap = (size_t)kArcMemMax / 4u;   // 13.41: a .gz of >=32 MB reserved 256 MB up front (a ~1:1-compressed payload could then fail to open on 32-bit); the doubling loop grows to kArcMemMax anyway
    BYTE* out = (BYTE*)malloc(cap);
    if (out == NULL)
    {
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    tinfl_decompressor dec;
    tinfl_init(&dec);
    size_t inPos = body, outPos = 0;
    tinfl_status st;
    bool bOom = false;
    for (;;)
    {
        size_t inN = srcLen - inPos, outN = cap - outPos;
        st = tinfl_decompress(&dec, src + inPos, &inN, out, out + outPos, &outN, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
        inPos += inN;
        outPos += outN;
        if (st != TINFL_STATUS_HAS_MORE_OUTPUT || cap >= (size_t)kArcMemMax)
            break;
        const size_t ncap = (cap > (size_t)kArcMemMax / 2u) ? (size_t)kArcMemMax : cap * 2u;
        BYTE* neu = (BYTE*)realloc(out, ncap);
        if (neu == NULL)
        {
            bOom = true;
            break;
        }
        out = neu;
        cap = ncap;
    }
    // DONE = whole stream; HAS_MORE_OUTPUT at the cap = stream cut at kArcMemMax (callers
    // compare sizes and never read past outLen).
    // 12.12: outPos == 0 is a VALID result (a gzip of an empty payload); it
    // used to reject such archives as "gzip inflate failed".
    if (bOom || (st != TINFL_STATUS_DONE && st != TINFL_STATUS_HAS_MORE_OUTPUT))
    {
        if (pErr) *pErr = bOom ? "out of memory" : "gzip inflate failed";
        free(out);
        return NULL;
    }
    // Shrink. realloc(p, 0) is allowed to free p and return NULL — that left
    // a dangling pointer for empty gzips (12.13). For empty, replace the
    // large working buffer with a 1-byte allocation so we do not hold 64 KB+.
    if (outPos == 0)
    {
        free(out);
        out = (BYTE*)malloc(1);
        if (out == NULL)
        {
            if (pErr) *pErr = "out of memory";
            return NULL;
        }
    }
    else if (cap - outPos > (cap >> 3))
    {
        BYTE* shrunk = (BYTE*)realloc(out, outPos);
        if (shrunk != NULL)
            out = shrunk;
    }
    if (pOutLen) *pOutLen = outPos;
    return out;
}

/* ---------- TAR ---------- */

static ULONGLONG TarParseOctal(const char* p, int n)
{
    ULONGLONG v = 0;
    int i = 0;
    while (i < n && p[i] == ' ') i++;          // leading pad spaces
    // GNU base-256 size (bit 0x80 on the first byte, big-endian) — sizes > 8 GiB.
    // The field is binary: zero bytes are digits, not terminators. Saturated so the
    // caller's block arithmetic cannot wrap.
    if (n > 0 && (p[0] & 0x80) != 0)
    {
        v = (ULONGLONG)(p[0] & 0x7F);
        for (int j = 1; j < n; j++)
        {
            if (v >> 54) return 1ull << 62;
            v = (v << 8) | (ULONGLONG)(unsigned char)p[j];
        }
        return v;
    }
    for (; i < n && p[i] >= '0' && p[i] <= '7'; i++)   // NUL / space / junk ends the field
        v = (v << 3) + (ULONGLONG)(p[i] - '0');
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
    if (memcmp(p + 257, "ustar", 5) == 0) return 1;
    for (int i = 0; i < 100; i++)
    {
        const BYTE c = p[i];
        if (c == 0) break;
        if (c < 32 || c >= 127) return 0;
    }
    for (int i = 124; i < 135; i++)
    {
        const BYTE c = p[i];
        if (c == 0 || c == ' ') continue;
        if (c < '0' || c > '7') return 0;
    }
    return p[0] != 0;       // a name that starts with NUL is not a header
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
    char longName[256];                 // GNU ././@LongLink / pax "path=": names the NEXT header
    bool bLong = false;
    while (off + 512 <= z->cbMem)
    {
        const BYTE* h = z->pMem + off;
        if (TarIsZeroBlock(h)) break;
        const char tf = (char)h[156];
        const ULONGLONG qwSize = TarParseOctal((const char*)h + 124, 12);
        const ULONGLONG blocks = (qwSize + 511ull) / 512ull;
        const size_t dOff = off + 512;
        const size_t avail = z->cbMem - dOff;
        if (tf == 'L' || tf == 'x' || tf == 'g' || tf == 'K')
        {
            // Metadata headers are not files. Their data names the next entry.
            const char* d = (const char*)z->pMem + dOff;
            const size_t dl = (qwSize < (ULONGLONG)avail) ? (size_t)qwSize : avail;
            if (tf == 'L')
            {
                size_t k = 0;
                while (k < dl && k < sizeof(longName) - 1 && d[k]) k++;
                memcpy(longName, d, k);
                longName[k] = 0;
                bLong = (k > 0);
            }
            else if (tf == 'x')
            {
                for (size_t q = 0; q < dl; )
                {
                    size_t rl = 0, k = q;
                    while (k < dl && k - q < 10 && d[k] >= '0' && d[k] <= '9') rl = rl * 10 + (size_t)(d[k++] - '0');
                    if (k >= dl || d[k] != ' ' || rl <= k - q + 1 || rl > dl - q) break;
                    const size_t v = k + 1, ve = q + rl - 1;    // value text = d[v .. ve) ("len key=value\n")
                    if (ve - v > 5 && memcmp(d + v, "path=", 5) == 0)
                    {
                        size_t m = ve - v - 5;
                        if (m > sizeof(longName) - 1) m = sizeof(longName) - 1;
                        memcpy(longName, d + v + 5, m);
                        longName[m] = 0;
                        bLong = true;
                    }
                    q += rl;
                }
            }
            if (blocks * 512ull > (ULONGLONG)avail) break;
            off = dOff + (size_t)(blocks * 512ull);
            continue;
        }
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
        if (bLong)
        {
            memcpy(e->name, longName, strlen(longName) + 1);
            bLong = false;
        }
        else
        {
            memcpy(e->name, h, 100);                // e->name[100..] stays 0 (memset above)
            // POSIX ustar only ("ustar\0"): in the old GNU format ("ustar  ") offset 345 holds atime.
            if (memcmp(h + 257, "ustar", 6) == 0 && h[345] != 0)
            {
                char prefix[156];
                memcpy(prefix, h + 345, 155);
                prefix[155] = 0;
                const size_t lp = strlen(prefix), ln = strlen(e->name);
                if (lp + 1 + ln < sizeof(e->name))
                {
                    memmove(e->name + lp + 1, e->name, ln + 1);
                    memcpy(e->name, prefix, lp);
                    e->name[lp] = '/';
                }
            }
        }
        e->size = qwSize;
        {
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
        e->ofs = (ULONGLONG)dOff;
        n++;
        if (blocks * 512ull > (ULONGLONG)avail)
        {
            // truncated archive: the last entry keeps what is there
            // 13.41: min(declared, avail) — the plain avail overshot by up to
            // 510 padding bytes when the cut fell inside the entry's padding
            // (the list and the extract read the padding as data).
            e->size = (qwSize < (ULONGLONG)avail) ? qwSize : (ULONGLONG)avail;
            break;
        }
        off = dOff + (size_t)(blocks * 512ull);
    }
    if (n == 0)
    {
        free(ent);
        if (pErr) *pErr = "no tar entries";
        return 0;
    }
    z->pEnt = ent;
    z->nEnt = n;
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
    BYTE* buf = new (std::nothrow) BYTE[n];   // 18.33: n > 0 — the size check above refused an empty file
    if (buf == NULL)
    {
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    LARGE_INTEGER zero; zero.QuadPart = 0;
    // 13.55: the seek is now checked. Callers (ZipOpen's gz/tar branch, the
    // TAR probe) have already read an 8-byte header from this handle; a
    // failed rewind used to feed the loop bytes SHIFTED by those 8 — a wrong
    // buffer that parsed as a (corrupt) archive instead of failing.
    if (!SetFilePointerEx(h, zero, NULL, FILE_BEGIN))
    {
        delete[] buf;
        if (pErr) *pErr = "read failed";
        return NULL;
    }
    size_t got = 0;
    while (got < n)
    {
        DWORD chunk = 0;
        // 17.17: 4 MB chunks (was 1 MB): a 256 MB tar caps at 256 MB →
        // 64 syscalls instead of 256. FILE_FLAG_SEQUENTIAL_SCAN keeps the
        // read-ahead queue deeper than the chunk size either way, so the
        // throughput on a cold file is bounded by the disk, not the syscall
        // count; hot files (the common open-again case) leave the cache
        // after the first chunk regardless. The loop shape (cancel-free,
        // zero-tick) is unchanged — this is the archive-open path, not the
        // UI load path.
        const DWORD want = (DWORD)((n - got > 0x400000u) ? 0x400000u : (n - got));
        const BOOL okRd = ReadFile(h, buf + got, want, &chunk, NULL);
        if (!okRd || chunk == 0)
        {
            // 17.17: okRd && chunk == 0 is EOF — the file shrank below its
            // reported size (log rotation, a writer truncating the tar).
            // Keep the bytes that ARE here and report THEIR length, instead
            // of failing the open (which used to throw away everything) or
            // worse reporting n (which would feed uninitialised bytes to
            // the tar/gz parse as "data"). A tar cut mid-file parses as the
            // truncated archive TarParse already handles; a gz stops where
            // it stops. A real I/O error (!okRd) still fails the open.
            if (okRd && got > 0)
            {
                if (pLen) *pLen = got;
                return buf;
            }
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
    // Callers guarantee cb >= 4 and the PK signature. calloc = mz_zip_zero_struct.
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    if (z == NULL)
    {
        MemFree(mem, memOwn);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    if (!mz_zip_reader_init_mem(&z->za, mem, cb, MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
    {
        if (pErr)
        {
            const char* s = mz_zip_get_error_string(mz_zip_get_last_error(&z->za));
            *pErr = (s != NULL) ? s : "not a valid ZIP archive";
        }
        free(z);
        MemFree(mem, memOwn);   // we own the buffer on this path
        return NULL;
    }
    z->bZip = true;
    z->pMem = mem;
    z->memOwn = memOwn;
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
    z->pMem = mem;
    z->cbMem = cb;
    z->memOwn = memOwn;
    if (!TarParse(z, pErr))
    {
        free(z);
        MemFree(mem, memOwn);
        return NULL;
    }
    return z;
}

// gzip payload that is neither TAR nor ZIP: one synthetic member named after the file
// (.gz / .tgz / .svgz stripped). mem is malloc'ed (GzInflate), pszPath may be NULL.
static ZipArc* ZipOpenGzSingle(BYTE* mem, size_t cb, LPCWSTR pszPath, const char** pErr)
{
    ZipArc* z = (ZipArc*)calloc(1, sizeof(ZipArc));
    TarEnt* e = (TarEnt*)calloc(1, sizeof(TarEnt));
    if (z == NULL || e == NULL)
    {
        free(z);
        free(e);
        MemFree(mem, 1);
        if (pErr) *pErr = "out of memory";
        return NULL;
    }
    z->pMem = mem;
    z->cbMem = cb;
    z->memOwn = 1;
    int n = 0;
    if (pszPath != NULL)
    {
        const WCHAR* leaf = PathFindFileNameW(pszPath);
        const WCHAR* dot = PathFindExtensionW(leaf);
        const int cch = ExtIsGz(dot) ? (int)(dot - leaf) : lstrlenW(leaf);
        if (cch > 0)
            n = WideCharToMultiByte(CP_UTF8, 0, leaf, cch, e->name, (int)sizeof(e->name) - 1, NULL, NULL);
    }
    if (n <= 0)
        memcpy(e->name, "content", 8);             // no path / empty stem / name too long; e->name stays NUL-terminated
    e->size = (ULONGLONG)cb;
    z->pEnt = e;
    z->nEnt = 1;
    return z;
}

// Inflate a gzip buffer (frees src) and open what is inside: TAR, ZIP or a single member.
static ZipArc* ZipOpenGz(BYTE* src, size_t cb, int own, int bForceTar, LPCWSTR pszPath, const char** pErr)
{
    size_t cbOut = 0;
    BYTE* mem = GzInflate(src, cb, &cbOut, pErr);      // sets *pErr whenever it fails
    MemFree(src, own);
    if (mem == NULL) return NULL;
    // 13.43 (regression): probe the ZIP signature BEFORE handing the buffer to
    // ZipOpenTarMem — on failure (own=1) it frees the buffer, so the 13.42
    // post-failure fallback read FREED memory. A forced .tar.gz whose payload
    // is actually a ZIP (mislabelled container) goes straight to the ZIP path;
    // ZipOpenZipMem frees mem on every failure path, so ownership stays single.
    // A real TAR whose first entry name starts with the control bytes PK\x03/x04
    // is not producible by any real archiver.
    if (bForceTar && MemIsZip(mem, cbOut))
    {
        return ZipOpenZipMem(mem, cbOut, 1, pErr);   // 18.32: callers pre-clear *pErr and this sets it on every failure path
    }
    if (bForceTar || MemLooksLikeTar(mem, cbOut))
        return ZipOpenTarMem(mem, cbOut, 1, pErr);
    // 13.41: full 4-byte signature (same as ZipLooksLikeZip) — the 2-byte
    // "PK" probe committed any inflated text that STARTS with "PK" to the
    // ZIP path: the open failed and the gzip-payload fallback never ran.
    if (MemIsZip(mem, cbOut))
        return ZipOpenZipMem(mem, cbOut, 1, pErr);
    return ZipOpenGzSingle(mem, cbOut, pszPath, pErr);
}

ZipArc* ZipOpen(LPCWSTR pszPath, const char** pErr)
{
    if (pErr) *pErr = NULL;
    if (pszPath == NULL || pszPath[0] == L'\0')
    {
        if (pErr) *pErr = "empty path";
        return NULL;
    }

    const WCHAR* dot = PathFindExtensionW(pszPath);
    const int bTgz = (lstrcmpiW(dot, L".tgz") == 0);
    const int bGz = ExtIsGz(dot);               // includes .tgz
    // .tar.gz: forces inflate->TAR even when the payload does not look like one.
    const int bTarGz = bTgz || (dot - pszPath >= 4 && lstrcmpiW(dot, L".gz") == 0 && StrCmpNIW(dot - 4, L".tar", 4) == 0);
    const int bTar = (lstrcmpiW(dot, L".tar") == 0);

    // 13.43: the gz/tar path reads the file front-to-back — give the cache
    // manager the sequential-scan hint; the ZIP path jumps around (central
    // directory at the end, then members) and keeps random access.
    const DWORD dwArcFlags = (bGz || bTar)
        ? (FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN)
        : (FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS);
    HANDLE hFile = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               NULL, OPEN_EXISTING, dwArcFlags, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        if (pErr) *pErr = "cannot open file";
        return NULL;
    }

    BYTE head[4] = {};
    DWORD rd = 0;
    ReadFile(hFile, head, 4, &rd, NULL);        // the pointer is not rewound: ReadWholeFile seeks, the ZIP path reads by offset

    const int magicGz = (rd >= 2 && head[0] == 0x1F && head[1] == 0x8B);
    const int magicZip = (rd >= 4 && head[0] == 0x50 && head[1] == 0x4B);

    if (bGz || magicGz || bTar)
    {
        size_t cb = 0;
        BYTE* mem = ReadWholeFile(hFile, &cb, kArcMemMax, pErr);
        CloseHandle(hFile);
        if (mem == NULL) return NULL;
        if (bGz || magicGz)
            return ZipOpenGz(mem, cb, 2, bTarGz, pszPath, pErr);
        return ZipOpenTarMem(mem, cb, 2, pErr);
    }

    LARGE_INTEGER sz;
    ZipArc* z = NULL;
    if (!GetFileSizeEx(hFile, &sz) || sz.QuadPart <= 0)
    {
        if (pErr) *pErr = "empty or unreadable file";
    }
    else if ((z = (ZipArc*)calloc(1, sizeof(ZipArc))) == NULL)
    {
        if (pErr) *pErr = "out of memory";
    }
    if (z == NULL)
    {
        CloseHandle(hFile);
        return NULL;
    }
    z->bZip = true;
    z->hFile = hFile;
    z->za.m_pRead = ZipIoRead;
    z->za.m_pIO_opaque = z;
    if (mz_zip_reader_init(&z->za, (mz_uint64)sz.QuadPart, MZ_ZIP_FLAG_DO_NOT_SORT_CENTRAL_DIRECTORY))
        return z;

    // Not a ZIP. Without the PK signature it may still be a plain TAR: probe one header block
    // and only then pay for the whole file.
    BYTE* mem = NULL;
    size_t len = 0;
    BYTE hdr[512];
    if (!magicZip && ZipIoRead(z, 0, hdr, sizeof(hdr)) == sizeof(hdr) && MemLooksLikeTar(hdr, sizeof(hdr)))
        mem = ReadWholeFile(hFile, &len, kArcMemMax, NULL);
    const char* s = magicZip ? mz_zip_get_error_string(mz_zip_get_last_error(&z->za)) : NULL;
    ZipClose(z);
    if (mem != NULL)
    {
        // 17.17: the 4-byte head probe above left the handle at offset 4 —
        // ReadWholeFile ALWAYS rewinds (checked SetFilePointerEx), so this
        // branch reads from 0 like the gz/tar one. No change in behaviour;
        // recorded because the not-rewound comment above only covers the
        // ZIP reader path (mz_zip_reader_init_file reads by absolute offset).
        return ZipOpenTarMem(mem, len, 2, pErr);
    }
    if (pErr) *pErr = (s != NULL) ? s : "not a valid ZIP archive";
    return NULL;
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
        return ZipOpenGz(data, len, own, 0, NULL, pErr);
    if (MemIsZip(data, len))   // 13.41: full signature (a "PK…" text is not a ZIP)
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
    if (z->bZip)
        mz_zip_reader_end(&z->za);
    if (z->hFile != NULL)
        CloseHandle(z->hFile);
    MemFree(z->pMem, z->memOwn);
    free(z->pEnt);
    free(z);
}

unsigned ZipCount(ZipArc* z)
{
    if (z == NULL) return 0;
    return z->bZip ? mz_zip_reader_get_num_files(&z->za) : z->nEnt;
}

static void ZipCopyName(char* buf, unsigned cchBuf, const char* src)
{
    if (buf == NULL || cchBuf == 0) return;
    buf[0] = 0;
    if (src == NULL) return;
    size_t n = strlen(src);
    if (n > (size_t)cchBuf - 1)
    {
        // Truncate on a UTF-8 character boundary: src[n] is the first byte NOT copied;
        // while it is a continuation byte (10xxxxxx) the cut is inside a character, so
        // back up to that character's lead byte and leave it out too.
        n = (size_t)cchBuf - 1;
        while (n > 0 && ((unsigned char)src[n] & 0xC0) == 0x80) n--;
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
    if (z->bZip)
    {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z->za, i, &st)) return;
        if (buf != NULL && cchBuf != 0) ZipCopyName(buf, cchBuf, st.m_filename);
        if (pIsDir) *pIsDir = st.m_is_directory ? 1 : 0;
        if (pSize) *pSize = (ULONGLONG)st.m_uncomp_size;
        if (pFt)
        {
            // DOS date/time is local wall-clock time: file time -> UTC FILETIME (the Lister
            // converts back to local for display).
            mz_uint dt = 0, dd = 0;
            FILETIME ftLoc;
            if (mz4_zip_dos_time(&z->za, i, &dt, &dd) && dd != 0 && DosDateTimeToFileTime((WORD)dd, (WORD)dt, &ftLoc))
                LocalFileTimeToFileTime(&ftLoc, pFt);
        }
        return;
    }
    if (i >= z->nEnt) return;
    const TarEnt* e = &z->pEnt[i];
    if (buf != NULL && cchBuf != 0) ZipCopyName(buf, cchBuf, e->name);
    if (pIsDir) *pIsDir = e->isDir;
    if (pSize) *pSize = e->size;
}

int ZipEntryIsDir(ZipArc* z, unsigned i)
{
    if (z == NULL) return 0;
    if (z->bZip)
        return mz_zip_reader_is_file_a_directory(&z->za, i) ? 1 : 0;
    return (i < z->nEnt && z->pEnt[i].isDir) ? 1 : 0;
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
    if (z->bZip)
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
        // 13.41: value-initialized — mz_zip_reader_extract_to_mem returns
        // success WITHOUT writing when the central directory says
        // comp_size == 0 while uncomp_size > 0; the caller then read `need`
        // bytes of uninitialised heap.
        BYTE* out = new (std::nothrow) BYTE[need ? need : 1]();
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

    if (i >= z->nEnt)
    {
        if (pErr) *pErr = "cannot read entry metadata";
        return NULL;
    }
    const TarEnt* e = &z->pEnt[i];
    if (e->isDir) { if (pErr) *pErr = "entry is a directory"; return NULL; }
    // Compare in ULONGLONG first: casting a >4GB size to size_t on x86
    // truncates and could under-request the buffer.
    size_t need = (e->size > (ULONGLONG)maxBytes) ? maxBytes : (size_t)e->size;
    // ofs == cbMem is legal: an empty member at the very end (or an empty .gz payload).
    if (e->ofs > (ULONGLONG)z->cbMem) { if (pErr) *pErr = "entry data missing"; return NULL; }
    const size_t avail = z->cbMem - (size_t)e->ofs;
    if (need > avail) need = avail;
    BYTE* out = new (std::nothrow) BYTE[need ? need : 1];
    if (out == NULL) { if (pErr) *pErr = "out of memory"; return NULL; }
    if (need > 0) memcpy(out, z->pMem + (size_t)e->ofs, need);
    if (pOutSize) *pOutSize = need;
    return out;
}
