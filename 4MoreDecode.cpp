// ============================================================================================
// 4MoreDecode.cpp — 15.00. The whole feature set in one translation unit (the host adds
// exactly two files: this and 4MoreDecode.h). Three halves: the Enter/Space content
// decode (detection + decoders + the chain state machine), the View > Encoding submenu,
// and the four table-backed pages Windows cannot convert.
//
// 18.24: the chain grows its MENUS (Edit > Decode). DecApplyFormat forces one
// format's decoder over whatever the chain is showing (the pick IS the verdict —
// no detection pass, same capture/layer/wrap rules), DecRewind hands the
// original bytes back. Both share the fingerprint, the layer storage and the
// 6-layer cap with DecStep, so the Enter key and the menu can interleave
// freely on one document.
//
// Revision notes over the first 15.00 cut (the review pass):
//   FIXED   the chain identified its document by pointer compare; the Windows heap can
//           hand back the SAME address for a new file (same-size block reuse), which
//           resurrected a stale chain. Identity is now a content fingerprint
//           (FNV-1a over head+tail+middle+size) plus an explicit DecResetDoc() on the
//           main load path — no stale chain can survive any document swap.
//   REMOVED dead code: a leftover empty statement and an unused ScoreOf helper in
//           DetectBase64/DecDetect, DECFMT_COUNT, the unused EncCpShortName API, a
//           never-taken uu fallback inside DecXx, a separator index past the last menu
//           entry, and the DecDoc/DecNotifyInstalled surface (the state is module-owned
//           now — the host keeps no handle).
//   SIMPLIFIED one Base64 decoder for both alphabets (detection still names them
//           apart), one CatCpW without the never-used name part, stateless
//           DecStep/DecChainText signatures.
//   OPTIMIZED the per-character alphabet scans are 256-entry lookup tables now
//           (kDecB64/kDecHex/kDecXx — branch-free on x86/x64/ARM64), and
//           EncUpdateMenuChecks skips repeated identical selections instead of
//           touching 200+ menu items on every UpdateViewMenu.
//
// Detection heuristics (the confidence order — a file saying "begin 644" IS uuencode,
// no Base64 ambiguity ever reaches that file):
//   90  PEM:   first non-empty line ^-----BEGIN x+-----$, a ^-----END line, B64 body
//   90  yEnc:  first non-empty line ^=ybegin, a ^=yend line exists
//   90  uu/xx: ^begin [0-7]{3,4} name + >= 2 body lines whose length char fits the
//              line size, all chars inside the alphabet (xx tried when uu fails)
//   90  A85:   framed <~ ... ~>, body inside '!'..'u' / 'z'
//   65  Hex:   >= 8 chars, even count, ONLY [0-9A-Fa-f] after stripping CR/LF/TAB/SPC, with
//              at least one digit AND one letter
//              (outranks Base64: an all-hex-digit string is likelier a dump than B64)
//   60  B64:   >= 8 chars after stripping whitespace, all inside the alphabet, '=' only
//              at the end (<= 2), padding or a digit/symbol present (a bare word is not
//              Base64); '-'/'_' present => Base64URL
//   55  QP:    >= 2 meaningful '=' (valid =XX pairs or soft breaks) and they are >= 50%
//              of all '=' characters (guard: "x=y" text must not match)
//   50  Pct:   >= 2 valid %HH escapes, >= 50% of all '%', raw blanks <= 1/16 of the text
// Binary guard: a NUL in the first 1 KB ends detection — every format here is text.
// ============================================================================================
#include <windows.h>
#include <string.h>
#include "4MoreDecode.h"

// ============================================================================================
// 256-entry decode tables. Generated once, kept as literals: no per-character branches,
// no lazy init (the search worker threads hit these paths too), same speed everywhere.
// ============================================================================================
static const signed char kDecB64[256] =     // std alphabet (+ /) and URL (- _) share 62/63
{
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  62,  -1,  62,  -1,  63,
     52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,   0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,
     15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  -1,  -1,  -1,  -1,  63,
     -1,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,
     41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
};
static const signed char kDecHex[256] =
{
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
      0,   1,   2,   3,   4,   5,   6,   7,   8,   9,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  10,  11,  12,  13,  14,  15,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  10,  11,  12,  13,  14,  15,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
};
static const signed char kDecXx[256] =      // the xxencode alphabet; '`' = 0 (padding)
{
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,   0,  -1,   1,  -1,  -1,
      2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,
     27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  -1,  -1,  -1,  -1,  -1,
      0,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  51,  52,
     53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
     -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,  -1,
};

// ============================================================================================
// The table-backed pages (Windows installs no Mac and no EBCDIC pages, so
// MultiByteToWideChar rejects them). One byte -> one UTF-16 unit; 4More's own EBCDIC
// convention: NUL stays NUL, every other control cell reads U+FFFD (no CR/LF survives
// an EBCDIC decode — exactly the rule the built-in g_EbcdicTable has always had, and
// kCp037 IS that table byte for byte, asserted at generation). Mac Roman keeps its real
// HT/LF/CR (a classic Mac text file breaks on CR). Encoding = EncEncodeChar, linear scan.
// ============================================================================================
static const unsigned short kCp037[256] =   // == the built-in g_EbcdicTable (asserted at generation)
{
    0x0000, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0x0020, 0x00A0, 0x00E2, 0x00E4, 0x00E0, 0x00E1, 0x00E3, 0x00E5, 0x00E7, 0x00F1, 0x00A2, 0x002E, 0x003C, 0x0028, 0x002B, 0x007C,
    0x0026, 0x00E9, 0x00EA, 0x00EB, 0x00E8, 0x00ED, 0x00EE, 0x00EF, 0x00EC, 0x00DF, 0x0021, 0x0024, 0x002A, 0x0029, 0x003B, 0x00AC,
    0x002D, 0x002F, 0x00C2, 0x00C4, 0x00C0, 0x00C1, 0x00C3, 0x00C5, 0x00C7, 0x00D1, 0x00A6, 0x002C, 0x0025, 0x005F, 0x003E, 0x003F,
    0x00F8, 0x00C9, 0x00CA, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x0060, 0x003A, 0x0023, 0x0040, 0x0027, 0x003D, 0x0022,
    0x00D8, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x00AB, 0x00BB, 0x00F0, 0x00FD, 0x00FE, 0x00B1,
    0x00B0, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F, 0x0070, 0x0071, 0x0072, 0x00AA, 0x00BA, 0x00E6, 0x00B8, 0x00C6, 0x00A4,
    0x00B5, 0x007E, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x00A1, 0x00BF, 0x00D0, 0x00DD, 0x00DE, 0x00AE,
    0x005E, 0x00A3, 0x00A5, 0x00B7, 0x00A9, 0x00A7, 0x00B6, 0x00BC, 0x00BD, 0x00BE, 0x005B, 0x005D, 0x00AF, 0x00A8, 0x00B4, 0x00D7,
    0x007B, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x00AD, 0x00F4, 0x00F6, 0x00F2, 0x00F3, 0x00F5,
    0x007D, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F, 0x0050, 0x0051, 0x0052, 0x00B9, 0x00FB, 0x00FC, 0x00F9, 0x00FA, 0x00FF,
    0x005C, 0x00F7, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x00B2, 0x00D4, 0x00D6, 0x00D2, 0x00D3, 0x00D5,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x00B3, 0x00DB, 0x00DC, 0x00D9, 0x00DA, 0xFFFD,
};

