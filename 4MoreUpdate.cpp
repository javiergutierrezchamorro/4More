// 4MoreUpdate.cpp — check for new version / self-update (Build 17.21)
// ---------------------------------------------------------------------------------------
// USER'S CONTRACT (17.16 revision — the check now compares VERSIONS, not hashes):
//   A — CHECK: download the repo's 4More.zip, extract this architecture's EXE
//        member with 4More's own engine, and compare the Windows VERSIONINFO
//        resource (VS_FIXEDFILEINFO) embedded in it against the running EXE's.
//        "Newer" (not merely "different") triggers the offer, and the answer
//        states the remote version number: "A new version is available: 17.16".
//        The comparison is exact — the full 64-bit FILEVERSION quad.
//   B2 — DOWNLOAD: the same ZIP; the member is staged only when its embedded
//        version is strictly newer than the running one (a stale repo ZIP can
//        never roll a newer build back).
//   C1+C2 — manual menu item + opt-in automatic check (OFF by default), 7-day
//        throttle. The auto check still never prompts; it DOES download the
//        ZIP now (the version lives inside the compressed member — the CD
//        probe of 16.05 cannot see it), bounded by the 16 MB cap and the
//        throttle: at most one ~1.6 MB fetch per week.
//   D1 — STAGING: .new is applied on the next start; nothing is replaced
//        while running.
//
// VERSION RESOURCES WITHOUT version.dll:
//   - Both versions come from the PE on disk (file layout, not the loaded
//     image): DOS header → PE\0\0 → section table → DataDirectory[2] (.rsrc)
//     → 3-level resource walk to the RT_VERSION leaf → VS_VERSIONINFO →
//     VS_FIXEDFILEINFO (signature 0xFEEF04BD). Every read is bounds-checked
//     against the buffer; anything unexpected answers "could not read".
//   - This is layout-stable across UPX packing (the resource section survives
//     with its normal section header) and across all three targets (PE32 and
//     PE32+ differ only in the DataDirectory offset, which the magic picks).
//   - No version.dll import, no temp file for the remote member: ZipExtract
//     hands the member over as memory and the parser runs on it directly.
//
// STRINGS: the worker publishes the ENGLISH skeleton (the Tr() key) plus, for
// the version-bearing sentences, the version text in g_szUpdVer. The UI thread
// translates and formats at display time (WM_APP_UPDATEDONE in 4More.cpp) —
// Tr() stays on the UI thread, safe against the live language switch, and the
// catalogue keys carry the %s placeholder.
//
//   [ERROR MODEL — every failure degrades, nothing is ever half-applied]
//   - Any transport error, 404/5xx, truncation or parse failure answers
//     "could not tell" and keeps the current version. A failed network
//     never burns a day of the 7-day throttle (only a real HTTP answer does).
//   - The staged file is written to .tmp, flushed (FlushFileBuffers), PE
//     validated, version-verified newer, and only then renamed to .new: a
//     crash mid-download can leave at worst a .tmp — never a half .new.
//   - Ownership with ZipOpenMem(own=1) on every path is miniz's — never
//     freed here (ZipOpenZipMem/ZipOpenMem free on failure, ZipClose on
//     success; 4MoreZip.cpp).
//   - One worker at a time (flag owned by the UI thread, cleared in
//     UpdNoteCheckDone); a second click is refused with a status flash.

#include "4More.h"
#include "4MoreZip.h"
#include "4MoreUpdate.h"

#include <wchar.h>                              // wcsrchr (path split)
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")
// The binary's only network dependency. This pragma supplies the import
// library (it is not in the .vcxproj's AdditionalDependencies); the DLL is
// delayloaded via DelayLoadDLLs + delayimp.lib there, so a start without a
// check (the default) never maps it and the first check pays a one-time load.

