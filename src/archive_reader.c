/*
 * The only translation unit that includes the restored v0.3 archive headers.
 */

#include <stdlib.h>
#include <string.h>

#include "quirewise/archive/internal/archive.h"
#include "quirewise/archive/internal/rar.h"
#include "quirewise/archive/internal/seven_zip.h"

#include "archive_reader.h"

static int qwar_append(QwArchiveReaderList *list, const void *name,
                                   size_t name_size, uint64_t compressed,
                                   uint64_t uncompressed, uint32_t method,
                                   int is_directory) {
    QwArchiveReaderEntry *entries;
    char *copy;

    if (name_size == (size_t)-1) {
        return QWARCHIVE_READER_INVALID_ARGUMENT;
    }
    entries = (QwArchiveReaderEntry *)realloc(
        list->entries, (list->entry_count + 1u) * sizeof(QwArchiveReaderEntry));
    if (entries == NULL) {
        return QWARCHIVE_READER_OUT_OF_MEMORY;
    }
    list->entries = entries;
    copy = (char *)malloc(name_size + 1u);
    if (copy == NULL) {
        return QWARCHIVE_READER_OUT_OF_MEMORY;
    }
    if (name_size > 0u && name != NULL) {
        memcpy(copy, name, name_size);
    }
    copy[name_size] = '\0';
    memset(&entries[list->entry_count], 0, sizeof(entries[list->entry_count]));
    entries[list->entry_count].name = copy;
    entries[list->entry_count].name_size = name_size;
    entries[list->entry_count].compressed_size = compressed;
    entries[list->entry_count].uncompressed_size = uncompressed;
    entries[list->entry_count].method = method;
    entries[list->entry_count].is_directory = is_directory;
    list->entry_count++;
    return QWARCHIVE_READER_OK;
}

static int qwar_norm(int status) {
    switch (status) {
    case QWARCHIVE_OK:
        return QWARCHIVE_READER_OK;
    case QWARCHIVE_ERR_INVALID_ARGUMENT:
        return QWARCHIVE_READER_INVALID_ARGUMENT;
    case QWARCHIVE_ERR_OUT_OF_MEMORY:
        return QWARCHIVE_READER_OUT_OF_MEMORY;
    case QWARCHIVE_ERR_UNSUPPORTED:
        return QWARCHIVE_READER_UNSUPPORTED;
    case QWARCHIVE_ERR_RESOURCE_LIMIT:
        return QWARCHIVE_READER_RESOURCE_LIMIT;
    default:
        return QWARCHIVE_READER_FORMAT;
    }
}

static int qwar_zip(const void *data, size_t size,
                                const char *password,
                                QwArchiveReaderList *list) {
    QwZipArchiveReader *reader = NULL;
    const char *error = NULL;
    size_t count;
    size_t index;
    int status;

    status = (int)qwarchive_zip_archive_open(data, size, &reader, &error);
    if (status != QWARCHIVE_OK) {
        return qwar_norm(status);
    }
    count = qwarchive_zip_archive_entry_count(reader);
    for (index = 0; index < count; index++) {
        QwArchiveEntry entry;
        memset(&entry, 0, sizeof(entry));
        status = (int)qwarchive_zip_archive_get_entry(reader, index, &entry);
        if (status != QWARCHIVE_OK) {
            qwarchive_zip_archive_close(reader);
            return qwar_norm(status);
        }
        status = qwar_append(
            list, entry.name_bytes, entry.name_size, entry.compressed_size,
            entry.uncompressed_size, entry.compression_method,
            entry.is_directory);
        if (status != QWARCHIVE_READER_OK) {
            qwarchive_zip_archive_close(reader);
            return status;
        }
    }
    (void)password;
    qwarchive_zip_archive_close(reader);
    return QWARCHIVE_READER_OK;
}

static QwArchiveTarVisitAction qwar_tar_visit(
    void *context, const char *name, const uint8_t *data, size_t size) {
    QwArchiveReaderList *list = (QwArchiveReaderList *)context;
    (void)data;
    if (qwar_append(list, name, strlen(name), (uint64_t)size,
                                (uint64_t)size, 0u, 0) !=
        QWARCHIVE_READER_OK) {
        return QWARCHIVE_TAR_STOP;
    }
    return QWARCHIVE_TAR_CONTINUE;
}

static int qwar_tar(const void *data, size_t size,
                                QwArchiveReaderList *list) {
    QwArchiveStatus status =
        qwarchive_tar_archive_visit_ustar(data, size, qwar_tar_visit, list);
    return qwar_norm((int)status);
}