static const unsigned short kCp500[256] =   // EBCDIC 500 (internacional / Latin-1)
{
    0x0000, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0x0020, 0x00A0, 0x00E2, 0x00E4, 0x00E0, 0x00E1, 0x00E3, 0x00E5, 0x00E7, 0x00F1, 0x005B, 0x002E, 0x003C, 0x0028, 0x002B, 0x0021,
    0x0026, 0x00E9, 0x00EA, 0x00EB, 0x00E8, 0x00ED, 0x00EE, 0x00EF, 0x00EC, 0x00DF, 0x005D, 0x0024, 0x002A, 0x0029, 0x003B, 0x005E,
    0x002D, 0x002F, 0x00C2, 0x00C4, 0x00C0, 0x00C1, 0x00C3, 0x00C5, 0x00C7, 0x00D1, 0x00A6, 0x002C, 0x0025, 0x005F, 0x003E, 0x003F,
    0x00F8, 0x00C9, 0x00CA, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x0060, 0x003A, 0x0023, 0x0040, 0x0027, 0x003D, 0x0022,
    0x00D8, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x00AB, 0x00BB, 0x00F0, 0x00FD, 0x00FE, 0x00B1,
    0x00B0, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F, 0x0070, 0x0071, 0x0072, 0x00AA, 0x00BA, 0x00E6, 0x00B8, 0x00C6, 0x00A4,
    0x00B5, 0x007E, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x00A1, 0x00BF, 0x00D0, 0x00DD, 0x00DE, 0x00AE,
    0x00A2, 0x00A3, 0x00A5, 0x00B7, 0x00A9, 0x00A7, 0x00B6, 0x00BC, 0x00BD, 0x00BE, 0x00AC, 0x007C, 0x00AF, 0x00A8, 0x00B4, 0x00D7,
    0x007B, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x00AD, 0x00F4, 0x00F6, 0x00F2, 0x00F3, 0x00F5,
    0x007D, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F, 0x0050, 0x0051, 0x0052, 0x00B9, 0x00FB, 0x00FC, 0x00F9, 0x00FA, 0x00FF,
    0x005C, 0x00F7, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x00B2, 0x00D4, 0x00D6, 0x00D2, 0x00D3, 0x00D5,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x00B3, 0x00DB, 0x00DC, 0x00D9, 0x00DA, 0xFFFD,
};

static const unsigned short kCp1047[256] =  // EBCDIC 1047 (OpenSystems / AIX)
{
    0x0000, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0x0020, 0x00A0, 0x00E2, 0x00E4, 0x00E0, 0x00E1, 0x00E3, 0x00E5, 0x00E7, 0x00F1, 0x00A2, 0x002E, 0x003C, 0x0028, 0x002B, 0x007C,
    0x0026, 0x00E9, 0x00EA, 0x00EB, 0x00E8, 0x00ED, 0x00EE, 0x00EF, 0x00EC, 0x00DF, 0x0021, 0x0024, 0x002A, 0x0029, 0x003B, 0x005E,
    0x002D, 0x002F, 0x00C2, 0x00C4, 0x00C0, 0x00C1, 0x00C3, 0x00C5, 0x00C7, 0x00D1, 0x00A6, 0x002C, 0x0025, 0x005F, 0x003E, 0x003F,
    0x00F8, 0x00C9, 0x00CA, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x0060, 0x003A, 0x0023, 0x0040, 0x0027, 0x003D, 0x0022,
    0x00D8, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x00AB, 0x00BB, 0x00F0, 0x00FD, 0x00FE, 0x00B1,
    0x00B0, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F, 0x0070, 0x0071, 0x0072, 0x00AA, 0x00BA, 0x00E6, 0x00B8, 0x00C6, 0x00A4,
    0x00B5, 0x007E, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x00A1, 0x00BF, 0x00D0, 0x005B, 0x00DE, 0x00AE,
    0x00AC, 0x00A3, 0x00A5, 0x00B7, 0x00A9, 0x00A7, 0x00B6, 0x00BC, 0x00BD, 0x00BE, 0x00DD, 0x00A8, 0x00AF, 0x005D, 0x00B4, 0x00D7,
    0x007B, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x00AD, 0x00F4, 0x00F6, 0x00F2, 0x00F3, 0x00F5,
    0x007D, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F, 0x0050, 0x0051, 0x0052, 0x00B9, 0x00FB, 0x00FC, 0x00F9, 0x00FA, 0x00FF,
    0x005C, 0x00F7, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x00B2, 0x00D4, 0x00D6, 0x00D2, 0x00D3, 0x00D5,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x00B3, 0x00DB, 0x00DC, 0x00D9, 0x00DA, 0xFFFD,
};

static const unsigned short kMacRoman[256] =   // Mac Roman (CP10000, keeps CR/LF/HT)
{
    0x0000, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0x0009, 0x000A, 0xFFFD, 0xFFFD, 0x000D, 0xFFFD, 0xFFFD,
    0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD, 0xFFFD,
    0x0020, 0x0021, 0x0022, 0x0023, 0x0024, 0x0025, 0x0026, 0x0027, 0x0028, 0x0029, 0x002A, 0x002B, 0x002C, 0x002D, 0x002E, 0x002F,
    0x0030, 0x0031, 0x0032, 0x0033, 0x0034, 0x0035, 0x0036, 0x0037, 0x0038, 0x0039, 0x003A, 0x003B, 0x003C, 0x003D, 0x003E, 0x003F,
    0x0040, 0x0041, 0x0042, 0x0043, 0x0044, 0x0045, 0x0046, 0x0047, 0x0048, 0x0049, 0x004A, 0x004B, 0x004C, 0x004D, 0x004E, 0x004F,
    0x0050, 0x0051, 0x0052, 0x0053, 0x0054, 0x0055, 0x0056, 0x0057, 0x0058, 0x0059, 0x005A, 0x005B, 0x005C, 0x005D, 0x005E, 0x005F,
    0x0060, 0x0061, 0x0062, 0x0063, 0x0064, 0x0065, 0x0066, 0x0067, 0x0068, 0x0069, 0x006A, 0x006B, 0x006C, 0x006D, 0x006E, 0x006F,
    0x0070, 0x0071, 0x0072, 0x0073, 0x0074, 0x0075, 0x0076, 0x0077, 0x0078, 0x0079, 0x007A, 0x007B, 0x007C, 0x007D, 0x007E, 0xFFFD,
    0x00C4, 0x00C5, 0x00C7, 0x00C9, 0x00D1, 0x00D6, 0x00DC, 0x00E1, 0x00E0, 0x00E2, 0x00E4, 0x00E3, 0x00E5, 0x00E7, 0x00E9, 0x00E8,
    0x00EA, 0x00EB, 0x00ED, 0x00EC, 0x00EE, 0x00EF, 0x00F1, 0x00F3, 0x00F2, 0x00F4, 0x00F6, 0x00F5, 0x00FA, 0x00F9, 0x00FB, 0x00FC,
    0x2020, 0x00B0, 0x00A2, 0x00A3, 0x00A7, 0x2022, 0x00B6, 0x00DF, 0x00AE, 0x00A9, 0x2122, 0x00B4, 0x00A8, 0x2260, 0x00C6, 0x00D8,
    0x221E, 0x00B1, 0x2264, 0x2265, 0x00A5, 0x00B5, 0x2202, 0x2211, 0x220F, 0x03C0, 0x222B, 0x00AA, 0x00BA, 0x03A9, 0x00E6, 0x00F8,
    0x00BF, 0x00A1, 0x00AC, 0x221A, 0x0192, 0x2248, 0x2206, 0x00AB, 0x00BB, 0x2026, 0x00A0, 0x00C0, 0x00C3, 0x00D5, 0x0152, 0x0153,
    0x2013, 0x2014, 0x201C, 0x201D, 0x2018, 0x2019, 0x00F7, 0x25CA, 0x00FF, 0x0178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02,
    0x2021, 0x00B7, 0x201A, 0x201E, 0x2030, 0x00C2, 0x00CA, 0x00C1, 0x00CB, 0x00C8, 0x00CD, 0x00CE, 0x00CF, 0x00CC, 0x00D3, 0x00D4,
    0xF8FF, 0x00D2, 0x00DA, 0x00DB, 0x00D9, 0x0131, 0x02C6, 0x02DC, 0x00AF, 0x02D8, 0x02D9, 0x02DA, 0x00B8, 0x02DD, 0x02DB, 0x02C7,
};

