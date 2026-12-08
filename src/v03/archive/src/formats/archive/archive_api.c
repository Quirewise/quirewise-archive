#include "quirewise/archive/internal/archive.h"

#include "tar_native.h"
#include "zip_native.h"
#include "quirewise/types/status.h"

#include <stdlib.h>

struct QwZipArchiveReader {
    QwZipArchive archive;
};

typedef struct QwTarVisitContext {
    QwArchiveTarVisitor visitor;
    void *user_context;
    int stopped;
    int aborted;
} QwTarVisitContext;

static int qwarchive_tar_visit_adapter(void *context, const char *name,
                                        const uint8_t *data, size_t size)
{
    QwTarVisitContext *visit = (QwTarVisitContext *)context;
    QwArchiveTarVisitAction action = visit->visitor(
        visit->user_context, name, data, size);
    if (action == QWARCHIVE_TAR_CONTINUE) return QW_STATUS_OK;
    if (action == QWARCHIVE_TAR_STOP) {
        visit->stopped = 1;
        return QW_TAR_VISITOR_STOP;
    }
    visit->aborted = 1;
    return QW_STATUS_ERR_UNSUPPORTED;
}

static QwArchiveStatus qwarchive_tar_status(int status)
{
    switch (status) {
    case QW_STATUS_OK: return QWARCHIVE_OK;
    case QW_STATUS_ERR_INVALID_ARGUMENT: return QWARCHIVE_ERR_INVALID_ARGUMENT;
    case QW_STATUS_ERR_OUT_OF_MEMORY: return QWARCHIVE_ERR_OUT_OF_MEMORY;
    case QW_STATUS_ERR_RESOURCE_LIMIT: return QWARCHIVE_ERR_RESOURCE_LIMIT;
    case QW_STATUS_ERR_UNSUPPORTED: return QWARCHIVE_ERR_UNSUPPORTED;
    case QW_STATUS_ERR_FORMAT: return QWARCHIVE_ERR_FORMAT;
    default: return QWARCHIVE_ERR_FORMAT;
    }
}

uint32_t qwarchive_abi_version(void)
{
    return QUIREWISE_ARCHIVE_ARCHIVE_ABI_VERSION;
}

QwArchiveStatus qwarchive_zip_archive_open(const void *data, size_t size,
                                   QwZipArchiveReader **out_reader,
                                   const char **out_error)
{
    QwZipArchiveReader *reader;
    const char *error;

    if (out_reader) *out_reader = NULL;
    if (out_error) *out_error = NULL;
    if (!out_reader || !data || !size)
        return QWARCHIVE_ERR_INVALID_ARGUMENT;

    reader = (QwZipArchiveReader *)calloc(1u, sizeof(*reader));
    if (!reader) return QWARCHIVE_ERR_OUT_OF_MEMORY;
    if (!qwarchive_zip_reader_init_mem(&reader->archive, data, size, 0u)) {
        error = qwarchive_zip_archive_error(&reader->archive);
        if (out_error) *out_error = error;
        qwarchive_zip_reader_end(&reader->archive);
        free(reader);
        return QWARCHIVE_ERR_OPEN;
    }

    *out_reader = reader;
    return QWARCHIVE_OK;
}

void qwarchive_zip_archive_close(QwZipArchiveReader *reader)
{
    if (!reader) return;
    qwarchive_zip_reader_end(&reader->archive);
    free(reader);
}

size_t qwarchive_zip_archive_entry_count(const QwZipArchiveReader *reader)
{
    return reader ? qwarchive_zip_reader_get_num_files(&reader->archive) : 0u;
}

