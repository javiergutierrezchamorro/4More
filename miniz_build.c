/* miniz_build.c — 4More translation unit for miniz.
   Pulls miniz_config.h *before* miniz so MINIZ_NO_* strip
   writer / deflate / stdio / zlib names. miniz.c itself is untouched. */
#include "miniz_config.h"
#include "miniz.c"