static int qwar_7z_begin(void *context, uint32_t archive_index,
                                     const char *utf8_name,
                                     uint64_t declared_size, int is_directory,
                                     void **out_entry) {
    QwArchiveReaderList *list = (QwArchiveReaderList *)context;
    (void)archive_index;
    if (out_entry != NULL) {
        *out_entry = NULL;
    }
    return qwar_append(list, utf8_name, strlen(utf8_name),
                                   declared_size, declared_size, 0u,
                                   is_directory);
}

static int qwar_7z_write(void *context, void *entry,
                                     const void *data, size_t size) {
    (void)context;
    (void)entry;
    (void)data;
    (void)size;
    return 0;
}

static void qwar_7z_finish(void *context, void *entry,
                                       int operation_result) {
    (void)context;
    (void)entry;
    (void)operation_result;
}

static int qwar_7z(const void *data, size_t size,
                               const char *password,
                               QwArchiveReaderList *list) {
    QwSevenZipSink sink;
    QwSevenZipStatus status;
    memset(&sink, 0, sizeof(sink));
    sink.context = list;
    sink.begin = qwar_7z_begin;
    sink.write = qwar_7z_write;
    sink.finish = qwar_7z_finish;
    status = qwarchive_seven_zip_extract(data, size, password, &sink);
    switch (status) {
    case QW_SEVEN_ZIP_OK:
        return QWARCHIVE_READER_OK;
    case QW_SEVEN_ZIP_INVALID_ARGUMENT:
        return QWARCHIVE_READER_INVALID_ARGUMENT;
    case QW_SEVEN_ZIP_OUT_OF_MEMORY:
        return QWARCHIVE_READER_OUT_OF_MEMORY;
    case QW_SEVEN_ZIP_UNSUPPORTED:
        return QWARCHIVE_READER_UNSUPPORTED;
    case QW_SEVEN_ZIP_RESOURCE_LIMIT:
        return QWARCHIVE_READER_RESOURCE_LIMIT;
    default:
        return QWARCHIVE_READER_FORMAT;
    }
}

static QwRarVisitAction qwar_rar_visit(
    void *context, const QwRarEntryView *entry) {
    QwArchiveReaderList *list = (QwArchiveReaderList *)context;
    if (qwar_append(list, entry->name, entry->name_size,
                                entry->packed_size, entry->uncompressed_size,
                                entry->compression_method,
                                entry->is_directory) != QWARCHIVE_READER_OK) {
        return QW_RAR_VISIT_STOP;
    }
    return QW_RAR_VISIT_CONTINUE;
}

static int qwar_rar(const void *data, size_t size,
                                QwArchiveReaderList *list) {
    QwRarStatus status =
        qwarchive_rar_archive_visit(data, size, NULL, qwar_rar_visit, list);
    switch (status) {
    case QW_RAR_OK:
    case QW_RAR_STOPPED:
        return QWARCHIVE_READER_OK;
    case QW_RAR_ERR_INVALID_ARGUMENT:
        return QWARCHIVE_READER_INVALID_ARGUMENT;
    case QW_RAR_ERR_OUT_OF_MEMORY:
        return QWARCHIVE_READER_OUT_OF_MEMORY;
    case QW_RAR_ERR_UNSUPPORTED:
        return QWARCHIVE_READER_UNSUPPORTED;
    case QW_RAR_ERR_RESOURCE_LIMIT:
        return QWARCHIVE_READER_RESOURCE_LIMIT;
    default:
        return QWARCHIVE_READER_FORMAT;
    }
}

int qwar_list(const void *data, size_t size, const char *format,
                          const char *password, QwArchiveReaderList *out_list) {
    int status;
    if (data == NULL || size == 0u || format == NULL || out_list == NULL) {
        return QWARCHIVE_READER_INVALID_ARGUMENT;
    }
    memset(out_list, 0, sizeof(*out_list));
    if (strcmp(format, "zip") == 0) {
        status = qwar_zip(data, size, password, out_list);
    } else if (strcmp(format, "tar") == 0) {
        status = qwar_tar(data, size, out_list);
    } else if (strcmp(format, "sevenzip") == 0 || strcmp(format, "7z") == 0) {
        status = qwar_7z(data, size, password, out_list);
    } else if (strcmp(format, "rar") == 0) {
        status = qwar_rar(data, size, out_list);
    } else {
        return QWARCHIVE_READER_UNSUPPORTED;
    }
    if (status != QWARCHIVE_READER_OK) {
        qwar_list_free(out_list);
    }
    return status;
}

void qwar_list_free(QwArchiveReaderList *list) {
    size_t index;
    if (list == NULL) {
        return;
    }
    for (index = 0; index < list->entry_count; index++) {
        free(list->entries[index].name);
    }
    free(list->entries);
    memset(list, 0, sizeof(*list));
}