QwArchiveStatus qwarchive_zip_archive_get_entry(const QwZipArchiveReader *reader,
                                         size_t index,
                                         QwArchiveEntry *out_entry)
{
    const QwZipEntry *entry;
    if (out_entry) *out_entry = (QwArchiveEntry){0};
    if (!reader || !out_entry) return QWARCHIVE_ERR_INVALID_ARGUMENT;
    if (index >= reader->archive.count) return QWARCHIVE_ERR_INDEX;

    entry = &reader->archive.entries[index];
    out_entry->name_bytes = (const uint8_t *)entry->name;
    out_entry->name_size = entry->name_size;
    out_entry->compressed_size = entry->compressed_size;
    out_entry->uncompressed_size = entry->uncompressed_size;
    out_entry->crc32 = entry->crc32;
    out_entry->flags = entry->flags;
    out_entry->compression_method = entry->method;
    out_entry->is_directory = entry->is_directory;
    return QWARCHIVE_OK;
}

QwArchiveStatus qwarchive_zip_archive_extract(QwZipArchiveReader *reader,
                                       size_t index,
                                       const char *password,
                                       QwArchiveBuffer *out_buffer)
{
    void *data;
    size_t size = 0u;
    if (out_buffer) {
        out_buffer->data = NULL;
        out_buffer->size = 0u;
    }
    if (!reader || !out_buffer) return QWARCHIVE_ERR_INVALID_ARGUMENT;
    if (index >= reader->archive.count) return QWARCHIVE_ERR_INDEX;
    if (reader->archive.entries[index].is_directory ||
        !qwarchive_zip_reader_is_file_supported(&reader->archive, index)) {
        reader->archive.error = "unsupported ZIP entry";
        return QWARCHIVE_ERR_UNSUPPORTED;
    }

    data = qwarchive_zip_reader_extract_to_heap_with_password(
        &reader->archive, index, &size, password);
    if (!data) return QWARCHIVE_ERR_EXTRACT;
    out_buffer->data = (uint8_t *)data;
    out_buffer->size = size;
    return QWARCHIVE_OK;
}

QwArchiveStatus qwarchive_tar_archive_visit_ustar(const void *data, size_t size,
                                           QwArchiveTarVisitor visitor,
                                           void *visitor_context)
{
    QwTarVisitContext context = {0};
    int status;
    if (!visitor) return QWARCHIVE_ERR_INVALID_ARGUMENT;
    context.visitor = visitor;
    context.user_context = visitor_context;
    status = qwarchive_tar_visit_ustar(data, size,
                                QW_FORMAT_INPUT_RESOURCE_PROFILE_DEFAULT,
                                qwarchive_tar_visit_adapter, &context);
    if (context.stopped) return QWARCHIVE_OK;
    if (context.aborted) return QWARCHIVE_ERR_CALLBACK;
    return qwarchive_tar_status(status);
}

void qwarchive_buffer_free(QwArchiveBuffer *buffer)
{
    if (!buffer) return;
    free(buffer->data);
    buffer->data = NULL;
    buffer->size = 0u;
}

const char *qwarchive_zip_archive_last_error(const QwZipArchiveReader *reader)
{
    return reader ? qwarchive_zip_archive_error(&reader->archive) : NULL;
}

const char *qwarchive_status_string(int status)
{
    switch (status) {
    case QWARCHIVE_OK: return "ok";
    case QWARCHIVE_ERR_INVALID_ARGUMENT: return "invalid argument";
    case QWARCHIVE_ERR_OUT_OF_MEMORY: return "out of memory";
    case QWARCHIVE_ERR_OPEN: return "could not open ZIP archive";
    case QWARCHIVE_ERR_UNSUPPORTED: return "unsupported ZIP entry";
    case QWARCHIVE_ERR_EXTRACT: return "could not extract ZIP entry";
    case QWARCHIVE_ERR_INDEX: return "entry index is out of range";
    case QWARCHIVE_ERR_CALLBACK: return "TAR visitor aborted";
    case QWARCHIVE_ERR_FORMAT: return "invalid archive structure";
    case QWARCHIVE_ERR_RESOURCE_LIMIT: return "archive resource limit exceeded";
    default: return "unknown archive status";
    }
}