const unsigned short* EncTableOf(unsigned cp)
{
    switch (cp)
    {
    case 37:           return kCp037;
    case 500:          return kCp500;
    case 1047:         return kCp1047;
    case ENC_MAC_ROMAN: return kMacRoman;
    default:           return nullptr;
    }
}

// inverse: the byte that decodes to wch (first hit wins), like WideCharToMultiByte's
// "no default" mode. Linear over 256 — pattern length is small, called per character.
bool EncEncodeChar(unsigned cp, unsigned short wch, unsigned char* pb)
{
    if (pb == nullptr) return false;
    const unsigned short* t = EncTableOf(cp);
    if (t == nullptr) return false;
    for (int k = 0; k < 256; k++)
    {
        if (t[k] == wch) { *pb = (unsigned char)k; return true; }
    }
    return false;
}

// ============================================================================================
// small helpers
// ============================================================================================
static bool IsWs(unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static bool IsB64Char(unsigned char c)      // standard alphabet (detection only)
{
    // kDecB64 maps both alphabets; exclude the URL-only symbols.
    return kDecB64[c] >= 0 && c != '-' && c != '_';
}
static bool IsB64UrlChar(unsigned char c)   // JWT / URL-safe alphabet (detection only)
{
    return kDecB64[c] >= 0 && c != '+' && c != '/';
}

static bool StartsWith(const unsigned char* p, size_t n, const char* psz)
{
    for (size_t k = 0; psz[k] != '\0'; k++)
    {
        if (k >= n || p[k] != (unsigned char)psz[k]) return false;
    }
    return true;
}

// Walks the buffer line by line (accepts \r\n, lone \n, lone \r). pLine/len get each
// line WITHOUT its terminator; returns false when the buffer is exhausted.
class DecLines
{
public:
    DecLines(const unsigned char* p, size_t n) : m_p(p), m_n(n), m_i(0) {}
    bool Next(const unsigned char** ppLine, size_t* pn)
    {
        if (m_i >= m_n) return false;
        const size_t s = m_i;
        while (m_i < m_n && m_p[m_i] != '\n' && m_p[m_i] != '\r') m_i++;
        const size_t len = m_i - s;
        if (m_i < m_n)
        {
            if (m_p[m_i] == '\r' && m_i + 1 < m_n && m_p[m_i + 1] == '\n') m_i += 2;
            else m_i += 1;
        }
        if (ppLine) *ppLine = m_p + s;
        if (pn) *pn = len;
        return true;                   // including empty lines: the caller filters
    }
private:
    const unsigned char* m_p;
    size_t m_n, m_i;
};

// ============================================================================================
// detection
// ============================================================================================
static int DetectPem(const unsigned char* p, size_t n)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    if (!ln.Next(&L, &cl) || cl < 14 || !StartsWith(L, cl, "-----BEGIN ")
        || L[cl - 1] != '-' || L[cl - 2] != '-' || L[cl - 3] != '-')
    {
        return DECFMT_NONE;
    }
    bool bEnd = false;
    size_t cchBody = 0;
    while (ln.Next(&L, &cl))
    {
        if (cl == 0) continue;
        if (StartsWith(L, cl, "-----END")) { bEnd = true; break; }
        for (size_t k = 0; k < cl; k++)
        {
            if (IsWs(L[k])) continue;
            if (!IsB64Char(L[k]) && L[k] != '=') return DECFMT_NONE;
            cchBody++;
        }
    }
    return (bEnd && cchBody >= 8) ? DECFMT_PEM : DECFMT_NONE;
}

static int DetectYenc(const unsigned char* p, size_t n)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    if (!ln.Next(&L, &cl) || cl < 8 || !StartsWith(L, cl, "=ybegin "))
    {
        return DECFMT_NONE;
    }
    // the trailer sits at the end: walk back over the last 16 KB for a "=yend" line
    size_t back = (n > 16384) ? n - 16384 : 0;
    size_t i = n;
    while (i > back)
    {
        size_t e = i;                  // end of the current line
        while (i > back && p[i - 1] != '\n' && p[i - 1] != '\r') i--;
        size_t s = i;
        size_t len = e - s;
        if (len >= 5 && StartsWith(p + s, len, "=yend")) return DECFMT_YENC;
        while (i > back && (p[i - 1] == '\n' || p[i - 1] == '\r')) i--;
        if (i == 0) break;
    }
    return DECFMT_NONE;
}

// one body line of a uu file: the byte count the line claims, or -1
static int UuLineLen(const unsigned char* L, size_t cl)
{
    if (cl < 1) return -1;
    const unsigned char c0 = L[0];
    int n = (c0 == '`') ? 0 : (int)c0 - 32;
    if (n < 0 || n > 63) return -1;
    const size_t want = (n > 0) ? (((size_t)n + 2) / 3) * 4 : 0;
    if (cl - 1 < want) return -1;
    for (size_t k = 1; k <= want; k++)
    {
        if (L[k] < 0x20 || L[k] > 0x60) return -1;  // ' ' .. '_' + '`' (partial-group padding)
    }
    return n;
}

// one body line of an xx file: the dual length-char spelling (table index first,
// the classic +32 as fallback), charset-checked through kDecXx, or -1
static int XxLineLen(const unsigned char* L, size_t cl)
{
    if (cl < 1) return -1;
    const unsigned char c0 = L[0];
    int n = kDecXx[c0];
    if (n < 0) return -1;
    size_t want = (n > 0) ? (((size_t)n + 2) / 3) * 4 : 0;
    if (cl - 1 < want) return -1;
    for (size_t k = 1; k <= want; k++)
    {
        if (kDecXx[L[k]] < 0) return -1;
    }
    return n;
}

// The first non-empty line must be "begin <3-4 octal digits> <name>"; then >= 2 body
// lines must validate (up to 40 are checked — big binaries all look alike).
static int DetectUuXx(const unsigned char* p, size_t n)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    while (ln.Next(&L, &cl) && cl == 0) { }
    if (cl < 11 || !StartsWith(L, cl, "begin ")) return DECFMT_NONE;
    size_t k = 6;
    size_t nDig = 0;
    while (k < cl && L[k] >= '0' && L[k] <= '7' && nDig < 4) { k++; nDig++; }
    if (nDig < 3 || k >= cl || L[k] != ' ' || k + 1 >= cl) return DECFMT_NONE;
    int cUu = 0, cXx = 0, cLines = 0;
    while (ln.Next(&L, &cl) && cLines < 40)
    {
        if (cl == 0) continue;
        if (cLines == 0 && StartsWith(L, cl, "table") && cl <= 8) { continue; }   // xx alphabet line
        if (StartsWith(L, cl, "end") && cl == 3) break;
        if (UuLineLen(L, cl) >= 0) cUu++;
        if (XxLineLen(L, cl) >= 0) cXx++;
        cLines++;
    }
    if (cLines < 2) return DECFMT_NONE;
    if (cUu == cLines) return DECFMT_UU;        // every line speaks uu
    if (cXx == cLines) return DECFMT_XX;        // every line speaks xx
    return DECFMT_NONE;
}

static int DetectA85(const unsigned char* p, size_t n)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    while (ln.Next(&L, &cl) && cl == 0) { }
    if (cl < 4 || L[0] != '<' || L[1] != '~') return DECFMT_NONE;
    // 18.32: ONE walk — the charset check used to be a SECOND full DecLines
    // pass over the whole buffer after this one had found the last non-empty
    // line. The last non-empty line must still end with "~>" (single-line
    // files included), and every line must be a85 charset / ws / z / frame.
    const unsigned char* pLast = L; size_t cLast = cl;
    size_t cch = 0;
    do
    {
        if (cl != 0)
        {
            pLast = L; cLast = cl;
            for (size_t k = 0; k < cl; k++)
            {
                const unsigned char c = L[k];
                if (IsWs(c)) continue;
                if (c == 'z' || (c >= '!' && c <= 'u')) { cch++; continue; }
                if (c == '<' || c == '~' || c == '>') continue;   // the frame chars
                return DECFMT_NONE;
            }
        }
    } while (ln.Next(&L, &cl));
    if (cLast < 2 || pLast[cLast - 2] != '~' || pLast[cLast - 1] != '>')
    {
        return DECFMT_NONE;
    }
    return (cch >= 5) ? DECFMT_ASCII85 : DECFMT_NONE;
}

