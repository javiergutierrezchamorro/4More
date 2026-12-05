/* miniz_build.c — 4More translation unit for miniz.
   Pulls miniz_config.h *before* miniz so MINIZ_NO_* strip
   writer / deflate / stdio / zlib names. miniz.c itself is untouched. */
#include "miniz_config.h"
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"  /* audit 12.12: 2 unused vendored statics; --gc-sections strips them */
#endif
#include "miniz.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/* 4More: raw DOS time/date words of one central-directory entry. mz_zip_get_cdh is
   static to miniz.c, hence this accessor lives in the same translation unit. With
   MINIZ_NO_TIME miniz fills no m_time, and without it every mz_zip_reader_file_stat
   would pay a mktime per call: 4MoreZip.cpp converts only the rows it shows. */
/* extern "C": MSVC compiles this file as C (no mangling), but MinGW users build it
   with g++, which treats a .c file as C++ and would mangle the name — 4MoreZip.cpp
   calls it through an extern "C" declaration. */
#ifdef __cplusplus
extern "C" {
#endif
int mz4_zip_dos_time(mz_zip_archive *pZip, mz_uint file_index, mz_uint *pTime, mz_uint *pDate)
{
    const mz_uint8 *p = mz_zip_get_cdh(pZip, file_index);
    if (p == NULL)
        return 0;
    *pTime = MZ_READ_LE16(p + MZ_ZIP_CDH_FILE_TIME_OFS);
    *pDate = MZ_READ_LE16(p + MZ_ZIP_CDH_FILE_DATE_OFS);
    return 1;
}
#ifdef __cplusplus
}
#endif
