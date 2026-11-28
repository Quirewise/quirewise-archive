#ifndef QUIREWISE_ARCHIVE_READER_H
#define QUIREWISE_ARCHIVE_READER_H

#include <stddef.h>
#include <stdint.h>

/* Normalized archive-reader statuses. */
#define QWARCHIVE_READER_OK 0
#define QWARCHIVE_READER_INVALID_ARGUMENT (-1)
#define QWARCHIVE_READER_OUT_OF_MEMORY (-2)
#define QWARCHIVE_READER_FORMAT (-3)
#define QWARCHIVE_READER_UNSUPPORTED (-4)
#define QWARCHIVE_READER_RESOURCE_LIMIT (-5)

typedef struct QwArchiveReaderEntry {
    char *name;             /* malloc-owned */
    size_t name_size;
    uint64_t compressed_size;
    uint64_t uncompressed_size;
    uint32_t method;
    int is_directory;
} QwArchiveReaderEntry;

typedef struct QwArchiveReaderList {
    QwArchiveReaderEntry *entries;
    size_t entry_count;
} QwArchiveReaderList;

int qwar_list(const void *data, size_t size, const char *format,
                          const char *password, QwArchiveReaderList *out_list);
void qwar_list_free(QwArchiveReaderList *list);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_ARCHIVE_READER_H */