// ============================================================================================
// State. Read by the worker at start (paths); written by the worker only for
// g_szUpdResult / g_szUpdVer (published by the PostMessage that pairs with the
// UI's read). bRunning/bSwapped are UI-thread-only.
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
WCHAR g_szUpdResult[512] = L"";             // the worker's one-line answer (Tr() key)
WCHAR g_szUpdVer[32] = L"";                 // the remote version text for the %s skeletons

static const WCHAR kUpdHost[] = L"raw.githubusercontent.com";
static const WCHAR kUpdZipPath[] = L"/javiergutierrezchamorro/4More/main/4More.zip";
static const WCHAR kUpdUA[] = L"4More";     // constant on purpose — see the header comment

// The check fetches the whole ZIP (the version lives inside the compressed
// member): ~1.6 MB packed for this repo, 16 MB = 10x headroom. The download
// path keeps its own larger cap.
static const DWORD kUpdCheckCap = 16u * 1024u * 1024u;
static const DWORD kUpdDownloadCap = 128u * 1024u * 1024u;   // whole-ZIP download cap
static const int   kUpdTimeoutMs = 15000;                    // resolve/connect/send/receive: 15 s each

// The EXE member this build replaces (matches the repo's binary names).
static const char* UpdMemberName(void)
{
#if defined(_M_ARM64) || defined(_M_ARM64EC)
    return "4MoreA64.exe";
#elif defined(_WIN64)
    return "4More64.exe";
#else
    return "4More32.exe";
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
// it. Status is returned; 200 is the accepted code, anything else reads as
// "no answer" so no error body is ever parsed or stored.
// ============================================================================================
struct UpdSession
{
    HINTERNET h = nullptr;
    ~UpdSession() { if (h != nullptr) WinHttpCloseHandle(h); }
    bool Open()
    {
        h = WinHttpOpen(kUpdUA, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (h == nullptr) return false;
        WinHttpSetTimeouts(h, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs, kUpdTimeoutMs);
        return true;
    }
};

static DWORD UpdFetch(HINTERNET hSess, DWORD dwMaxBytes, BYTE** ppBody, DWORD* pcbBody)
{
    *ppBody = nullptr;
    *pcbBody = 0;
    if (hSess == nullptr) return 0;
    DWORD dwStatus = 0;
    HINTERNET hConnect = nullptr, hRequest = nullptr;

    hConnect = WinHttpConnect(hSess, kUpdHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (hConnect == nullptr) goto fail;
    hRequest = WinHttpOpenRequest(hConnect, L"GET", kUpdZipPath, nullptr,
                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                  WINHTTP_FLAG_SECURE);
    if (hRequest == nullptr) goto fail;
    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr))
        goto fail;

    {
        DWORD dwLen = sizeof(dwStatus);
        if (!WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 nullptr, &dwStatus, &dwLen, nullptr) ||
            dwStatus != 200)
            goto fail;                          // 404 / 5xx: one number, no body read
    }

    {
        // Entity into one growing buffer, capped at dwMaxBytes.
        DWORD dwTotal = 0;
        DWORD dwCap = 64 * 1024;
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
// VERSIONINFO from the PE on disk (file layout, not the loaded image — works
// on the UPX-packed binary and on a member still inside a buffer). All reads
// are bounds-checked; the VS_FIXEDFILEINFO signature (0xFEEF04BD) gates the
// result, so a wrong walk can never invent a version.
//   *pqVer        the raw 64-bit FILEVERSION — the exact comparison value.
//   pszText       the ProductVersion STRING ("17.12") — the human identity.
//                 The project encodes the minor in the THIRD quad
//                 (16,0,5,0 is "16.05"), so the bare dwords would render
//                 "16.0"; the string is what Explorer shows and what the
//                 update message must say. Falls back to the quad's two
//                 high words when the string is absent.
// ============================================================================================
static WORD UpdRd16(const BYTE* p) { return (WORD)(p[0] | (p[1] << 8)); }
static DWORD UpdRd32(const BYTE* p) { return p[0] | (p[1] << 8) | (DWORD)p[2] << 16 | (DWORD)p[3] << 24; }

// Defined after UpdVerFromMem (it is the string fallback the walk may need).
static void UpdVerText(ULONGLONG qVer, WCHAR* psz, int cch);

// RVA -> file offset through the section table (raw bytes only: the span test
// uses SizeOfRawData, so an offset is returned only for bytes that exist in
// the file). -1 = unmapped.
static long UpdRvaToOff(const BYTE* pSec, WORD nSec, DWORD rva)
{
    for (WORD i = 0; i < nSec; i++)
    {
        const BYTE* s = pSec + (size_t)i * 40;
        const DWORD va = UpdRd32(s + 12);
        const DWORD rsz = UpdRd32(s + 16);
        if (rva >= va && rva - va < rsz && rsz > 0)
            return (long)(rva - va + UpdRd32(s + 20));
    }
    return -1;
}

static bool UpdVerFromMem(const BYTE* p, size_t cb, ULONGLONG* pqVer, WCHAR* pszText, int cchText)
{
    *pqVer = 0;
    if (pszText != nullptr && cchText > 0) pszText[0] = L'\0';
    if (p == nullptr || cb < 0x40) return false;
    if (p[0] != 0x4D || p[1] != 0x5A) return false;            // MZ
    const DWORD lfanew = UpdRd32(p + 0x3C);
    if (lfanew < 0x40 || (size_t)lfanew + 24 > cb) return false;
    const BYTE* pe = p + lfanew;
    if (pe[0] != 0x50 || pe[1] != 0x45 || pe[2] != 0x00 || pe[3] != 0x00) return false;
    const WORD nSec = UpdRd16(pe + 6);
    const WORD sizeOpt = UpdRd16(pe + 20);
    if (nSec == 0 || sizeOpt < 70 || (size_t)(pe - p) + 24 + (size_t)sizeOpt + (size_t)nSec * 40 > cb)
        return false;
    const WORD magic = UpdRd16(pe + 24);
    const size_t offDD = (magic == 0x20B) ? 112 : 96;          // DataDirectory: PE32+ vs PE32
    const BYTE* dd = pe + 24 + offDD + 2 * 8;                  // [2] = .rsrc
    if ((size_t)(dd - p) + 8 > cb) return false;
    const DWORD rvaRsrc = UpdRd32(dd);
    if (rvaRsrc == 0) return false;
    const BYTE* sec = pe + 24 + sizeOpt;

    // Walk the resource tree: type RT_VERSION (16) → first id → first language.
    DWORD rva = rvaRsrc;
    for (int lvl = 0; lvl < 3; lvl++)
    {
        const long o = UpdRvaToOff(sec, nSec, rva);
        if (o < 0 || (size_t)o + 16 > cb) return false;
        const WORD nNamed = UpdRd16(p + o + 12);
        const WORD nId = UpdRd16(p + o + 14);
        if (nNamed != 0) return false;                         // strict: ids only
        long oPick = -1;
        for (WORD i = 0; i < nId; i++)
        {
            const long oEnt = o + 16 + (long)i * 8;
            if ((size_t)oEnt + 8 > cb) return false;
            if (lvl == 0 && UpdRd32(p + oEnt) != 16) continue; // RT_VERSION
            oPick = oEnt;
            break;
        }
        if (oPick < 0) return false;
        const DWORD offEnt = UpdRd32(p + oPick + 4);
        if (lvl < 2)
        {
            if (!(offEnt & 0x80000000u)) return false;         // must be a subdirectory
            rva = rvaRsrc + (offEnt & 0x7FFFFFFFu);
        }
        else
        {
            if (offEnt & 0x80000000u) return false;            // must be a leaf
            rva = rvaRsrc + offEnt;            // leaf: offset from the .rsrc base too
        }
    }

    // Leaf: IMAGE_RESOURCE_DATA_ENTRY — OffsetToData + Size.
    const long oLeaf = UpdRvaToOff(sec, nSec, rva);
    if (oLeaf < 0 || (size_t)oLeaf + 8 > cb) return false;
    const DWORD rvaData = UpdRd32(p + oLeaf);
    const DWORD cbData = UpdRd32(p + oLeaf + 4);
    const long oData = UpdRvaToOff(sec, nSec, rvaData);
    if (oData < 0 || cbData < 40 || (size_t)oData + cbData > cb) return false;

    // VS_VERSIONINFO: wLength, wValueLength, wType, L"VS_VERSION_INFO" (15
    // chars + NUL), then the value aligned to 4 — offset 40. Tolerate a
    // non-canonical pad by scanning a bounded window for the signature.
    const BYTE* v = p + oData;
    const WORD wLen = UpdRd16(v);
    const WORD wValLen = UpdRd16(v + 2);
    if (wValLen < 52 || wLen < wValLen || (DWORD)wLen > cbData) return false;
    long oSig = -1;
    for (long o = 38; o + 4 <= wLen && o <= 56; o += 2)   // every 2-byte pad: 40 is canonical
    {
        if (UpdRd32(v + o) == 0xFEEF04BDu) { oSig = o; break; }
    }
    if (oSig < 0) return false;
    // 18.16 FIX: the signature scan only proved oSig + 4 <= wLen — the quad
    // below reads v + oSig + 8..15. A malformed remote member (the server's
    // ZIP is mistake/attacker-controlled) with a late signature in the
    // tolerated pad window read past the malloc'ed buffer. Demand the full
    // FIXEDFILEINFO (16 bytes past the signature) before taking the quad.
    if (oSig + 16 > (long)wLen) return false;
    // VS_FIXEDFILEINFO: signature, struct version, then dwFileVersionMS/LS.
    *pqVer = ((ULONGLONG)UpdRd32(v + oSig + 8) << 32) | UpdRd32(v + oSig + 12);

    // The ProductVersion string lives in the StringFileInfo that follows the
    // fixed value. Bounded scan of the blob: the key, its NUL + pad, then the
    // value up to its NUL.
    if (pszText != nullptr && cchText > 0)
    {
        const WCHAR* const pszBlob = (const WCHAR*)v;
        const int cchBlob = (int)(wLen / 2);
        int i = 0;
        while (i + 14 < cchBlob &&
               (pszBlob[i] != L'P' || wcsncmp(pszBlob + i, L"ProductVersion", 14) != 0))
            i++;
        if (i + 14 < cchBlob)
        {
            int j = i + 14;
            while (j < cchBlob && pszBlob[j] == L'\0') j++;       // key NUL + 32-bit pad
            int k = 0;
            while (j + k < cchBlob && k < cchText - 1 && pszBlob[j + k] != L'\0') k++;
            if (k > 0)
                lstrcpynW(pszText, pszBlob + j, k + 1);
        }
        if (pszText[0] == L'\0')                                  // no string: quad fallback
            UpdVerText(*pqVer, pszText, cchText);
    }
    return true;
}

// Quad fallback for the display text when the ProductVersion string is
// missing: the identity's two high words (FILEVERSION 17,0,12,0 → "17.12").
static void UpdVerText(ULONGLONG qVer, WCHAR* psz, int cch)
{
    wnsprintfW(psz, cch, L"%u.%u",
               (unsigned)HIWORD((DWORD)(qVer >> 32)),
               (unsigned)HIWORD((DWORD)qVer));
}

// The running EXE's version: one whole-file read on the worker (the packed
// binary is ~1.3 MB) and the in-memory parse. 256 MB ceiling: a broken
// GetModuleFileName result is refused, never slurped.
static bool UpdLocalVer(ULONGLONG* pqVer)
{
    *pqVer = 0;
    if (s_upd.szExe[0] == L'\0') return false;
    HANDLE h = CreateFileW(s_upd.szExe, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li = {};
    bool bOk = false;
    if (GetFileSizeEx(h, &li) && li.QuadPart > 0 && li.QuadPart <= 256 * 1024 * 1024)
    {
        const size_t cb = (size_t)li.QuadPart;
        BYTE* p = (BYTE*)malloc(cb);
        if (p != nullptr)
        {
            DWORD cbRead = 0;
            if (ReadFile(h, p, (DWORD)cb, &cbRead, nullptr) && cbRead == cb)
                bOk = UpdVerFromMem(p, cb, pqVer, nullptr, 0);   // the quad only: no text needed
            free(p);
        }
    }
    CloseHandle(h);
    return bOk;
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
            const DWORD e_lfanew = UpdRd32(off);
            if (e_lfanew >= 0x40 && e_lfanew < 0x1000)
            {
                li.QuadPart = e_lfanew;
                if (SetFilePointerEx(h, li, nullptr, FILE_BEGIN))
                {
                    BYTE pe[6];
                    if (ReadFile(h, pe, 6, &cb, nullptr) && cb == 6 &&
                        pe[0] == 0x50 && pe[1] == 0x45 && pe[2] == 0x00 && pe[3] == 0x00)
                    {
                        bOk = (UpdRd16(pe + 4) == UpdWantMachine());
                    }
                }
            }
        }
    }
    CloseHandle(h);
    return bOk;
}

// Index of this architecture's EXE inside the archive, or -1.
static int UpdFindMember(ZipArc* z)
{
    const char* const pszWant = UpdMemberName();
    const unsigned n = ZipCount(z);
    for (unsigned i = 0; i < n; i++)
    {
        char name[48];
        ZipEntryStat(z, i, name, sizeof(name), nullptr, nullptr, nullptr);
        if (lstrcmpiA(name, pszWant) == 0) return (int)i;
    }
    return -1;
}

// ============================================================================================
// B2: download the whole ZIP, extract this architecture's EXE with our own
// engine, verify its embedded version is STRICTLY NEWER than the running one,
// then stage it ATOMICALLY: write .tmp -> flush -> PE check -> rename .new.
// A stale repo ZIP can never roll a newer build back, and a crash at any
// point leaves at worst a .tmp.
// ============================================================================================
// Extract member i, version-guard it and stage it atomically. false = nothing staged
// (pszMsg already says why).
static bool UpdStageMember(ZipArc* z, unsigned i, WCHAR* pszMsg, int cchMsg)
{
    ULONGLONG qLocVer = 0;
    const bool bHaveLoc = UpdLocalVer(&qLocVer);

    size_t cbOut = 0;
    BYTE* pEx = ZipExtract(z, i, kUpdDownloadCap, &cbOut, nullptr);   // new[] on success
    if (pEx == nullptr)
    {
        lstrcpynW(pszMsg, L"Extracting the new EXE failed.", cchMsg);
        return false;
    }

    // 17.13: the version guard — stage only a strictly newer build. The
    // check already gated the offer, but the repo can change between the
    // two phases; a rollback is refused here with the version stated.
    ULONGLONG qRemVer = 0;
    WCHAR szVer[32];
    if (!UpdVerFromMem(pEx, cbOut, &qRemVer, szVer, (int)_countof(szVer)))
    {
        delete[] pEx;
        lstrcpynW(pszMsg, L"Could not read the server's EXE version.", cchMsg);
        return false;
    }
    if (!bHaveLoc || qRemVer <= qLocVer)
    {
        delete[] pEx;
        lstrcpynW(pszMsg, L"The server's EXE (%s) is not newer than the running version.", cchMsg);
        lstrcpynW(g_szUpdVer, szVer, (int)_countof(g_szUpdVer));
        return false;
    }

    // .tmp, CREATE_ALWAYS (a leftover from an aborted run is overwritten).
    HANDLE h = CreateFileW(s_upd.szTmp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
    {
        delete[] pEx;
        lstrcpynW(pszMsg, L"Cannot create the staging file (read-only directory?).", cchMsg);
        return false;
    }
    DWORD cbW = 0;
    const BOOL bW = WriteFile(h, pEx, (DWORD)cbOut, &cbW, nullptr);
    // 18.16 FIX: the module contract ("written to .tmp, flushed, never a half
    // .new") only holds when the flush SUCCEEDS — the ignored return renamed a
    // possibly-unflushed .tmp over the running EXE on a failing volume.
    const BOOL bF = (bW && cbW == cbOut) ? FlushFileBuffers(h) : FALSE;
    CloseHandle(h);
    delete[] pEx;
    if (!bW || cbW != cbOut || !bF)
    {
        DeleteFileW(s_upd.szTmp);
        // 18.17 FIX: name the actual failure — a short/failed WRITE never ran
        // the flush, so bF is FALSE for it too and the old ternary reported a
        // flush failure for a write failure.
        lstrcpynW(pszMsg, (bW && cbW == cbOut) ? L"Flushing the staging file failed (the bytes are not on disk)." : L"Writing the staging file failed.", cchMsg);
        return false;
    }

    if (!UpdPeMachineOk(s_upd.szTmp))
    {
        DeleteFileW(s_upd.szTmp);
        lstrcpynW(pszMsg, L"The downloaded EXE does not match this architecture.", cchMsg);
        return false;
    }

    // Atomically promote: .tmp -> .new. A .new is only ever complete and
    // validated; a concurrent reader (the swap on another start) sees
    // either the old .new or the new one, never a torn file.
    if (!MoveFileExW(s_upd.szTmp, s_upd.szNew, MOVEFILE_REPLACE_EXISTING))
    {
        DeleteFileW(s_upd.szTmp);
        lstrcpynW(pszMsg, L"Could not stage the update (file in use?).", cchMsg);
        return false;
    }

    lstrcpynW(pszMsg, L"New version %s downloaded. It is applied the next time 4More starts.", cchMsg);
    lstrcpynW(g_szUpdVer, szVer, (int)_countof(g_szUpdVer));
    return true;
}

static bool UpdDownloadAndStage(WCHAR* pszMsg, int cchMsg)
{
    lstrcpynW(pszMsg, L"Download failed (offline or server error).", cchMsg);

    UpdSession sess;
    BYTE* pZip = nullptr;
    DWORD cbZip = 0;
    if (!sess.Open() ||
        UpdFetch(sess.h, kUpdDownloadCap, &pZip, &cbZip) == 0 ||
        pZip == nullptr)
        return false;                          // the message above stands

    // Open with OUR engine, own=1: on every failure path ZipOpenMem frees the
    // buffer itself (MemFree); on success ZipClose does. Either way it is
    // miniz's after this call — never freed here.
    // 17.16: pZErr was write-only (ZipOpenMem accepts nullptr for pErr).
    ZipArc* z = ZipOpenMem(pZip, (size_t)cbZip, 1, nullptr);
    if (z == nullptr)
    {
        lstrcpynW(pszMsg, L"The downloaded file is not a valid ZIP archive.", cchMsg);
        return false;
    }

    lstrcpynW(pszMsg, L"This architecture's EXE was not found in the ZIP.", cchMsg);
    const int iMember = UpdFindMember(z);
    const bool bStaged = (iMember >= 0) && UpdStageMember(z, (unsigned)iMember, pszMsg, cchMsg);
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
    bool bAnswered = false;                    // the server answered (HTTP 200)
    bool bOfferDownload = false;               // manual + remote newer: UI thread prompts

    // ---- Phase 1: the running EXE's embedded version (offline-safe) ---------
    ULONGLONG qLocVer = 0;
    const bool bHaveLocal = UpdLocalVer(&qLocVer);

    // ---- Phase 2: the ZIP with the remote member -----------------------------
    UpdSession sess;
    BYTE* pZip = nullptr;
    DWORD cbZip = 0;
    DWORD dwSt = 0;
    if (sess.Open())
        dwSt = UpdFetch(sess.h, kUpdCheckCap, &pZip, &cbZip);

    if (dwSt == 0 || pZip == nullptr)
    {
        // Manual only: auto checks stay silent on network failure.
        if (bManual)
            lstrcpynW(g_szUpdResult, L"Check failed (offline or server error).",
                      _countof(g_szUpdResult));
    }
    else
    {
        bAnswered = true;                      // a real HTTP 200: the throttle may burn
        // The fetch buffer belongs to miniz from here on (own=1 frees it on
        // failure; ZipClose frees it on success) — never freed by this code.
        // 17.16: pZErr was write-only (ZipOpenMem accepts nullptr for pErr).
        ZipArc* z = ZipOpenMem(pZip, (size_t)cbZip, 1, nullptr);
        if (z == nullptr)
        {
            lstrcpynW(g_szUpdResult, L"Could not read the server's ZIP.", _countof(g_szUpdResult));
        }
        else
        {
            ULONGLONG qRemVer = 0;
            WCHAR szVer[32] = L"";
            bool bHaveRemote = false;
            const int iMember = UpdFindMember(z);
            const bool bMemberSeen = (iMember >= 0);
            if (bMemberSeen)
            {
                size_t cbOut = 0;
                BYTE* pEx = ZipExtract(z, (unsigned)iMember, kUpdCheckCap, &cbOut, nullptr);   // new[] on success
                if (pEx != nullptr)
                {
                    bHaveRemote = UpdVerFromMem(pEx, cbOut, &qRemVer, szVer, (int)_countof(szVer));
                    delete[] pEx;
                }
            }
            ZipClose(z);

            if (!bHaveRemote)
            {
                lstrcpynW(g_szUpdResult,
                          bMemberSeen ? L"Could not read the server's EXE version."
                                      : L"This architecture's EXE was not found in the ZIP.",
                          _countof(g_szUpdResult));
            }
            else if (!bHaveLocal)
            {
                lstrcpynW(g_szUpdResult, L"Cannot read the running EXE's version.",
                          _countof(g_szUpdResult));
            }
            else if (qRemVer <= qLocVer)
            {
                lstrcpynW(g_szUpdResult, L"Your 4More is up to date.", _countof(g_szUpdResult));
            }
            else
            {
                lstrcpynW(g_szUpdVer, szVer, _countof(g_szUpdVer));   // szVer: ProductVersion string
                if (bManual)
                {
                    // Do NOT MessageBox from the worker thread — post the
                    // distinct flag; the UI thread prompts and, on Yes,
                    // starts the download on a fresh worker.
                    bOfferDownload = true;
                    lstrcpynW(g_szUpdResult, L"A new version is available: %s.",
                              _countof(g_szUpdResult));
                }
                else
                {
                    lstrcpynW(g_szUpdResult,
                              L"A new version is available: %s (Help > Check for New Version).",
                              _countof(g_szUpdResult));
                }
            }
        }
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
    g_szUpdVer[0] = L'\0';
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
    g_szUpdVer[0] = L'\0';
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
void UpdApplyStaged(void)
{
    if (!UpdInitPaths()) return;
    if (GetFileAttributesW(s_upd.szNew) == INVALID_FILE_ATTRIBUTES)
        return;                                // nothing staged — the normal case
    if (!UpdPeMachineOk(s_upd.szNew))
    {
        DeleteFileW(s_upd.szNew);              // corrupt while parked: drop it
        return;
    }

    DeleteFileW(s_upd.szOld);                  // retire the previous update's leftover
    DeleteFileW(s_upd.szTmp);                  // and an aborted download, if any

    // Current -> .old, staged -> current. If the second rename fails (AV
    // holding the fresh file), the original goes back and this start keeps
    // the old version.
    if (!MoveFileExW(s_upd.szExe, s_upd.szOld, 0))
        return;
    if (!MoveFileExW(s_upd.szNew, s_upd.szExe, 0))
    {
        MoveFileExW(s_upd.szOld, s_upd.szExe, 0);               // restore
        return;
    }
    s_upd.bSwapped = true;
}

bool UpdSwappedThisStart(void)
{
    return s_upd.bSwapped;
}
