/* miniz_config.h — 4More: minimum miniz surface for ZIP *read* + inflate.
   Include (or force-include) *before* miniz.h / miniz.c in every TU that
   pulls miniz. 4More never writes archives, never compresses, never uses
   stdio (Unicode paths: CreateFileW + custom mz_file_read_func), and never
   needs wall-clock time for reading.

   Stripped (defined here):
     MINIZ_NO_STDIO                — no fopen/fread; custom IO only
     MINIZ_NO_TIME                 — no time()/localtime for timestamps
     MINIZ_NO_DEFLATE_APIS         — no tdefl / compress
     MINIZ_NO_ARCHIVE_WRITING_APIS — no mz_zip_writer_*
     MINIZ_NO_ZLIB_APIS            — no compress()/uncompress() wrappers
     MINIZ_NO_ZLIB_COMPATIBLE_NAMES — no zlib symbol aliases

   Kept (do NOT define the corresponding NO_*):
     tinfl (inflate)               — required by extract
     mz_zip_reader_*               — open / list / extract_to_mem

   Do NOT define MINIZ_NO_INFLATE_APIS or MINIZ_NO_ARCHIVE_APIS (those
   would remove the only APIs 4More uses). Do NOT define MINIZ_NO_MALLOC
   (reader needs heap for the central directory). */
#pragma once
#ifndef MINIZ_CONFIG_H_
#define MINIZ_CONFIG_H_

#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES

#endif /* MINIZ_CONFIG_H_ */
