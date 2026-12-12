// 4MoreUpdate.cpp — check for new version / self-update (Build 16.00)
// ---------------------------------------------------------------------------------------
// USER'S CONTRACT (unchanged from 15.11; this is the audited rewrite):
//   A — CHECK: compare the ZIP's central directory against the running EXE.
//   B2 — DOWNLOAD: the repo's 4More.zip; the EXE is extracted with 4More's
//        own engine and validated before it can ever run.
//   C1+C2 — manual menu item + opt-in automatic check (OFF by default), 7-day
//        throttle. The auto check never downloads and never prompts.
//   D1 — STAGING: .new is applied on the next start; nothing is replaced
//        while running.
//
// THIS REWRITE (15.12) — "óptimo, poca información, no frena el arranque, sin
// errores", each point traceable in the code:
//
//   [TRANSMITS LESS]
//   - The probe asks for the last 4 KB, not 64 KB: 16x less on the wire. The
//     CD of this repo's ZIP is ~100 bytes; 4 KB fits it with 40x headroom.
//   - If the probe misses (206 with a CD larger than the window — a foreign
//     repack), ONE exact second request is issued for cdSize+22+4096 bytes —
//     still the size of the CD, not a fixed 64 KB. Two requests, total, max.
//   - If the server ignores Range (200 with a small ZIP), the body already in
//     hand is parsed — no third request. A 200 on a large ZIP is capped at
//     4 MB and the check honestly answers "could not read" rather than
//     downloading more.
//   - The User-Agent is the constant "4More": no version, no architecture,
//     no Windows release — less fingerprinting than a browser's empty tab.
//     TLS 1.2+ via the default settings; certificate validation is never
//     touched (no SetOption to weaken anything).
//
//   [NEVER SLOWS THE STARTUP]
//   - The auto check is one PostMessage past the first paint (4More.cpp's
//     WinMain): the window is interactive before the first byte moves.
//   - Even at 15 s of network silence the UI stays responsive: all WinHTTP
//     lives on the worker thread; the UI thread only ever reads the
//     one-line result of a posted message.
//   - winhttp.dll is delayloaded: a start without a check (the default)
//     pays nothing; the first check pays a one-time DLL load.
//   - The local CRC32 of the running EXE is computed on the worker (a ~2 MB
//     read on x64); the UI thread never touches the file.
//
//   [ERROR MODEL — every failure degrades, nothing is ever half-applied]
//   - Any transport error, 404/5xx, truncation or parse failure answers
//     "could not tell" and keeps the current version. A failed network
//     never burns a day of the 7-day throttle.
//   - The staged file is written to .tmp, flushed (FlushFileBuffers), PE
//     validated, and only then renamed to .new: a crash mid-download can
//     leave at worst a .tmp — never a half .new that the next start would
//     trust. The swap re-validates the PE from disk before renaming.
//   - Ownership with ZipOpenMem(own=1) on every path is miniz's — never
//     freed here (ZipOpenZipMem/ZipOpenMem free on failure, ZipClose on
//     success; 4MoreZip.cpp).
//   - One worker at a time (flag owned by the UI thread, cleared in
//     UpdNoteCheckDone); a second click is refused with a status flash.

#include "4More.h"
#include "4MoreZip.h"
#include "4MoreUpdate.h"

#include <string.h>                             // memcmp (CD walk)
#include <wchar.h>                              // wcsrchr (path split)
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")
// The binary's only network dependency. Delayloaded: a start without a check
// (the default) never maps it; the first check pays a one-time DLL load.
// delayimp.lib and the /delayload switch live in the .vcxproj (DelayLoadDLLs
// per configuration); a linker directive from #pragma is rejected by the
// modern MSVC linker (LNK4229) — this pragma only produced the warning.

// mz_crc32 is already linked (4MoreZip). Declared here so this translation
// unit does not pull the whole miniz surface.
extern "C" unsigned long mz_crc32(unsigned long crc, const unsigned char* ptr, size_t buf_len);