// 18.32: the bounded detector sample, one spelling — it rode four detectors
// (hex, B64, QP, percent). DecDetect runs on every Enter/Space press.
static size_t DetectCap(size_t n)
{
    return (n > 4 * 1024 * 1024) ? 4 * 1024 * 1024 : n;
}

// 18.32: the two-hex-digit escape test, one spelling — it rode the QP and
// percent detectors and their decoders.
static bool DecHexPairAt(const unsigned char* p, size_t k, size_t n)
{
    return k + 2 < n && kDecHex[p[k + 1]] >= 0 && kDecHex[p[k + 2]] >= 0;
}

static int DetectHexPure(const unsigned char* p, size_t n)
{
    // 18.16 PERF: bounded 4 MB sample — the same cap DetectQuotedPrintable and
    // the percent detector already use. DecDetect runs on every Enter/Space
    // press; a 100 MB pure-hex document paid two extra whole-buffer O(n) walks
    // per keypress. The confidence semantics for realistic dumps are intact:
    // a >4 MB hex file that only STARTS failing beyond the sample was already
    // a marginal case (the whole file must be hex to decode anyway).
    const size_t cap = DetectCap(n);
    // 18.17 FIX: the odd-count verdict below must only run on a WHOLE scan —
    // where the cut lands is phase-dependent, so a valid >4 MB spaced dump
    // ("48 65 6C …", 2 digits + 1 space per byte) failed the parity test for
    // every third window size and Enter/Space silently stopped decoding it.
    const bool bTruncated = (cap < n);
    size_t cch = 0;
    bool bDigit = false, bLetter = false;
    for (size_t k = 0; k < cap; k++)
    {
        const unsigned char c = p[k];
        if (kDecHex[c] < 0)
        {
            if (IsWs(c)) continue;
            return DECFMT_NONE;
        }
        if (c <= '9') bDigit = true; else bLetter = true;
        cch++;
    }
    // a bare number ("20241211") or a word made of a-f letters is text, not a dump
    if (cch < 8 || !bDigit || !bLetter) return DECFMT_NONE;
    if (!bTruncated && (cch & 1) != 0) return DECFMT_NONE;
    return DECFMT_HEX;
}

static int DetectBase64(const unsigned char* p, size_t n)
{
    // 18.16 PERF: bounded 4 MB sample, like the sibling detectors above.
    const size_t cap = DetectCap(n);
    // 18.17 FIX: the quad-remainder verdicts below only hold on a WHOLE scan —
    // a cut count has an arbitrary phase, so a valid >4 MB unpadded Base64
    // document failed the (cch & 3) == 1 test one window in four. Padding
    // lives at the very end of the stream anyway (a truncated sample never
    // sees it), so the padding-completes-a-quad check is equally meaningless
    // on a cut.
    const bool bTruncated = (cap < n);
    size_t cch = 0, eq = 0;
    bool bUrl = false, bStd = false, bSym = false;
    for (size_t k = 0; k < cap; k++)
    {
        const unsigned char c = p[k];
        if (IsWs(c)) continue;
        if (c == '=') { eq++; cch++; continue; }
        if (eq > 0) return DECFMT_NONE;        // data after the padding
        if (IsB64Char(c)) bStd = true;
        else if (IsB64UrlChar(c)) bUrl = true;
        else return DECFMT_NONE;
        if (c < 'A' || (c > 'Z' && c < 'a') || c > 'z') bSym = true;     // a digit or + / - _
        cch++;
    }
    if (cch < 8 || eq > 2) return DECFMT_NONE;
    if (eq == 0 && !bSym) return DECFMT_NONE;  // unpadded and letters only: a word ("Presupuestos"), not Base64
    if (bUrl && bStd) return DECFMT_NONE;      // both alphabets => neither
    if (bTruncated) return bUrl ? DECFMT_BASE64URL : DECFMT_BASE64;
    if ((cch & 3) == 1) return DECFMT_NONE;    // impossible remainder
    if (eq > 0 && (cch & 3) != 0) return DECFMT_NONE;   // padding must complete a quad
    return bUrl ? DECFMT_BASE64URL : DECFMT_BASE64;
}

static int DetectQuotedPrintable(const unsigned char* p, size_t n)
{
    const size_t cap = DetectCap(n);   // bounded sample
    size_t eqTotal = 0, good = 0;
    for (const unsigned char* q = p; (q = (const unsigned char*)memchr(q, '=', (size_t)(p + cap - q))) != nullptr; q++)
    {
        const size_t k = (size_t)(q - p);
        eqTotal++;
        if (DecHexPairAt(p, k, cap)) { good++; q += 2; continue; }
        if (k + 1 < cap && p[k + 1] == '\r' && k + 2 < cap && p[k + 2] == '\n') { good++; q += 2; continue; }
        if (k + 1 < cap && p[k + 1] == '\n') { good++; q += 1; continue; }
        if (k + 1 >= cap) { good++; }          // '=' at the very end: a soft break
    }
    if (good >= 2 && good * 2 >= eqTotal) return DECFMT_QUOTEDPRINT;
    return DECFMT_NONE;
}

static int DetectPercent(const unsigned char* p, size_t n)
{
    const size_t cap = DetectCap(n);
    size_t total = 0, good = 0;
    for (const unsigned char* q = p; (q = (const unsigned char*)memchr(q, '%', (size_t)(p + cap - q))) != nullptr; q++)
    {
        const size_t k = (size_t)(q - p);
        total++;
            if (DecHexPairAt(p, k, cap)) { good++; q += 2; }
    }
    if (good < 2 || good * 2 < total) return DECFMT_NONE;
    // percent-encoded data has almost no raw blanks; prose that merely mentions "%20" does.
    // Cap blanks at 1/16 of the sample — stop as soon as the budget is exceeded.
    const size_t wsMax = cap / 16;
    size_t ws = 0;
    for (size_t k = 0; k < cap; k++)
    {
        const unsigned char c = p[k];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            if (++ws > wsMax) return DECFMT_NONE;
        }
    }
    return DECFMT_PERCENT;
}

// 18.32: the pScore out-param went — every caller passed nullptr since the
// 18.24 chain redesign; the confidence ladder lives in the comment below.
int DecDetect(const unsigned char* p, size_t n)
{
    if (p == nullptr || n < 8) return DECFMT_NONE;
    // binary guard: none of these formats carries a NUL
    const size_t binCheck = (n < 1024) ? n : 1024;
    for (size_t k = 0; k < binCheck; k++)
    {
        if (p[k] == 0) return DECFMT_NONE;
    }
    // header-certain family — a matching header wins outright
    int f;
    f = DetectPem(p, n);        if (f != DECFMT_NONE) return f;
    f = DetectYenc(p, n);       if (f != DECFMT_NONE) return f;
    f = DetectUuXx(p, n);       if (f != DECFMT_NONE) return f;
    f = DetectA85(p, n);        if (f != DECFMT_NONE) return f;
    // heuristic family — hex outranks B64 on the all-hex-digits overlap
    f = DetectHexPure(p, n);    if (f != DECFMT_NONE) return f;
    f = DetectBase64(p, n);     if (f != DECFMT_NONE) return f;
    f = DetectQuotedPrintable(p, n); if (f != DECFMT_NONE) return f;
    f = DetectPercent(p, n);    if (f != DECFMT_NONE) return f;
    return DECFMT_NONE;
}

