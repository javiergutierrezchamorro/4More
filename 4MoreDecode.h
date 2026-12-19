// ============================================================================================
// 4MoreDecode.h — 17.21: ONE module for content decode + encoding menu (single translation unit on
// purpose — the whole feature set lives in 4MoreDecode.cpp beside it):
//   1) Content decode with Enter/Space: detection + decoders over raw bytes
//      (Base64 / Base64URL / Quoted-Printable / compact Hex / percent-encoding /
//      uuencode / xxencode / yEnc / PEM / framed ASCII85) plus the chain state machine
//      (the module owns the state: the host never keeps a handle).
//   2) The View > Encoding submenu: the recommended single-byte families, every code page
//      installed on the machine, and the four pages Windows cannot convert — Mac Roman
//      (CP10000) and EBCDIC 037/500/1047 — served from tables in the .cpp with 4More's own
//      EBCDIC convention (NUL stays NUL, other control cells read U+FFFD, Mac keeps CR/LF).
//
// windows.h must be included BEFORE this header (HMENU/UINT).
// The menu command IDs are NOT in resource.h; if resource.h ever grows into
// ENC_CMD_FIRST..ENC_CMD_LAST, move ENC_CMD_FIRST — it is one #define.
// ============================================================================================
#ifndef _4MOREDECODE_H
#define _4MOREDECODE_H

#include <stddef.h>
#include <vector>

#define ENC_MAC_ROMAN       10000       // table-backed: Windows installs no Mac pages
#define ENC_CMD_FIRST       45000       // dynamic block start (not in resource.h)
#define ENC_CMD_LAST        (ENC_CMD_FIRST + 299)
#define ENC_APPLY_FIRST     (ENC_CMD_FIRST + 100)   // the installed-pages submenu block
#define ENC_SEL_NONE        0xFFFFFFFFu             // "no encoding applies" (hex/image/UTF views)
#define ENC_SEL_SYSTEM      0u                      // the "System (ANSI)" entry = CP_ACP

typedef void (*ENC_APPLY_FN)(unsigned cp);

// ---- content decode -----------------------------------------------------------------------

enum DecFmt
{
    DECFMT_NONE = 0,
    DECFMT_BASE64,        // alta: the mail/PEM/JSON/log workhorse
    DECFMT_BASE64URL,     // alta: JWT / URL-safe alphabet (- _)
    DECFMT_QUOTEDPRINT,   // alta: MIME =XX + soft breaks
    DECFMT_HEX,           // alta: compact dump 4D5A90... (no spaces)
    DECFMT_PERCENT,       // alta: URLs, %20 style
    DECFMT_UU,            // media: begin 644 ... end (mail/usenet legacy)
    DECFMT_XX,            // media: xxencode (the +-0-9A-Za-z alphabet)
    DECFMT_YENC,          // media: =ybegin ... =yend (usenet binaries)
    DECFMT_ASCII85,       // media: framed <~ ... ~> (PDF / PostScript)
    DECFMT_PEM            // media: -----BEGIN..----- B64 body (certs / keys)
};

const wchar_t* DecFmtName(int f);   // "Base64", "Quoted-Printable", ...

// Whole-buffer detection: the single winner (DECFMT_NONE when nothing matches
// with confidence). Priorities: header-certain formats first, then pure hex,
// Base64/Base64URL, QP, percent. (18.32: the never-used pScore out-param is
// gone — every caller passed nullptr.)
int DecDetect(const unsigned char* p, size_t n);

// One Enter/Space press. pCur/nCur = the bytes currently on screen (the host's
// document). The module fingerprints head+tail+middle+size, so a document swap —
// any load path replacing the buffer, including heap reuse of the same address —
// re-captures automatically without any host-side hook.
// Returns:  1 = a new layer was decoded (*pp/*pn point into module storage; the host
//               installs its own copy),
//           0 = wrapped back to the original bytes (*pp/*pn likewise),
//          -1 = nothing to do: the caller keeps the key's old behaviour.
int DecStep(const unsigned char* pCur, size_t nCur, const unsigned char** pp, size_t* pn);

// 18.24: the DECODE MENUS (Edit > Decode). One forced step of ONE format
// (fmt = a DECFMT_* value) over whatever the chain is showing — the same
// fingerprint capture, layer storage and wrap rules as DecStep, minus the
// detection: the pick IS the verdict. A pick re-arms a wrapped chain (the
// "cycle ended" contract is about the key, not the menu).
// Returns:  1 = the layer decoded and is showing (*pp/*pn into module storage),
//          -1 = the decoder refused the page (the host keeps its document; the
//               chain state is untouched unless the capture happened).
int DecApplyFormat(int fmt, const unsigned char* pCur, size_t nCur,
                   const unsigned char** pp, size_t* pn);

// 18.24: Edit > Decode > Back to Original. True when a layer was showing and
// the ORIGINAL bytes are now what the host should install (*pp/*pn into module
// storage); false when there is nothing to rewind (no chain, already at the
// original, or p/n is not the chain's shown layer). The chain stays armed.
bool DecRewind(const unsigned char* pCur, size_t nCur,
               const unsigned char** pp, size_t* pn);

// "Base64 \x2192 Uuencode" for the layers on screen, nullptr when at the original or when
// p/n is not the document the chain belongs to (another tab on screen).
// The buffer is static (single UI thread) — copy if kept.
const wchar_t* DecChainText(const unsigned char* p, size_t n);

// Drop the chain state (a new document was adopted; the main load path calls this —
// the fingerprint already covers every path it misses).
void DecResetDoc(void);

// ---- View > Encoding + the table-backed pages ----------------------------------------------

// The decode table of a table-backed page (ENC_MAC_ROMAN, 37, 500, 1047), nullptr for
// any other code page (those go through MultiByteToWideChar, never through tables).
const unsigned short* EncTableOf(unsigned cp);

// "Windows-1252", "CP866", "Mac Roman" ... for the status bar (static buffer, UI thread).
const wchar_t* EncShortName(unsigned cp);

// Inverse (pattern encode for the search paths): the byte that decodes to wch.
bool EncEncodeChar(unsigned cp, unsigned short wch, unsigned char* pb);

// Build the popup ONCE and append it to the View menu. pfnApply runs on every pick
// with the code page (a Windows page, ENC_MAC_ROMAN, or 37/500/1047).
bool EncInstallViewMenu(HMENU hViewMenu, ENC_APPLY_FN pfnApply);

// 18.20: drop the cached Code Pages menu — its owning menu bar is about to be
// destroyed (language reload / presentation-mode leave). The popup hangs INSIDE
// the bar's tree; after DestroyMenu the saved HMENU is dead (or recycled by
// user32 to a foreign menu), and the next EncInstallViewMenu rebuilds it.
void EncMenuForget(void);

// WM_COMMAND pre-filter: true when the ID belongs to this menu (and the apply callback
// ran). Call it BEFORE the wmId switch — statements only around it, never a declaration
// at case scope (the C2361 lesson).
bool EncHandleCommand(UINT wmId);

// Radio ticks: uSelCp = the page currently displayed, ENC_SEL_SYSTEM for the system
// page, ENC_SEL_NONE to clear all marks. Cheap to call from every UpdateViewMenu:
// a repeat with the same selection does nothing.
void EncUpdateMenuChecks(UINT uSelCp);

#endif // _4MOREDECODE_H