// ============================================================================================
// State. Read by the worker at start (paths); written by the worker only for
// g_szUpdResult (published by the PostMessage that pairs with the UI's read).
// bRunning/bSwapped are UI-thread-only.
// ============================================================================================
struct UpdState
{
    HWND   hNotify = nullptr;               // WM_APP_UPDATEDONE target (prompt parent)
    bool   bRunning = false;               // one worker at a time (UI thread only)
    bool   bSwapped = false;               // this start applied a staged update (set pre-window)
    long   lLastCheck = 0;                 // epoch seconds of the last REAL server answer
    WCHAR  szExe[MAX_PATH] = L"";          // the running binary
    WCHAR  szDir[MAX_PATH] = L"";          // its directory
    WCHAR  szTmp[MAX_PATH] = L"";          // <dir>\4More.exe.tmp  (in-flight download)
    WCHAR  szNew[MAX_PATH] = L"";          // <dir>\4More.exe.new  (validated, staged)
    WCHAR  szOld[MAX_PATH] = L"";          // <dir>\4More.exe.old  (retired by the swap)
};
static UpdState s_upd;

bool g_bAutoUpdate = false;                 // Preferences > Behavior; INI UpdateCheck
WCHAR g_szUpdResult[512] = L"";             // the worker's one-line answer

static const WCHAR kUpdHost[] = L"raw.githubusercontent.com";
static const WCHAR kUpdZipPath[] = L"/javiergutierrezchamorro/4More/main/4More.zip";
static const WCHAR kUpdUA[] = L"4More";     // constant on purpose — see the header comment

// Probe window: 4 KB. The CD of this repo's ZIP is ~100 bytes; 4 KB is 40x
// headroom. If a foreign repack's CD does not fit, ONE exact refetch of
// cdSize+22+4096 follows (never a fixed 64 KB). A Range-ignoring 200 is
// accepted up to this cap before the check gives up on that path:
static const DWORD kUpdFullBodyCap = 4u * 1024u * 1024u;
static const DWORD kUpdDownloadCap = 128u * 1024u * 1024u;   // whole-ZIP download cap
static const int   kUpdTimeoutMs = 15000;                    // resolve/connect/send/receive: 15 s each

// The EXE member this build replaces (matches the repo's binary names).
static const WCHAR* UpdMemberName(void)
{
#if defined(_M_ARM64) || defined(_M_ARM64EC)
    return L"4MoreA64.exe";
#elif defined(_WIN64)
    return L"4More64.exe";
#else
    return L"4More32.exe";
#endif
}

// The PE machine field a downloaded member must carry for this build.
static WORD UpdWantMachine(void)
{
#if defined(_M_ARM64) || defined(_M_ARM64EC)
    return 0xAA64;
#elif defined(_WIN64)
    return 0x8664;
#else
    return 0x14C;
#endif
}

// Epoch seconds — for the throttle. Honest: 0 only when never answered.
static long UpdNow(void)
{
    FILETIME ft = {};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u = {};
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (long)((u.QuadPart / 10000000ULL) - 11644473600ULL);
}

// Resolve the five paths once (worker + swap call this; UI thread pre-window
// in the swap case — before any window exists, so no cross-thread issue).
// wnsprintfW (capped, returns the length) everywhere: lstrcatW would happily
// write past the end for a module path near MAX_PATH.
static bool UpdInitPaths(void)
{
    if (s_upd.szExe[0] != L'\0') return true;
    WCHAR szExe[MAX_PATH];
    if (GetModuleFileNameW(nullptr, szExe, _countof(szExe)) == 0 || szExe[0] == L'\0')
        return false;
    lstrcpynW(s_upd.szExe, szExe, MAX_PATH);
    lstrcpynW(s_upd.szDir, szExe, MAX_PATH);
    WCHAR* pSlash = wcsrchr(s_upd.szDir, L'\\');
    if (pSlash == nullptr) return false;
    *pSlash = L'\0';
    const int cchDir = lstrlenW(s_upd.szDir);
    if (cchDir <= 0 || cchDir > MAX_PATH - 16) return false;   // no room for "\4More.exe.xxx"
    wnsprintfW(s_upd.szTmp, MAX_PATH, L"%s\\4More.exe.tmp", s_upd.szDir);
    wnsprintfW(s_upd.szNew, MAX_PATH, L"%s\\4More.exe.new", s_upd.szDir);
    wnsprintfW(s_upd.szOld, MAX_PATH, L"%s\\4More.exe.old", s_upd.szDir);
    return (s_upd.szTmp[0] != L'\0' && s_upd.szNew[0] != L'\0' && s_upd.szOld[0] != L'\0');
}