// ============================================================================================
// decoders
// ============================================================================================
static bool DecB64(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    unsigned val = 0;
    int bits = 0;
    size_t eq = 0;
    out.reserve(n - (n / 4));                           // ~3/4 of input for pure Base64
    for (size_t k = 0; k < n; k++)
    {
        const unsigned char c = p[k];
        if (c == '=') { eq++; continue; }               // padding (counted, ignored)
        if (IsWs(c)) continue;
        if (eq != 0) return false;                      // data after the padding
        const int v = kDecB64[c];                       // both alphabets in one table
        if (v < 0) return false;
        val = (val << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back((unsigned char)(val >> bits));
        }
    }
    return !out.empty() && eq <= 2;
}

static bool DecQuotedPrintable(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    for (size_t k = 0; k < n; k++)
    {
        if (p[k] == '=')
        {
            if (DecHexPairAt(p, k, n))
            {
                out.push_back((unsigned char)((kDecHex[p[k + 1]] << 4) | kDecHex[p[k + 2]]));
                k += 2;
                continue;
            }
            if (k + 1 < n && p[k + 1] == '\r' && k + 2 < n && p[k + 2] == '\n') { k += 2; continue; }   // soft break
            if (k + 1 < n && p[k + 1] == '\n') { k += 1; continue; }                                   // soft break
            if (k + 1 >= n) continue;                                                                  // trailing '='
            out.push_back('=');                       // invalid escape: literal (RFC 2045)
            continue;
        }
        out.push_back(p[k]);
    }
    return true;
}

static bool DecHex(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    int hi = -1;
    out.reserve(n / 2 + 1);
    for (size_t k = 0; k < n; k++)
    {
        const int v = kDecHex[p[k]];
        if (v < 0)
        {
            if (IsWs(p[k])) continue;
            return false;
        }
        if (hi < 0) hi = v;
        else { out.push_back((unsigned char)((hi << 4) | v)); hi = -1; }
    }
    return hi < 0 && !out.empty();
}

static bool DecPercent(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    out.reserve(n);                             // percent expands at most 1:1 for non-escapes
    for (size_t k = 0; k < n; k++)
    {
        if (p[k] == '%' && DecHexPairAt(p, k, n))
        {
            out.push_back((unsigned char)((kDecHex[p[k + 1]] << 4) | kDecHex[p[k + 2]]));
            k += 2;
            continue;
        }
        out.push_back(p[k]);
    }
    return true;
}

// uuencode and xxencode share the container (begin / body lines / end) and the
// 3-bytes-in-4-chars packing; only the alphabet differs (line length and charset
// were already validated by UuLineLen / XxLineLen).
static bool DecUx(const unsigned char* p, size_t n, bool bXx, std::vector<unsigned char>& out)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    bool bBegin = false;
    while (ln.Next(&L, &cl))
    {
        if (cl == 0) continue;
        if (!bBegin)
        {
            if (!StartsWith(L, cl, "begin ")) return false;
            bBegin = true;
            continue;
        }
        if (StartsWith(L, cl, "end")) break;
        if (StartsWith(L, cl, "table") && cl <= 8) continue;
        const int nWant = bXx ? XxLineLen(L, cl) : UuLineLen(L, cl);
        if (nWant <= 0) continue;                   // a stray line (mail headers) or the '`' terminator
        for (size_t g = 0; g * 3 < (size_t)nWant; g++)
        {
            int v[4];
            for (int k = 0; k < 4; k++)
            {
                const unsigned char c = L[1 + g * 4 + k];
                v[k] = bXx ? kDecXx[c] : ((c - 32) & 0x3F);
            }
            const size_t rest = (size_t)nWant - g * 3;
            out.push_back((unsigned char)((v[0] << 2) | (v[1] >> 4)));
            if (rest >= 2) out.push_back((unsigned char)(((v[1] & 0xF) << 4) | (v[2] >> 2)));
            if (rest >= 3) out.push_back((unsigned char)(((v[2] & 0x3) << 6) | v[3]));
        }
    }
    return bBegin && !out.empty();
}

static bool DecYenc(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    bool bBegin = false;
    while (ln.Next(&L, &cl))
    {
        if (cl == 0) continue;
        if (cl >= 5 && (StartsWith(L, cl, "=ybegin") || StartsWith(L, cl, "=ypart") || StartsWith(L, cl, "=yend")))
        {
            bBegin = true;                          // the =ybegin/=ypart/=yend control lines
            continue;
        }
        if (!bBegin) return false;                  // payload before the header: not yEnc
        for (size_t k = 0; k < cl; k++)
        {
            const unsigned char c = L[k];
            if (c == '=' && k + 1 < cl)
            {
                out.push_back((unsigned char)((L[k + 1] - 64 - 42) & 0xFF));   // escaped byte
                k++;
            }
            else
            {
                out.push_back((unsigned char)((c - 42) & 0xFF));
            }
        }
    }
    return bBegin && !out.empty();
}

static bool DecAscii85(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    size_t s = 0, e = n;
    // strip the frames — at most ONE "<~" head and ONE "~>" tail: '>' is itself a
    // legal body char (value 29), a blanket strip would eat a real final group
    if (n >= 2 && p[0] == '<' && p[1] == '~') s = 2;
    if (e - s >= 2 && p[e - 1] == '>' && p[e - 2] == '~') e -= 2;
    unsigned long long v = 0;
    int cch = 0;
    for (size_t k = s; k < e; k++)
    {
        const unsigned char c = p[k];
        if (IsWs(c)) continue;
        if (c == 'z')
        {
            if (cch != 0) return false;             // 'z' is legal only as a full group
            out.push_back(0); out.push_back(0); out.push_back(0); out.push_back(0);
            continue;
        }
        if (c < '!' || c > 'u') return false;
        v = v * 85 + (unsigned long long)(c - '!');
        cch++;
        if (cch == 5)
        {
            if (v > 0xFFFFFFFFULL) return false;
            out.push_back((unsigned char)(v >> 24));
            out.push_back((unsigned char)(v >> 16));
            out.push_back((unsigned char)(v >> 8));
            out.push_back((unsigned char)v);
            v = 0; cch = 0;
        }
    }
    if (cch >= 1 && cch <= 4)                        // final partial group: pad with 'u'
    {
        for (int k = cch; k < 5; k++) v = v * 85 + 84;
        if (v > 0xFFFFFFFFULL) return false;
        for (int k = 0; k < cch - 1; k++)
        {
            out.push_back((unsigned char)((v >> 24) & 0xFF));
            v <<= 8;
        }
        cch = 0;
    }
    return cch == 0 && !out.empty();
}

static bool DecPem(const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    DecLines ln(p, n);
    const unsigned char* L; size_t cl;
    // walk to the body (the caller's detection already validated the shape)
    while (ln.Next(&L, &cl))
    {
        if (StartsWith(L, cl, "-----BEGIN")) break;
    }
    std::vector<unsigned char> body;
    while (ln.Next(&L, &cl))
    {
        if (StartsWith(L, cl, "-----END")) break;
        body.insert(body.end(), L, L + cl);
    }
    return DecB64(body.data(), body.size(), out);
}

static bool DecDecode(int fmt, const unsigned char* p, size_t n, std::vector<unsigned char>& out)
{
    out.clear();
    if (p == nullptr) return false;
    switch (fmt)
    {
    case DECFMT_BASE64:      return DecB64(p, n, out);              // one decoder, both alphabets
    case DECFMT_BASE64URL:   return DecB64(p, n, out);
    case DECFMT_QUOTEDPRINT: return DecQuotedPrintable(p, n, out);
    case DECFMT_HEX:        return DecHex(p, n, out);
    case DECFMT_PERCENT:    return DecPercent(p, n, out);
    case DECFMT_UU:         return DecUx(p, n, false, out);
    case DECFMT_XX:         return DecUx(p, n, true, out);
    case DECFMT_YENC:       return DecYenc(p, n, out);
    case DECFMT_ASCII85:    return DecAscii85(p, n, out);
    case DECFMT_PEM:        return DecPem(p, n, out);
    default:                return false;
    }
}

