#ifndef QUIREWISE_ARCHIVE_SEVEN_ZIP_CODEC_H
#define QUIREWISE_ARCHIVE_SEVEN_ZIP_CODEC_H

#include <quirewise/base/compression.h>

enum { QW_SEVEN_ZIP_MAX_CODERS = QWBASE_COMPRESSION_7Z_MAX_CODERS };

typedef QwBaseCompression7zCoder QwSevenZipCoder;

int qwarchive_seven_zip_decode_chain(const QwSevenZipCoder *coders,
                              size_t coder_count,
                              const uint8_t *packed, size_t packed_size,
                              uint8_t *decoded, size_t decoded_size);

#endif
