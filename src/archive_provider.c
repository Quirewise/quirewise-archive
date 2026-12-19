#include <stdio.h>
#include <string.h>

#include "quirewise/core/core.h"
#include "quirewise/archive/archive.h"

#include "archive_reader.h"

/* --------------------------------------------------------------- formats --- */

static const char *const qw_archive_formats[] = {"zip", "tar", "sevenzip",
                                                 "rar"};

static const QwExtension qw_archive_extensions[] = {
    {".zip", "zip"}, {".tar", "tar"}, {".7z", "sevenzip"}, {".rar", "rar"}};

/* ---------------------------------------------------------------- helpers --- */

static const char *qw_archive_basename(const char *path) {
    const char *slash;
    const char *backslash;
    const char *base;
    if (path == NULL) {
        return "archive";
    }
    slash = strrchr(path, '/');
    backslash = strrchr(path, '\\');
    base = path;
    if (slash != NULL && slash + 1 > base) {
        base = slash + 1;
    }
    if (backslash != NULL && backslash + 1 > base) {
        base = backslash + 1;
    }
    return base[0] != '\0' ? base : "archive";
}

static int qw_archive_status_to_core(int reader_status, QwReport *report,
                                     const char *code) {
    QwStatus status;
    switch (reader_status) {
    case QWARCHIVE_READER_INVALID_ARGUMENT:
        status = QW_STATUS_ERR_INVALID_ARGUMENT;
        break;
    case QWARCHIVE_READER_OUT_OF_MEMORY:
        status = QW_STATUS_ERR_OUT_OF_MEMORY;
        break;
    case QWARCHIVE_READER_FORMAT:
        status = QW_STATUS_ERR_FORMAT;
        break;
    case QWARCHIVE_READER_UNSUPPORTED:
        status = QW_STATUS_ERR_UNSUPPORTED;
        break;
    case QWARCHIVE_READER_RESOURCE_LIMIT:
        status = QW_STATUS_ERR_RESOURCE_LIMIT;
        break;
    default:
        status = QW_STATUS_ERR_INTERNAL;
        break;
    }
    if (report != NULL) {
        qw_report_add_error(report, status, code,
                            "the archive reader rejected the input");
    }
    return status;
}

static char *qw_archive_size_text(QwArena *arena, uint64_t value) {
    char buffer[32];
    (void)snprintf(buffer, sizeof(buffer), "%llu", (unsigned long long)value);
    return qw_arena_strdup(arena, buffer);
}

static int qw_archive_set_cell(QwArena *arena, QwBlock *block, size_t row,
                               size_t column, const char *text, int header) {
    QwCell *cell = qw_table_cell(block, row, column);
    if (cell == NULL) {
        return QW_STATUS_ERR_OUT_OF_MEMORY;
    }
    cell->row = row;
    cell->column = column;
    cell->row_span = 1u;
    cell->column_span = 1u;
    cell->is_header = header;
    cell->text = qw_arena_strdup(arena, text != NULL ? text : "");
    return cell->text != NULL ? QW_STATUS_OK : QW_STATUS_ERR_OUT_OF_MEMORY;
}

/* ------------------------------------------------------------------ read --- */