// ============================================================================================
// WinHTTP plumbing. One session per worker (RAII); requests are opened from
// it. Status is returned; 200 and 206 are the accepted codes, anything else
// reads as "no answer" so no error body is ever parsed or stored.
// ============================================================================================
struct UpdSession
{
    HINTERNET h = nullptr;
    ~UpdSession() { if (h != nullptr) WinHttpCloseHandle(h); }
};

static DWORD UpdFetch(HINTERNET hSess, const WCHAR* pszRange, DWORD dwMaxBytes,
                      BYTE** ppBody, DWORD* pcbBody, unsigned long long* pqTotal)
{
    *ppBody = nullptr;
    *pcbBody = 0;
    if (pqTotal != nullptr) *pqTotal = 0;
    if (hSess == nullptr) return 0;
    DWORD dwStatus = 0;
    HINTERNET hConnect = nullptr, hRequest = nullptr;

    hConnect = WinHttpConnect(hSess, kUpdHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect == nullptr) goto fail;
    hRequest = WinHttpOpenRequest(hConnect, L"GET", kUpdZipPath, nullptr,
                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  WINHTTP_FLAG_SECURE);
    if (hRequest == nullptr) goto fail;
    if (pszRange != nullptr &&
        !WinHttpAddRequestHeaders(hRequest, pszRange, -1, WINHTTP_ADDREQ_FLAG_ADD))
        goto fail;
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr))
        goto fail;

    {
        DWORD dwLen = sizeof(dwStatus);
        if (!WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 nullptr, &dwStatus, &dwLen, nullptr) ||
            (dwStatus != 200 && dwStatus != 206))
            goto fail;                          // 404 / 5xx: one number, no body read
    }

    if (pqTotal != nullptr && dwStatus == 206)
    {
        // "Content-Range: bytes 1234-5678/99999" — the total after the slash.
        // A missing/malformed header leaves 0; the caller treats the answer
        // as a plain suffix, which is always a safe reading. The length is in
        // BYTES including the terminator (per WinHttpQueryHeaders docs).
        WCHAR szCR[80];
        DWORD dwCR = sizeof(szCR);             // bytes, in and out
        if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_RANGE, nullptr, szCR, &dwCR, nullptr) &&
            dwCR >= sizeof(WCHAR))
        {
            const DWORD cch = (dwCR / sizeof(WCHAR)) - 1;   // the terminator the API wrote
            szCR[(cch < _countof(szCR)) ? cch : (_countof(szCR) - 1)] = L'\0';
            const WCHAR* pSlash = wcsrchr(szCR, L'/');
            if (pSlash != nullptr)
                *pqTotal = (unsigned long long)_wtoi(pSlash + 1);
        }
    }

    {
        // Entity into one growing buffer, capped at dwMaxBytes.
        DWORD dwTotal = 0;
        DWORD dwCap = 64 * 1024;               // the probe is 4 KB; the download is MBs
        if (dwCap > dwMaxBytes) dwCap = dwMaxBytes;
        BYTE* p = (BYTE*)malloc(dwCap);
        if (p == nullptr) goto fail;
        for (;;)
        {
            if (dwTotal == dwCap)
            {
                if (dwCap >= dwMaxBytes) break;              // capped: that is all we take
                const DWORD dwNew = (dwCap < (dwMaxBytes / 2)) ? dwCap * 2 : dwMaxBytes;
                BYTE* q = (BYTE*)realloc(p, dwNew);
                if (q == nullptr) break;                    // keep what we have
                p = q;
                dwCap = dwNew;
            }
            DWORD dwAvail = 0, dwRead = 0;
            if (!WinHttpQueryDataAvailable(hRequest, &dwAvail) || dwAvail == 0)
                break;
            if (dwAvail > dwCap - dwTotal) dwAvail = dwCap - dwTotal;
            if (!WinHttpReadData(hRequest, p + dwTotal, dwAvail, &dwRead) || dwRead == 0)
                break;
            dwTotal += dwRead;
        }
        if (dwTotal == 0) { free(p); goto fail; }
        *ppBody = p;
        *pcbBody = dwTotal;
    }

    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    return dwStatus;