// ============================================================================================
// the Enter/Space chain — the state is module-owned; the host keeps no handle.
// ============================================================================================
static bool s_decHas = false;                    // a document is captured
static bool s_wrapped = false;                   // the cycle ended: keys behave normally again
static int s_shown = -1;                         // -1 = the original, k = s_layers[k]
static unsigned long long s_fpOrig = 0;          // fingerprint of the pristine document
static unsigned long long s_fpShown = 0;         // fingerprint of what was last handed out
static std::vector<unsigned char> s_original;    // pristine bytes, captured on the first press
static std::vector<std::vector<unsigned char> > s_layers;   // decoded layer storage
static std::vector<int> s_fmts;                  // the layers applied so far

// content fingerprint: FNV-1a 64 over the head, tail and middle 64 bytes plus the size.
// Content, not the pointer: the Windows heap can hand a NEW document the SAME address
// a released one had (same-size reuse), and a pointer compare would resurrect a stale
// chain. Cost per key press: at most 192 hashed bytes.
static unsigned long long DecFp(const unsigned char* p, size_t n)
{
    unsigned long long h = 1469598103934665603ULL;
    const size_t head = (n < 64) ? n : 64;
    for (size_t k = 0; k < head; k++)
    {
        h = (h ^ p[k]) * 1099511628211ULL;
    }
    if (n > 128)
    {
        for (size_t k = n - 64; k < n; k++)
        {
            h = (h ^ p[k]) * 1099511628211ULL;
        }
        const size_t mid = n >> 1;               // mid + 64 <= n exactly from n >= 128
        for (size_t k = mid; k < mid + 64; k++)
        {
            h = (h ^ p[k]) * 1099511628211ULL;
        }
    }
    h = (h ^ (unsigned long long)n) * 1099511628211ULL;
    return h;
}

void DecResetDoc(void)
{
    s_decHas = false;
    s_wrapped = false;
    s_shown = -1;
    std::vector<unsigned char>().swap(s_original);                    // release the storage, not just the size
    std::vector<std::vector<unsigned char> >().swap(s_layers);
    s_fmts.clear();
}

int DecStep(const unsigned char* pCur, size_t nCur, const unsigned char** pp, size_t* pn)
{
    if (pp) *pp = nullptr;
    if (pn) *pn = 0;
    if (pCur == nullptr || nCur == 0) return -1;

    const unsigned long long fp = DecFp(pCur, nCur);
    bool bFresh = false;
    int fmtFresh = DECFMT_NONE;                 // 18.32: DecStep ran the SAME full
                                                // DecDetect twice on a fresh document
                                                // (the capture check, then the chain
                                                // walk over the identical bytes) —
                                                // cache the fresh verdict
    if (!s_decHas || (fp != s_fpShown && fp != s_fpOrig))
    {
        // a different document is on screen (any load path replaces the buffer):
        // re-capture silently. Same content re-loaded keeps its chain: the layers
        // belong to those bytes, so resuming them is the coherent answer.
        DecResetDoc();
        s_decHas = true;
        s_fpOrig = fp;
        s_fpShown = fp;                          // the pristine document is on screen now
        fmtFresh = DecDetect(pCur, nCur);
        if (fmtFresh == DECFMT_NONE)
        {
            s_wrapped = true;                    // nothing to decode: no copy of the document, the key keeps its old meaning
            return -1;
        }
        s_original.assign(pCur, pCur + nCur);
        bFresh = true;
    }

    if (s_wrapped) return -1;                    // the key keeps its old meaning until a new doc

    if (s_shown >= 0 && fp == s_fpOrig)
    {
        // the host re-adopted the ORIGINAL bytes while the model said a layer was
        // showing (an unhooked path re-loading the same content): re-sync the model
        // to the original so the chain can start over cleanly on this very press
        s_shown = -1;
        s_fpShown = s_fpOrig;
    }

    const std::vector<unsigned char>* pBase =
        (s_shown >= 0) ? &s_layers[(size_t)s_shown] : &s_original;
    const int fmt = bFresh ? fmtFresh : DecDetect(pBase->data(), pBase->size());   // 18.32: the fresh verdict IS this one
    if (fmt != DECFMT_NONE && s_fmts.size() < 6)
    {
        std::vector<unsigned char> out;
        if (DecDecode(fmt, pBase->data(), pBase->size(), out) && !out.empty()
            && !(out.size() == pBase->size() && memcmp(out.data(), pBase->data(), out.size()) == 0))   // a "layer" identical to its input is no layer
        {
            s_fpShown = DecFp(out.data(), out.size());
            s_layers.push_back(std::vector<unsigned char>());
            s_layers.back().swap(out);
            s_fmts.push_back(fmt);
            s_shown = (int)s_layers.size() - 1;
            if (pp) *pp = s_layers[(size_t)s_shown].data();
            if (pn) *pn = s_layers[(size_t)s_shown].size();
            return 1;
        }
        // a decode that failed its promise: fall through and wrap
    }

    if (bFresh && s_shown < 0)
    {
        // the freshly captured document is not decodable at all: the key goes to its
        // old meaning AT ONCE — no wrap, no pointless view rebuild on the first press
        s_wrapped = true;
        return -1;
    }

    s_shown = -1;
    s_wrapped = true;
    s_fpShown = s_fpOrig;                        // the original bytes are what the host shows
    if (pp) *pp = s_original.data();
    if (pn) *pn = s_original.size();
    return 0;
}

// 18.24: the DECODE MENUS (Edit > Decode). One forced step of ONE format over
// whatever the chain is showing. The capture/re-sync/block rules are the SAME
// code paths DecStep runs (one fingerprint, one chain, one set of rules — the
// menu pick and the Enter key can interleave freely), minus the detection:
// the pick IS the verdict. Differences spelled out:
//   - a pick RE-ARMS a wrapped chain (s_wrapped=false): the "cycle ended"
//     contract is about the key's old meaning, and a menu pick is an explicit
//     request the key contract must not veto;
//   - a refused pick over a FRESH capture wraps the chain at once (the same
//     bFresh rule DecStep has — the key keeps its old meaning, no pointless
//     rebuild on the first press);
//   - the 6-layer cap is the same constant DecStep enforces.
int DecApplyFormat(int fmt, const unsigned char* pCur, size_t nCur,
                   const unsigned char** pp, size_t* pn)
{
    if (pp) *pp = nullptr;
    if (pn) *pn = 0;
    if (pCur == nullptr || nCur == 0) return -1;
    if (fmt < DECFMT_BASE64 || fmt > DECFMT_PEM) return -1;   // never trust a raw command ID

    const unsigned long long fp = DecFp(pCur, nCur);
    bool bFresh = false;
    if (!s_decHas || (fp != s_fpShown && fp != s_fpOrig))
    {
        DecResetDoc();
        s_decHas = true;
        s_fpOrig = fp;
        s_fpShown = fp;
        s_original.assign(pCur, pCur + nCur);
        bFresh = true;
    }
    if (s_wrapped)
    {
        s_wrapped = false;                       // a menu pick re-arms the chain
    }
    if (s_shown >= 0 && fp == s_fpOrig)
    {
        s_shown = -1;                            // the host re-adopted the original (DecStep's own re-sync)
        s_fpShown = s_fpOrig;
    }
    if (s_fmts.size() >= 6)
    {
        return -1;                               // the chain cap
    }

    const std::vector<unsigned char>* pBase =
        (s_shown >= 0) ? &s_layers[(size_t)s_shown] : &s_original;
    // The two LENIENT decoders (Quoted-Printable, percent) accept text with
    // no real escapes at all — a forced pick over such text would "decode"
    // it into a near-identical layer (one trailing '=' dropped, nothing
    // else). The strict decoders enforce their alphabet by construction and
    // cannot produce that degenerate layer, so only these two borrow their
    // own detector's floor: no real escapes, no layer. (DecStep never needs
    // the guard: its detection pass already demands the same floor.)
    if (fmt == DECFMT_QUOTEDPRINT
        && DetectQuotedPrintable(pBase->data(), pBase->size()) == 0)
    {
        return -1;
    }
    if (fmt == DECFMT_PERCENT
        && DetectPercent(pBase->data(), pBase->size()) == 0)
    {
        return -1;
    }
    std::vector<unsigned char> out;
    if (!DecDecode(fmt, pBase->data(), pBase->size(), out) || out.empty()
        || (out.size() == pBase->size() && memcmp(out.data(), pBase->data(), out.size()) == 0))
    {
        if (bFresh && s_shown < 0 && s_fmts.empty())
        {
            s_wrapped = true;                    // fresh capture that cannot decode: the key keeps its old meaning
        }
        return -1;
    }
    s_fpShown = DecFp(out.data(), out.size());
    s_layers.push_back(std::vector<unsigned char>());
    s_layers.back().swap(out);
    s_fmts.push_back(fmt);
    s_shown = (int)s_layers.size() - 1;
    if (pp) *pp = s_layers[(size_t)s_shown].data();
    if (pn) *pn = s_layers[(size_t)s_shown].size();
    return 1;
}