static int qw_archive_read(const QwProvider *provider, QwSource *source,
                           const QwReadOptions *options,
                           QwDocumentBuilder *builder, QwReport *report) {
    QwBuffer raw;
    QwLimits limits;
    QwError error;
    QwArchiveReaderList list;
    QwArena *arena;
    QwSection *section;
    QwBlock *table;
    QwMetadata *metadata;
    const char *format;
    const char *path;
    size_t row;
    int status;

    (void)provider;
    if (options != NULL && options->has_page_range) {
        if (report != NULL) {
            qw_report_add_error(report, QW_STATUS_ERR_UNSUPPORTED,
                                "archive/page_range_unsupported",
                                "archive listings have no pages; a page range does not apply");
        }
        return QW_STATUS_ERR_UNSUPPORTED;
    }
    format = options != NULL && options->format_hint != NULL
                 ? options->format_hint
                 : "zip";
    path = options != NULL ? options->source_path : NULL;

    qw_limits_init(&limits);
    if (options != NULL) {
        limits = options->limits;
    }
    qw_limits_apply_defaults(&limits);
    qw_buffer_init(&raw);
    qw_error_clear(&error);
    status = qw_source_read_all(source, &raw, &limits, &error);
    if (status != QW_STATUS_OK) {
        if (report != NULL) {
            qw_report_set_error(report, &error);
        }
        qw_buffer_free(&raw);
        return status;
    }

    memset(&list, 0, sizeof(list));
    status = qwar_list(
        raw.data, raw.size, format,
        options != NULL ? options->password : NULL, &list);
    if (status != QWARCHIVE_READER_OK) {
        qw_buffer_free(&raw);
        return qw_archive_status_to_core(status, report,
                                         "archive/list_failed");
    }

    status = qw_document_builder_set_source(builder, format, raw.size, path);
    if (status != QW_STATUS_OK) {
        qwar_list_free(&list);
        qw_buffer_free(&raw);
        return status;
    }
    status = qw_document_builder_enable_view(builder, QW_VIEW_FLOW);
    if (status != QW_STATUS_OK) {
        qwar_list_free(&list);
        qw_buffer_free(&raw);
        return status;
    }
    arena = qw_document_builder_arena(builder);
    metadata = qw_document_builder_metadata(builder);
    if (metadata != NULL) {
        metadata->title = qw_arena_strdup(arena, qw_archive_basename(path));
    }
    section = qw_builder_add_flow_section(builder);
    if (section == NULL) {
        qwar_list_free(&list);
        qw_buffer_free(&raw);
        return QW_STATUS_ERR_OUT_OF_MEMORY;
    }
    table = qw_flow_section_add_block(section, QW_BLOCK_TABLE);
    if (table == NULL) {
        qwar_list_free(&list);
        qw_buffer_free(&raw);
        return QW_STATUS_ERR_OUT_OF_MEMORY;
    }
    status = qw_block_init_table(table, list.entry_count + 1u, 3u, 1);
    if (status != QW_STATUS_OK) {
        qwar_list_free(&list);
        qw_buffer_free(&raw);
        return status;
    }
    status = qw_archive_set_cell(arena, table, 0u, 0u, "name", 1);
    if (status == QW_STATUS_OK) {
        status = qw_archive_set_cell(arena, table, 0u, 1u, "compressed", 1);
    }
    if (status == QW_STATUS_OK) {
        status = qw_archive_set_cell(arena, table, 0u, 2u, "uncompressed", 1);
    }
    for (row = 0; status == QW_STATUS_OK && row < list.entry_count; row++) {
        char *compressed =
            qw_archive_size_text(arena, list.entries[row].compressed_size);
        char *uncompressed =
            qw_archive_size_text(arena, list.entries[row].uncompressed_size);
        if (compressed == NULL || uncompressed == NULL) {
            status = QW_STATUS_ERR_OUT_OF_MEMORY;
            break;
        }
        status = qw_archive_set_cell(arena, table, row + 1u, 0u,
                                     list.entries[row].name, 0);
        if (status == QW_STATUS_OK) {
            status = qw_archive_set_cell(arena, table, row + 1u, 1u,
                                         compressed, 0);
        }
        if (status == QW_STATUS_OK) {
            status = qw_archive_set_cell(arena, table, row + 1u, 2u,
                                         uncompressed, 0);
        }
    }
    if (status == QW_STATUS_OK) {
        (void)qw_document_builder_add_warning(
            builder, "archive/listing_only",
            "archive contents are exposed as an entry listing; files are not extracted into the IR",
            NULL);
    }
    if (status == QW_STATUS_OK && report != NULL) {
        QwMetrics *metrics = qw_report_metrics(report);
        metrics->bytes_read = raw.size;
        metrics->blocks = 1u;
    }
    qwar_list_free(&list);
    qw_buffer_free(&raw);
    return status;
}

/* -------------------------------------------------------------- provider --- */

static const QwProvider qw_archive_provider_descriptor = {
    "archive",
    "1",
    qw_archive_formats,
    sizeof(qw_archive_formats) / sizeof(qw_archive_formats[0]),
    qw_archive_extensions,
    sizeof(qw_archive_extensions) / sizeof(qw_archive_extensions[0]),
    {QW_VIEW_MASK(QW_VIEW_FLOW), QW_TIER_T3, QW_QUALITY_C, 0, qw_archive_read},
    {NULL, 0, QW_VIEW_MASK(QW_VIEW_FLOW), QW_VIEW_MASK(QW_VIEW_FLOW), 0,
     QW_TIER_T3, QW_QUALITY_C, NULL},
    {0, 0, 0, 0, 0, 0, 0},
    {"corpus/quirewise-archive/archive@1.0", NULL, 0, "reports/quirewise-archive/archive.json"},
    NULL,
    0};

const QwProvider *quirewise_archive_provider(void) {
    return &qw_archive_provider_descriptor;
}

QwStatus quirewise_archive_register(QwError *error) {
    return qw_registry_register(&qw_archive_provider_descriptor, error);
}



