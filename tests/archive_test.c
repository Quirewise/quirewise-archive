#include <stdio.h>
#include <string.h>

#include "quirewise/core/core.h"
#include "quirewise/archive/archive.h"

#ifndef QW_ARCHIVE_TEST_FIXTURE
#  define QW_ARCHIVE_TEST_FIXTURE "sample.zip"
#endif

static int fail(const char *message) {
    fprintf(stderr, "archive_test: %s\n", message);
    return 1;
}

int main(void) {
    QwError error;
    QwReadOptions options;
    QwSource source;
    QwDocument *document = NULL;
    QwReport *report = NULL;
    const QwFlowView *flow;
    const QwBlock *block;
    const QwCell *cell;
    int status;

    qw_error_clear(&error);
    status = quirewise_archive_register(&error);
    if (status != QW_STATUS_OK) {
        return fail("registration failed");
    }
    qw_read_options_init(&options);
    options.format_hint = "zip";
    options.source_path = QW_ARCHIVE_TEST_FIXTURE;
    status = qw_source_file(QW_ARCHIVE_TEST_FIXTURE, &source, &error);
    if (status != QW_STATUS_OK) {
        return fail("cannot open the ZIP fixture");
    }
    report = qw_report_create();
    if (report == NULL) {
        qw_source_close(&source);
        return fail("report allocation failed");
    }
    status = qw_read(&source, &options, &document, report);
    qw_source_close(&source);
    if (status != QW_STATUS_OK || document == NULL) {
        qw_report_destroy(report);
        return fail("ZIP listing failed");
    }
    flow = qw_document_flow(document);
    if (flow == NULL || flow->section_count == 0u ||
        flow->sections[0].block_count == 0u) {
        qw_document_free(document);
        qw_report_destroy(report);
        return fail("archive listing has no Flow table");
    }
    block = &flow->sections[0].blocks[0];
    if (block->kind != QW_BLOCK_TABLE || block->table.row_count != 2u ||
        block->table.column_count != 3u) {
        qw_document_free(document);
        qw_report_destroy(report);
        return fail("archive table dimensions are wrong");
    }
    cell = NULL;
    {
        size_t index;
        for (index = 0; index < block->table.cell_count; index++) {
            if (block->table.cells[index].row == 1u &&
                block->table.cells[index].column == 0u) {
                cell = &block->table.cells[index];
                break;
            }
        }
    }
    if (cell == NULL || cell->text == NULL ||
        strcmp(cell->text, "hello.txt") != 0) {
        qw_document_free(document);
        qw_report_destroy(report);
        return fail("archive entry name is missing");
    }
    qw_document_free(document);
    qw_report_destroy(report);
    puts("archive_test: ok");
    return 0;
}
