#ifndef QUIREWISE_ARCHIVE_LOWLEVEL_READER_H
#define QUIREWISE_ARCHIVE_LOWLEVEL_READER_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) && defined(QUIREWISE_ARCHIVE_ARCHIVE_BUILD_SHARED)
#  if defined(QUIREWISE_ARCHIVE_ARCHIVE_EXPORTS)
#    define QUIREWISE_ARCHIVE_ARCHIVE_API __declspec(dllexport)
#  else
#    define QUIREWISE_ARCHIVE_ARCHIVE_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) && defined(QUIREWISE_ARCHIVE_ARCHIVE_BUILD_SHARED)
#  define QUIREWISE_ARCHIVE_ARCHIVE_API __attribute__((visibility("default")))
#else
#  define QUIREWISE_ARCHIVE_ARCHIVE_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define QUIREWISE_ARCHIVE_ARCHIVE_ABI_VERSION 1u

typedef enum QwArchiveStatus {
    QWARCHIVE_OK = 0,
    QWARCHIVE_ERR_INVALID_ARGUMENT = -1,
    QWARCHIVE_ERR_OUT_OF_MEMORY = -2,
    QWARCHIVE_ERR_OPEN = -3,
    QWARCHIVE_ERR_UNSUPPORTED = -4,
    QWARCHIVE_ERR_EXTRACT = -5,
    QWARCHIVE_ERR_INDEX = -6,
    QWARCHIVE_ERR_CALLBACK = -7,
    QWARCHIVE_ERR_FORMAT = -8,
    QWARCHIVE_ERR_RESOURCE_LIMIT = -9
} QwArchiveStatus;

typedef struct QwZipArchiveReader QwZipArchiveReader;

/* Filename bytes are borrowed from the reader and valid until it is closed.
 * Their encoding follows the ZIP entry flags and may not be UTF-8. */
typedef struct QwArchiveEntry {
    const uint8_t *name_bytes;
    size_t name_size;
    uint64_t compressed_size;
    uint64_t uncompressed_size;
    uint32_t crc32;
    uint16_t flags;
    uint16_t compression_method;
    int is_directory;
} QwArchiveEntry;

/* Extracted data is owned by the caller and released with
 * qwarchive_buffer_free. */
typedef struct QwArchiveBuffer {
    uint8_t *data;
    size_t size;
} QwArchiveBuffer;

typedef enum QwArchiveTarVisitAction {
    QWARCHIVE_TAR_CONTINUE = 0,
    QWARCHIVE_TAR_STOP = 1
} QwArchiveTarVisitAction;

/* Name and data are borrowed from the input archive and valid only during the
 * callback. The visitor is called for regular files, not directory entries. */
typedef QwArchiveTarVisitAction (*QwArchiveTarVisitor)(
    void *context, const char *name, const uint8_t *data, size_t size);

/*! Return the ABI version compiled into the installed archive package. */
QUIREWISE_ARCHIVE_ARCHIVE_API uint32_t qwarchive_abi_version(void);

/* Opens an in-memory ZIP archive. The input bytes are borrowed and must remain
 * alive until qwarchive_zip_archive_close. On failure, out_error may receive a static
 * diagnostic string owned by the library. */
QUIREWISE_ARCHIVE_ARCHIVE_API QwArchiveStatus qwarchive_zip_archive_open(
    const void *data, size_t size, QwZipArchiveReader **out_reader,
    const char **out_error);
/*! Release a ZIP reader; NULL is accepted. */
QUIREWISE_ARCHIVE_ARCHIVE_API void qwarchive_zip_archive_close(QwZipArchiveReader *reader);
/*! Return the number of entries in a ZIP archive. */
QUIREWISE_ARCHIVE_ARCHIVE_API size_t qwarchive_zip_archive_entry_count(
    const QwZipArchiveReader *reader);
/*! Return one entry's metadata by index. */
QUIREWISE_ARCHIVE_ARCHIVE_API QwArchiveStatus qwarchive_zip_archive_get_entry(
    const QwZipArchiveReader *reader, size_t index, QwArchiveEntry *out_entry);
/* Pass NULL for unencrypted entries or a traditional ZipCrypto password. */
QUIREWISE_ARCHIVE_ARCHIVE_API QwArchiveStatus qwarchive_zip_archive_extract(
    QwZipArchiveReader *reader, size_t index, const char *password,
    QwArchiveBuffer *out_buffer);
/* Visits regular files in a USTAR archive. Return STOP to end successfully;
 * any other nonzero visitor result aborts with QWARCHIVE_ERR_CALLBACK. */
QUIREWISE_ARCHIVE_ARCHIVE_API QwArchiveStatus qwarchive_tar_archive_visit_ustar(
    const void *data, size_t size, QwArchiveTarVisitor visitor,
    void *visitor_context);
/*! Release a buffer returned by qw_zip_archive_extract(); NULL is accepted. */
QUIREWISE_ARCHIVE_ARCHIVE_API void qwarchive_buffer_free(QwArchiveBuffer *buffer);
/* Returns the last native ZIP diagnostic, or NULL when there is no error. */
QUIREWISE_ARCHIVE_ARCHIVE_API const char *qwarchive_zip_archive_last_error(
    const QwZipArchiveReader *reader);
/*! Return a static human-readable name for a status code. */
QUIREWISE_ARCHIVE_ARCHIVE_API const char *qwarchive_status_string(int status);

#ifdef __cplusplus
}
#endif

#endif