// 18.24: Back to Original. True when the ORIGINAL bytes are handed out (the
// host installs its own copy); false when nothing to rewind. The chain stays
// armed (s_wrapped stays false) — Enter peels the same layer again, and
// "Back to Original" stays honest about being a view action, not a reset.
bool DecRewind(const unsigned char* pCur, size_t nCur,
               const unsigned char** pp, size_t* pn)
{
    if (pp) *pp = nullptr;
    if (pn) *pn = 0;
    if (!s_decHas || pCur == nullptr || nCur == 0) return false;
    if (s_shown < 0 || s_fmts.empty()) return false;          // already at the original
    if (DecFp(pCur, nCur) != s_fpShown) return false;         // not the chain's shown layer
    s_shown = -1;
    s_fpShown = s_fpOrig;
    if (pp) *pp = s_original.data();
    if (pn) *pn = s_original.size();
    return true;
}

const wchar_t* DecChainText(const unsigned char* p, size_t n)
{
    static wchar_t buf[160];
    if (!s_decHas || s_shown < 0 || s_fmts.empty() || p == nullptr || DecFp(p, n) != s_fpShown) return nullptr;
    size_t w = 0;
    for (size_t k = 0; k < s_fmts.size() && w + 1 < 158; k++)
    {
        const wchar_t* name = DecFmtName(s_fmts[k]);
        if (k > 0)
        {
            buf[w++] = L' '; buf[w++] = L'\x2192'; buf[w++] = L' ';
        }
        while (*name != L'\0' && w + 1 < 159) buf[w++] = *name++;
    }
    buf[w] = L'\0';
    return buf;
}

const wchar_t* DecFmtName(int f)
{
    switch (f)
    {
    case DECFMT_BASE64:      return L"Base64";
    case DECFMT_BASE64URL:   return L"Base64URL";
    case DECFMT_QUOTEDPRINT: return L"Quoted-Printable";
    case DECFMT_HEX:         return L"Hex";
    case DECFMT_PERCENT:     return L"Percent-encoding";
    case DECFMT_UU:          return L"Uuencode";
    case DECFMT_XX:          return L"Xxencode";
    case DECFMT_YENC:        return L"yEnc";
    case DECFMT_ASCII85:     return L"ASCII85";
    case DECFMT_PEM:         return L"PEM";
    default:                 return L"";
    }
}

// ============================================================================================
// View > Encoding — the recommended families, every installed page, the table pages.
// ============================================================================================
namespace {

struct EncFixed { UINT cp; const wchar_t* psz; };

// The recommended set. Order IS the menu order; index 0 is the system page.
const EncFixed kFixed[] =
{
    { 0,           L"System (ANSI)" },               // CP_ACP
    // -- legacy Windows --
    { 1252,        L"Windows-1252 · Western European" },
    { 1250,        L"Windows-1250 · Central European" },
    { 1251,        L"Windows-1251 · Cyrillic" },
    { 1253,        L"Windows-1253 · Greek" },
    { 1254,        L"Windows-1254 · Turkish" },
    { 1255,        L"Windows-1255 · Hebrew" },
    { 1256,        L"Windows-1256 · Arabic" },
    { 1257,        L"Windows-1257 · Baltic" },
    // -- DOS / OEM --
    { 437,         L"CP437 · MS-DOS US" },
    { 850,         L"CP850 · DOS Latin-1" },
    { 852,         L"CP852 · DOS Central European" },
    { 866,         L"CP866 · DOS Cyrillic" },
    { 20866,       L"KOI8-R · Russian" },
    // -- ISO-8859 --
    { 28591,       L"ISO-8859-1 · Latin-1" },
    { 28592,       L"ISO-8859-2 · Central European" },
    { 28593,       L"ISO-8859-3 · South European" },
    { 28594,       L"ISO-8859-4 · Baltic" },
    { 28595,       L"ISO-8859-5 · Cyrillic" },
    { 28596,       L"ISO-8859-6 · Arabic" },
    { 28597,       L"ISO-8859-7 · Greek" },
    { 28598,       L"ISO-8859-8 · Hebrew" },
    { 28599,       L"ISO-8859-9 · Turkish" },
    { 28603,       L"ISO-8859-13 · Baltic (Rim)" },
    { 28605,       L"ISO-8859-15 · Latin-9" },
    // -- CJK --
    { 932,         L"CP932 · Shift-JIS" },
    { 936,         L"CP936 · GBK (Simplified Chinese)" },
    { 949,         L"CP949 · Korean (EUC-KR)" },
    { 950,         L"CP950 · Big5 (Traditional Chinese)" },
    // -- tables (Windows cannot convert these) --
    { ENC_MAC_ROMAN, L"Mac Roman · CP10000 (table)" },
    { 37,          L"EBCDIC 037 · US/Canada (table)" },
    { 500,         L"EBCDIC 500 · International (table)" },
    { 1047,        L"EBCDIC 1047 · Open Systems (table)" },
};
const UINT kFixedCount = (UINT)(sizeof(kFixed) / sizeof(kFixed[0]));
const UINT kApplyFirst = ENC_APPLY_FIRST;                   // dynamic block start

HMENU s_hEncMenu = nullptr;                                 // the popup (built once)
ENC_APPLY_FN s_pfnApply = nullptr;

UINT s_aDynCp[200];                                        // installed pages (sorted)
UINT s_cDynCp = 0;
UINT s_uLastSel = 0xFFFFFFFEu;                             // never a real selection: the first update paints

void UtoaW(unsigned v, wchar_t* psz, size_t cch)
{
    wchar_t tmp[16];
    int n = 0;
    do { tmp[n++] = (wchar_t)(L'0' + (v % 10)); v /= 10; } while (v != 0 && n < 15);
    size_t w = 0;
    while (n > 0 && w + 1 < cch) psz[w++] = tmp[--n];
    psz[w] = L'\0';
}

// "CP858" — the dynamic entries are numbered, the recommended ones have real names
void CatCpW(unsigned cp, wchar_t* psz, size_t cch)
{
    size_t w = 0;
    psz[w++] = L'C'; psz[w++] = L'P';
    wchar_t num[16];
    UtoaW(cp, num, 16);
    for (size_t k = 0; num[k] != L'\0' && w + 1 < cch; k++) psz[w++] = num[k];
    psz[w] = L'\0';
}

BOOL CALLBACK EncEnumProc(LPWSTR pszCp)
{
    if (s_cDynCp >= 200) return FALSE;                      // the ID block is full
    unsigned v = 0;
    for (size_t k = 0; pszCp[k] != L'\0'; k++)
    {
        if (pszCp[k] < L'0' || pszCp[k] > L'9') return TRUE;
        v = v * 10u + (unsigned)(pszCp[k] - L'0');
    }
    if (v == 0 || v == ENC_MAC_ROMAN) return TRUE;          // 0 = CP_ACP (already entry 0)
    for (UINT i = 0; i < kFixedCount; i++)                  // already in the recommended list
    {
        if (kFixed[i].cp == v) return TRUE;
    }
    s_aDynCp[s_cDynCp++] = v;
    return TRUE;
}

bool IsTableBacked(UINT cp)
{
    return cp == ENC_MAC_ROMAN || cp == 37 || cp == 500 || cp == 1047;
}

} // namespace