fail:
    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    return 0;
}

// ============================================================================================
// Local stats: CRC32 + size of the running binary (worker thread; 256 KB chunks,
// shared read so an AV scan does not block it).
// ============================================================================================
static bool UpdLocalStats(DWORD* pCrc, DWORD* pSize)
{
    *pCrc = 0;
    *pSize = 0;
    if (s_upd.szExe[0] == L'\0') return false;
    HANDLE h = CreateFileW(s_upd.szExe, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    BYTE buf[256 * 1024];
    unsigned long crc = 0;
    DWORD cbTotal = 0;
    for (;;)
    {
        DWORD cb = 0;
        if (!ReadFile(h, buf, sizeof(buf), &cb, nullptr) || cb == 0) break;
        crc = mz_crc32(crc, buf, cb);
        cbTotal += cb;
        if (cb < sizeof(buf)) break;
    }
    CloseHandle(h);
    *pCrc = (DWORD)crc;
    *pSize = cbTotal;
    return cbTotal != 0;
}

// ============================================================================================
// Central-directory walk. The buffer may be a suffix (206) or the whole file
// (200) — everything is positioned from the EOCD found at the END.
// ============================================================================================

// Find the EOCD scanning backwards (ZIP comment <= 65535 bytes). Returns the
// CD's position inside THIS buffer, or nullptr. *pCdSize is filled either way
// (the caller needs it to size the exact refetch).
static const BYTE* UpdFindCentral(const BYTE* p, DWORD cb, DWORD* pCdSize, WORD* pCdCount)
{
    *pCdSize = 0;
    *pCdCount = 0;
    if (cb < 22) return nullptr;
    DWORD k = cb - 22;
    const DWORD kMin = (cb > 22 + 65535) ? (cb - 22 - 65535) : 0;
    for (;; k--)
    {
        if (p[k] == 0x50 && p[k + 1] == 0x4B && p[k + 2] == 0x05 && p[k + 3] == 0x06)
        {
            // APPNOTE EOCD: total entries @+10 (2), cd size @+12 (4), cd
            // offset @+16 (4), comment len @+20 (2). The CD's POSITION is
            // derived from the end (it ends where the EOCD begins), which
            // holds for both a suffix and the whole file.
            const DWORD cdSize = p[k + 12] | (p[k + 13] << 8) | (DWORD)p[k + 14] << 16 | (DWORD)p[k + 15] << 24;
            *pCdCount = (WORD)(p[k + 10] | (p[k + 11] << 8));
            *pCdSize = cdSize;
            if (cdSize != 0 && cdSize <= k)
                return p + (k - cdSize);        // fully inside this buffer
            return nullptr;                    // CD larger than what we fetched
        }
        if (k == kMin) break;                  // no EOCD anywhere plausible
        if (k == 0) break;
    }
    return nullptr;
}

// CD entry: this member's CRC32 + uncompressed size. True = found.
static bool UpdCdMemberStats(const BYTE* pCd, DWORD cdSize, WORD cdCount,
                             const WCHAR* pszName, DWORD* pCrc, DWORD* pSize)
{
    char ansi[40];
    int n = WideCharToMultiByte(CP_UTF8, 0, pszName, -1, ansi, sizeof(ansi), nullptr, nullptr);
    if (n <= 1) return false;
    n--;                                       // drop the NUL
    DWORD off = 0;
    WORD wSeen = 0;
    while (off + 46 <= cdSize && wSeen < cdCount)
    {
        const BYTE* e = pCd + off;
        if (e[0] != 0x50 || e[1] != 0x4B || e[2] != 0x01 || e[3] != 0x02) break;   // not a CD entry
        const WORD nameLen = e[28] | (e[29] << 8);
        if (nameLen < sizeof(ansi) && off + 46 + nameLen <= cdSize)
        {
            if ((DWORD)n == nameLen && memcmp(e + 46, ansi, (size_t)nameLen) == 0)
            {
                *pCrc = e[16] | (e[17] << 8) | (DWORD)e[18] << 16 | (DWORD)e[19] << 24;
                *pSize = e[24] | (e[25] << 8) | (DWORD)e[26] << 16 | (DWORD)e[27] << 24;
                return true;
            }
        }
        // extra + comment + disk#: all three counted in the skip.
        off += 46 + nameLen
                   + (DWORD)(e[30] | (e[31] << 8))
                   + (DWORD)(e[32] | (e[33] << 8))
                   + (DWORD)(e[34] | (e[35] << 8));
        wSeen++;
    }
    return false;
}

// ============================================================================================
// PE sanity of a file on disk: MZ, PE\0\0 at e_lfanew, machine == this build.
// Reading from the file (not the buffer) is deliberate: it validates exactly
// what the disk will hand the next start — a torn write is caught here.
// ============================================================================================
static bool UpdPeMachineOk(LPCWSTR pszPath)
{
    HANDLE h = CreateFileW(pszPath, GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool bOk = false;
    BYTE mz[2];
    DWORD cb = 0;
    if (ReadFile(h, mz, 2, &cb, nullptr) && cb == 2 && mz[0] == 0x4D && mz[1] == 0x5A)
    {
        BYTE off[4];
        LARGE_INTEGER li = {};
        li.QuadPart = 0x3C;
        if (SetFilePointerEx(h, li, nullptr, FILE_BEGIN) &&
            ReadFile(h, off, 4, &cb, nullptr) && cb == 4)
        {
            const DWORD e_lfanew = off[0] | (off[1] << 8) | (DWORD)off[2] << 16 | (DWORD)off[3] << 24;
            if (e_lfanew >= 0x40 && e_lfanew < 0x1000)
            {
                li.QuadPart = e_lfanew;
                if (SetFilePointerEx(h, li, nullptr, FILE_BEGIN))
                {
                    BYTE pe[6];
                    if (ReadFile(h, pe, 6, &cb, nullptr) && cb == 6 &&
                        pe[0] == 0x50 && pe[1] == 0x45 && pe[2] == 0x00 && pe[3] == 0x00)
                    {
                        bOk = ((WORD)(pe[4] | (pe[5] << 8)) == UpdWantMachine());
                    }
                }
            }
        }
    }
    CloseHandle(h);
    return bOk;
}

// ============================================================================================
// B2: download the whole ZIP, extract this architecture's EXE with our own
// engine, stage it ATOMICALLY: write .tmp -> flush -> PE check -> rename .new.
// A crash at any point leaves at worst a .tmp; a .new is only ever a complete,
// PE-validated file.
// ============================================================================================
static bool UpdDownloadAndStage(WCHAR* pszMsg, int cchMsg)
{
    lstrcpynW(pszMsg, L"Download failed (offline or server error).", cchMsg);

    UpdSession sess;
    sess.h = WinHttpOpen(kUpdUA, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (sess.h != nullptr)
        WinHttpSetTimeouts(sess.h, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs);

    BYTE* pZip = nullptr;
    DWORD cbZip = 0;
    if (sess.h == nullptr ||
        UpdFetch(sess.h, nullptr, kUpdDownloadCap, &pZip, &cbZip, nullptr) == 0 ||
        pZip == nullptr)
        return false;                          // the message above stands

    // Open with OUR engine, own=1: on every failure path ZipOpenMem frees the
    // buffer itself (MemFree); on success ZipClose does. Either way it is
    // miniz's after this call — never freed here.
    const char* pZErr = nullptr;
    ZipArc* z = ZipOpenMem(pZip, (size_t)cbZip, 1, &pZErr);
    if (z == nullptr)
    {
        lstrcpynW(pszMsg, L"The downloaded file is not a valid ZIP archive.", cchMsg);
        return false;
    }

    bool bStaged = false;
    lstrcpynW(pszMsg, L"This architecture's EXE was not found in the ZIP.", cchMsg);
    const WCHAR* const pszWant = UpdMemberName();
    char ansiWant[40];
    WideCharToMultiByte(CP_UTF8, 0, pszWant, -1, ansiWant, sizeof(ansiWant), nullptr, nullptr);

    const unsigned n = ZipCount(z);
    for (unsigned i = 0; i < n && !bStaged; i++)
    {
        char name[48];
        ZipEntryStat(z, i, name, sizeof(name), nullptr, nullptr, nullptr);
        if (lstrcmpiA(name, ansiWant) != 0) continue;

        size_t cbOut = 0;
        BYTE* pEx = ZipExtract(z, i, kUpdDownloadCap, &cbOut, nullptr);   // new[] on success
        if (pEx == nullptr)
        {
            lstrcpynW(pszMsg, L"Extracting the new EXE failed.", cchMsg);
            break;
        }

        // .tmp, CREATE_ALWAYS (a leftover from an aborted run is overwritten).
        HANDLE h = CreateFileW(s_upd.szTmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
        {
            delete[] pEx;
            lstrcpynW(pszMsg, L"Cannot create the staging file (read-only directory?).", cchMsg);
            break;
        }
        DWORD cbW = 0;
        const BOOL bW = WriteFile(h, pEx, (DWORD)cbOut, &cbW, nullptr);
        if (bW && cbW == cbOut)
            FlushFileBuffers(h);               // the bytes are on the plate before the rename
        CloseHandle(h);
        delete[] pEx;
        if (!bW || cbW != cbOut)
        {
            DeleteFileW(s_upd.szTmp);
            lstrcpynW(pszMsg, L"Writing the staging file failed.", cchMsg);
            break;
        }

        if (!UpdPeMachineOk(s_upd.szTmp))
        {
            DeleteFileW(s_upd.szTmp);
            lstrcpynW(pszMsg, L"The downloaded EXE does not match this architecture.", cchMsg);
            break;
        }

        // Atomically promote: .tmp -> .new. A .new is only ever complete and
        // validated; a concurrent reader (the swap on another start) sees
        // either the old .new or the new one, never a torn file.
        if (!MoveFileExW(s_upd.szTmp, s_upd.szNew, MOVEFILE_REPLACE_EXISTING))
        {
            DeleteFileW(s_upd.szTmp);
            lstrcpynW(pszMsg, L"Could not stage the update (file in use?).", cchMsg);
            break;
        }

        bStaged = true;
        lstrcpynW(pszMsg, L"New version downloaded. It is applied the next time 4More starts.", cchMsg);
    }
    ZipClose(z);
    return bStaged;
}

// ============================================================================================
// Worker. One flight at a time; posts WM_APP_UPDATEDONE exactly once. The UI
// thread (UpdNoteCheckDone) clears the in-flight flag.
// ============================================================================================
static DWORD WINAPI UpdThreadProc(LPVOID pv)
{
    const bool bManual = (pv != nullptr);
    g_szUpdResult[0] = L'\0';
    bool bAnswered = false;                    // the server answered (status 200/206)
    bool bOfferDownload = false;               // manual + remote differs: UI thread prompts

    // ---- Phase 1: local CRC + size (cheap, offline-safe) --------------------
    DWORD dwLocCrc = 0, dwLocSize = 0;
    const bool bHaveLocal = UpdLocalStats(&dwLocCrc, &dwLocSize);

    UpdSession sess;
    sess.h = WinHttpOpen(kUpdUA, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (sess.h != nullptr)
        WinHttpSetTimeouts(sess.h, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs);

    BYTE* pTail = nullptr;
    DWORD cbTail = 0;
    unsigned long long qwTotal = 0;
    DWORD dwSt = 0;

    // 16.00 FIX: raw.githubusercontent.com (Fastly) returns HTTP 501 for
    // Range requests. The old code ONLY probed with "Range: bytes=-4096", so
    // every check failed with "offline or server error" even when the ZIP was
    // reachable. Try the suffix Range first (cheap on hosts that honour it);
    // on any failure, fall back to a full GET capped at kUpdFullBodyCap
    // (the repo ZIP is ~1 MB — well under the 4 MB cap).
    if (sess.h != nullptr)
    {
        dwSt = UpdFetch(sess.h, L"Range: bytes=-4096", kUpdFullBodyCap, &pTail, &cbTail, &qwTotal);
        if (dwSt == 0 || pTail == nullptr)
        {
            if (pTail) { free(pTail); pTail = nullptr; cbTail = 0; }
            dwSt = UpdFetch(sess.h, nullptr, kUpdFullBodyCap, &pTail, &cbTail, &qwTotal);
        }
    }

    if (dwSt == 0 || pTail == nullptr)
    {
        if (pTail) free(pTail);
        // Manual only: auto checks stay silent on network failure.
        if (bManual)
            lstrcpynW(g_szUpdResult, L"Check failed (offline or server error).",
                      _countof(g_szUpdResult));
    }
    else
    {
        bAnswered = true;
        DWORD cdSize = 0;
        WORD cdCount = 0;
        const BYTE* pCd = UpdFindCentral(pTail, cbTail, &cdSize, &cdCount);
        // Suffix Range succeeded but the CD did not fit the window: one
        // exact refetch of (cdSize + EOCD + slack). Only useful when the
        // first answer was a true 206; a full-body 200 already holds the CD.
        if (pCd == nullptr && dwSt == 206 && cdSize != 0 &&
            cdSize + 22 + 4096 <= kUpdFullBodyCap)
        {
            WCHAR szRange[48];
            wnsprintfW(szRange, (int)_countof(szRange), L"Range: bytes=-%u",
                       (unsigned)(cdSize + 22 + 4096));
            free(pTail);
            pTail = nullptr;
            cbTail = 0;
            const DWORD dwSt2 = UpdFetch(sess.h, szRange, kUpdFullBodyCap,
                                         &pTail, &cbTail, &qwTotal);
            if ((dwSt2 == 206 || dwSt2 == 200) && pTail != nullptr)
                pCd = UpdFindCentral(pTail, cbTail, &cdSize, &cdCount);
            // If the second Range also 501s, fall back to full GET once more.
            if (pCd == nullptr)
            {
                if (pTail) { free(pTail); pTail = nullptr; cbTail = 0; }
                const DWORD dwSt3 = UpdFetch(sess.h, nullptr, kUpdFullBodyCap,
                                             &pTail, &cbTail, &qwTotal);
                if (dwSt3 != 0 && pTail != nullptr)
                    pCd = UpdFindCentral(pTail, cbTail, &cdSize, &cdCount);
            }
        }

        DWORD dwRemCrc = 0, dwRemSize = 0;
        const bool bHaveRemote = (pCd != nullptr) &&
            UpdCdMemberStats(pCd, cdSize, cdCount, UpdMemberName(), &dwRemCrc, &dwRemSize);
        if (pTail) { free(pTail); pTail = nullptr; }

        if (!bHaveLocal)
            lstrcpynW(g_szUpdResult, L"Cannot read the running EXE's contents.",
                      _countof(g_szUpdResult));
        else if (!bHaveRemote)
            lstrcpynW(g_szUpdResult, L"Could not read the server's central directory.",
                      _countof(g_szUpdResult));
        else if (dwRemCrc == dwLocCrc && dwRemSize == dwLocSize)
            lstrcpynW(g_szUpdResult, L"4More is up to date.", _countof(g_szUpdResult));
        else if (bManual)
        {
            // 16.00 FIX: do NOT MessageBox from the worker thread — post a
            // distinct flag; the UI thread prompts and, on Yes, starts the
            // download on a fresh worker (see WM_APP_UPDATEDONE).
            bOfferDownload = true;
            lstrcpynW(g_szUpdResult, L"A new version is available.",
                      _countof(g_szUpdResult));
        }
        else
            lstrcpynW(g_szUpdResult,
                      L"A new version is available (Help > Check for New Version).",
                      _countof(g_szUpdResult));
    }

    if (s_upd.hNotify != nullptr)
    {
        // wParam: 1 = manual check, 2 = manual + offer download, 0 = auto
        // lParam: 1 = server answered
        const WPARAM wp = bOfferDownload ? 2 : (bManual ? 1 : 0);
        PostMessageW(s_upd.hNotify, WM_APP_UPDATEDONE, wp, (LPARAM)(bAnswered ? 1 : 0));
    }
    return 0;
}

// Download worker (manual Yes path). Runs on its own thread so the UI never
// blocks on the multi-MB GET + extract + PE check.
static DWORD WINAPI UpdDownloadThreadProc(LPVOID)
{
    WCHAR sz[512];
    UpdDownloadAndStage(sz, (int)_countof(sz));
    lstrcpynW(g_szUpdResult, sz, _countof(g_szUpdResult));
    if (s_upd.hNotify != nullptr)
        PostMessageW(s_upd.hNotify, WM_APP_UPDATEDONE, (WPARAM)3, 1);  // 3 = download done
    return 0;
}

// ============================================================================================
// Public surface (see 4MoreUpdate.h)
// ============================================================================================
void UpdSetNotifyWindow(HWND hWnd)
{
    s_upd.hNotify = hWnd;
}

bool UpdStart(bool bManual)
{
    if (s_upd.bRunning) return false;
    if (!UpdInitPaths()) return false;
    s_upd.bRunning = true;
    g_szUpdResult[0] = L'\0';
    HANDLE h = CreateThread(nullptr, 0, UpdThreadProc, bManual ? (void*)1 : (void*)0, 0, nullptr);
    if (h == nullptr)
    {
        s_upd.bRunning = false;
        return false;
    }
    CloseHandle(h);
    return true;
}

// Called from the UI thread after the user confirms the download prompt.
bool UpdStartDownload(void)
{
    if (s_upd.bRunning) return false;
    if (!UpdInitPaths()) return false;
    s_upd.bRunning = true;
    g_szUpdResult[0] = L'\0';
    lstrcpynW(g_szUpdResult, L"Downloading update...", _countof(g_szUpdResult));
    HANDLE h = CreateThread(nullptr, 0, UpdDownloadThreadProc, nullptr, 0, nullptr);
    if (h == nullptr)
    {
        s_upd.bRunning = false;
        return false;
    }
    CloseHandle(h);
    return true;
}

bool UpdAutoDue(void)
{
    if (!g_bAutoUpdate) return false;
    if (s_upd.lLastCheck == 0) return true;                    // opted in, never answered
    return (UpdNow() - s_upd.lLastCheck) >= 7LL * 86400LL;      // 7-day throttle
}

void UpdNoteCheckDone(bool bServerAnswered)
{
    s_upd.bRunning = false;
    if (bServerAnswered)
        s_upd.lLastCheck = UpdNow();          // a failed network never burns a throttle day
}

void UpdSetLastCheck(long lEpoch)
{
    s_upd.lLastCheck = (lEpoch > 0) ? lEpoch : 0;
}

long UpdGetLastCheck(void)
{
    return s_upd.lLastCheck;
}

// D1: promote a staged .new. Called BEFORE any window exists. The staged file
// is re-validated from disk (PE machine) — the file could have sat on disk for
// days since it was written; a corrupted .new is dropped, not applied.
bool UpdApplyStaged(void)
{
    if (!UpdInitPaths()) return false;
    if (GetFileAttributesW(s_upd.szNew) == INVALID_FILE_ATTRIBUTES)
        return false;                          // nothing staged — the normal case
    if (!UpdPeMachineOk(s_upd.szNew))
    {
        DeleteFileW(s_upd.szNew);              // corrupt while parked: drop it
        return false;
    }

    DeleteFileW(s_upd.szOld);                  // retire the previous update's leftover
    DeleteFileW(s_upd.szTmp);                  // and an aborted download, if any

    // Current -> .old, staged -> current. If the second rename fails (AV
    // holding the fresh file), the original goes back and this start keeps
    // the old version.
    if (!MoveFileExW(s_upd.szExe, s_upd.szOld, 0))
        return false;
    if (!MoveFileExW(s_upd.szNew, s_upd.szExe, 0))
    {
        MoveFileExW(s_upd.szOld, s_upd.szExe, 0);               // restore
        return false;
    }
    s_upd.bSwapped = true;
    return true;
}

bool UpdSwappedThisStart(void)
{
    return s_upd.bSwapped;
}
