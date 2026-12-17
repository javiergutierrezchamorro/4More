# 4More — 17.28 focused pass on v16 / v17 changes

## Scope
Review centred on the v16 and v17 work (especially 17.20–17.27): compile fixes,
translation walkers, Lister icons, image-clone unification, pool-append,
HexBpl shift/mask math, CRLF SIMD, and the 17.24 double-free / UAF notes.

## 1) Errors detected and corrected

### Double-free / heap corruption on document-mode members (real bug)
The 17.24 "double free" fix for `g_pDocXmlRaw` aliasing `pFileBytes` had the
**order inverted** in three sites:

- `ZipApplyExtractResult`
- `ZipReturnFromEntry`
- `ListerReturnFromFile`

Each did:

```cpp
DocFreeRaw();                              // frees the aliased block
g_bDocMode = false;
if (g_pDocXmlRaw == pFileBytes) { ... }    // always false (already nulled)
delete[] pFileBytes;                       // double free
```

When a ZIP/Office member had been adopted as document mode (`document.xml`,
`content.xml`, …), returning to the listing or adopting the next extract
double-freed the buffer.

**Fix:** new helper `FreeFileBytesAndDocRaw()` that breaks the alias first
(or frees the non-aliased raw), clears `g_bDocMode`, then frees `pFileBytes`.
All three sites now call the single helper. Version → **17.28**.

No other residual compile/runtime errors of the class fixed in 17.21–17.27
were found (forward declarations, ARM64 `vaddlvq_u8`, version identity).

## 4) Simplification / unification

- The three nearly identical "clear doc toggle + free file bytes" blocks are
  now one helper (also the correctness fix).
- Previous unifications (ImageCloneToDib32, IconCacheFill, LvApplySnapshot,
  ListerSelToPFrom, TvSetStatusText, CountCRLFExpansionVecT/N, poolAppend,
  ExtPackAscii, HexBplShift) left no further high-value duplication in the
  v16/v17 hot paths that could be collapsed without harming readability.

## 5) Performance (x86 / x64 / ARM64)

- Hex page math already uses power-of-two shifts/masks (no remaining 64-bit
  divides by HexBpl).
- CRLF counters remain the templated SSE2 (`VecT`) and NEON (`VecN`) bodies
  with the correct widening reduce on ARM64.
- Lister entry packing (8-byte members first), IconKeyHash branchless fold,
  ExtPackAscii packed switches, image alpha-original snapshot, and the
  poolAppend helper are already optimal for the three targets.
- No additional micro-opts that are both safe and measurable across x86/x64/ARM64
  without new instrumentation were identified in the recent change set.

## Files modified
- `4More.cpp` — helper + three call sites + APP_VERSION
- `4More.rc` — FILEVERSION / PRODUCTVERSION / string resources
- `4More.h` — banner version
- `README.md` — 17.28 section
- `AUDIT_17.28.md` — this note