const wchar_t* EncShortName(unsigned cp)
{
    static wchar_t sz[40];
    for (UINT i = 0; i < kFixedCount; i++)
    {
        if (kFixed[i].cp == cp && cp != 0)
        {
            // "Windows-1252 · Western European" -> "Windows-1252"; "EBCDIC 037 · ..." -> "EBCDIC 037"
            // (cut at the " ·" separator — the first blank alone named all three EBCDIC pages "EBCDIC")
            const wchar_t* ps = kFixed[i].psz;
            size_t w = 0;
            while (ps[w] != L'\0' && !(ps[w] == L' ' && ps[w + 1] == (wchar_t)0x00B7) && w + 1 < 40) { sz[w] = ps[w]; w++; }
            sz[w] = L'\0';
            return sz;
        }
    }
    CatCpW(cp, sz, 40);
    return sz;
}

// 18.20: the cached Code Pages popup's identity. The popup hangs INSIDE the
// window's menu bar tree; a bar reload (language switch, presentation-mode
// leave) destroys the whole tree, and user32 recycles freed HMENU values — a
// stale handle can later name a COMPLETELY FOREIGN menu. "Built once" must
// mean "once per live bar": the first entry is always "System (ANSI)"
// (ENC_CMD_FIRST); a dead handle fails IsMenu, a recycled one answers with a
// foreign first ID. Both cases rebuild instead of writing through the dead
// handle — the field-report class that emptied random menus ("Edit está
// vacío", items vanishing after every load).
static bool EncMenuIsLive(void)
{
    return (s_hEncMenu != nullptr && IsMenu(s_hEncMenu)
        && GetMenuItemCount(s_hEncMenu) > 0
        && GetMenuItemID(s_hEncMenu, 0) == ENC_CMD_FIRST);
}

void EncMenuForget(void)
{
    s_hEncMenu = nullptr;             // the owning bar is being destroyed — the next install rebuilds
}

bool EncInstallViewMenu(HMENU hViewMenu, ENC_APPLY_FN pfnApply)
{
    if (hViewMenu == nullptr || pfnApply == nullptr) return false;
    if (EncMenuIsLive()) return true;                  // built once per live bar, keeps its ticks
    s_hEncMenu = nullptr;                             // 18.20: stale (dead or recycled) — rebuild

    HMENU h = CreatePopupMenu();
    if (h == nullptr) return false;

    static const UINT kSepAfter[] = { 0, 8, 13, 24, 28, 29 };   // family ends (fixed indices)
    const UINT cSeps = (UINT)(sizeof(kSepAfter) / sizeof(kSepAfter[0]));

    for (UINT i = 0; i < kFixedCount; i++)
    {
        // grey, never hide: the IDs must stay stable for the whole session and a
        // table-backed page is always available (the tables ship in the box)
        if (!IsTableBacked(kFixed[i].cp) && kFixed[i].cp != 0 && !IsValidCodePage(kFixed[i].cp))
        {
            AppendMenuW(h, MF_STRING | MF_GRAYED, ENC_CMD_FIRST + i, kFixed[i].psz);
        }
        else
        {
            AppendMenuW(h, MF_STRING, ENC_CMD_FIRST + i, kFixed[i].psz);
        }
        for (UINT s = 0; s < cSeps; s++)
        {
            if (kSepAfter[s] == i && i + 1 < kFixedCount)
            {
                AppendMenuW(h, MF_SEPARATOR, 0, nullptr);
            }
        }
    }

    // every installed page the recommended list does not already cover
    s_cDynCp = 0;
    EnumSystemCodePagesW(EncEnumProc, CP_INSTALLED);
    HMENU hDyn = nullptr;
    if (s_cDynCp > 0)
    {
        // ascending (EnumSystemCodePages has no order contract)
        for (UINT a = 1; a < s_cDynCp; a++)
        {
            UINT key = s_aDynCp[a];
            UINT b = a;
            while (b > 0 && s_aDynCp[b - 1] > key) { s_aDynCp[b] = s_aDynCp[b - 1]; b--; }
            s_aDynCp[b] = key;
        }
        hDyn = CreatePopupMenu();
        wchar_t sz[32];
        for (UINT i = 0; i < s_cDynCp; i++)
        {
            CatCpW(s_aDynCp[i], sz, 32);
            AppendMenuW(hDyn, MF_STRING, kApplyFirst + i, sz);
        }
    }
    if (hDyn != nullptr)
    {
        AppendMenuW(h, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(h, MF_POPUP | MF_STRING, (UINT_PTR)hDyn, L"All installed code pages");
    }

    AppendMenuW(hViewMenu, MF_SEPARATOR, 0, nullptr);
    if (!AppendMenuW(hViewMenu, MF_POPUP | MF_STRING, (UINT_PTR)h, L"Code &Pages"))
    {
        DestroyMenu(h);
        return false;
    }
    s_hEncMenu = h;
    s_pfnApply = pfnApply;
    // 18.25 FIX: the rebuilt popup ships with NO ticks, and the tick cache
    // still held the selection from the previous bar — the next
    // EncUpdateMenuChecks with the same page early-returned ("a repeat costs
    // nothing") and the rebuilt Code Pages submenu stayed unticked until a
    // DIFFERENT page was picked (the language-switch / presentation-leave /
    // bar-reload flow). Reset the cache on every rebuild: the first update
    // after an install always paints.
    s_uLastSel = 0xFFFFFFFEu;
    return true;
}

bool EncHandleCommand(UINT wmId)
{
    if (wmId < ENC_CMD_FIRST || wmId > ENC_CMD_LAST) return false;
    if (s_pfnApply == nullptr) return false;
    const UINT idx = wmId - ENC_CMD_FIRST;
    if (idx < kFixedCount)
    {
        s_pfnApply(kFixed[idx].cp);
        return true;
    }
    if (wmId >= kApplyFirst)
    {
        const UINT di = wmId - kApplyFirst;
        if (di < s_cDynCp)
        {
            s_pfnApply(s_aDynCp[di]);
            return true;
        }
    }
    return false;
}

void EncUpdateMenuChecks(UINT uSelCp)
{
    if (!EncMenuIsLive() || uSelCp == s_uLastSel) return;   // 18.20: a dead menu is never written; a repeat costs nothing
    s_uLastSel = uSelCp;
    for (UINT i = 0; i < kFixedCount; i++)
    {
        CheckMenuItem(s_hEncMenu, ENC_CMD_FIRST + i, MF_BYCOMMAND |
            ((uSelCp != ENC_SEL_NONE && kFixed[i].cp == uSelCp) ? MF_CHECKED : MF_UNCHECKED));
    }
    for (UINT i = 0; i < s_cDynCp; i++)
    {
        CheckMenuItem(s_hEncMenu, kApplyFirst + i, MF_BYCOMMAND |
            ((uSelCp != ENC_SEL_NONE && s_aDynCp[i] == uSelCp) ? MF_CHECKED : MF_UNCHECKED));
    }
}
