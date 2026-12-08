#ifndef QUIREWISE_ARCHIVE_SEVEN_ZIP_CODEC_H
#define QUIREWISE_ARCHIVE_SEVEN_ZIP_CODEC_H

#include "quirewise/deflate/deflate.h"
#include "quirewise/lzma/lzma.h"

enum { QW_SEVEN_ZIP_MAX_CODERS = QWLZMA_7Z_MAX_CODERS };

typedef QwLzma7zCoder QwSevenZipCoder;

int qwarchive_seven_zip_decode_chain(const QwSevenZipCoder *coders,
                              size_t coder_count,
                              const uint8_t *packed, size_t packed_size,
                              uint8_t *decoded, size_t decoded_size);

#endif
