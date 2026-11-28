#ifndef QUIREWISE_ARCHIVE_IMAGE_INTERNAL_H
#define QUIREWISE_ARCHIVE_IMAGE_INTERNAL_H

#include "quirewise/base/format.h"
#include "quirewise/base/page_contract.h"
#include "../../core/architecture_metadata.h"
#include "../../core/byte_utils.h"
#include "../../core/page_document.h"

#include <stddef.h>
#include <stdio.h>
#include <stdint.h>

typedef struct QwWebPAnimation QwWebPAnimation;

enum {
    QW_ICON_CONTAINER_ICO = 1,
    QW_ICON_CONTAINER_CUR = 2
};

#define QW_IMAGE_MAX_DIMENSION QW_INPUT_RESOURCE_MAX_IMAGE_DIMENSION
#define QW_IMAGE_MAX_DECODED_PIXELS QW_INPUT_RESOURCE_MAX_DECODED_PIXELS
#define QW_AVIF_MAX_OUTPUT_BYTES ((size_t)128u * 1024u * 1024u)
#define QW_HEIC_MAX_OUTPUT_BYTES ((size_t)128u * 1024u * 1024u)
#define QW_JXL_MAX_OUTPUT_BYTES ((size_t)128u * 1024u * 1024u)
#define QW_PCD_MAX_INPUT_BYTES ((size_t)64u * 1024u * 1024u)

int qwarchive_heic_probe(const void *data, size_t size);
int qwarchive_heic_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_heic_encode_page(const QwBasePageImage *page,
                        uint8_t **out_data,
                        size_t *out_size);
int qwarchive_raw_probe(const void *data, size_t size);
int qwarchive_raw_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_xcf_probe(const void *data, size_t size);
int qwarchive_xcf_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_pcd_probe(const void *data, size_t size);
int qwarchive_pcd_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_png_probe(const void *data, size_t size);
int qwarchive_png_dimensions(const void *data, size_t size,
                     uint32_t *out_width, uint32_t *out_height);
int qwarchive_png_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_bmp_probe(const void *data, size_t size);
int qwarchive_bmp_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_tga_probe(const void *data, size_t size);
int qwarchive_tga_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_pic_probe(const void *data, size_t size);
int qwarchive_pic_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_webp_probe(const void *data, size_t size);
int qwarchive_webp_parse(const void *data,
                  size_t size,
                  uint32_t *out_width,
                  uint32_t *out_height,
                  int *out_has_animation);
int qwarchive_gif_probe(const void *data, size_t size);
int qwarchive_gif_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_jpeg_probe(const void *data, size_t size);
int qwarchive_jpeg_parse(const void *data,
                  size_t size,
                  uint32_t *out_width,
                  uint32_t *out_height);
int qwarchive_psd_probe(const void *data, size_t size);
int qwarchive_psd_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_hdr_probe(const void *data, size_t size);
int qwarchive_hdr_decode_page(const void *data, size_t size, QwBasePageImage *out_page);

static inline int qwarchive_image_dimensions_within_limits(uint32_t width,
                                                    uint32_t height)
{
    return width != 0u && height != 0u &&
           width <= QW_IMAGE_MAX_DIMENSION &&
           height <= QW_IMAGE_MAX_DIMENSION &&
           (size_t)width <= QW_IMAGE_MAX_DECODED_PIXELS / (size_t)height;
}

int qwarchive_image_decode_page(const void *data,
                         size_t size,
                         QwBasePageImage *out_page);
void qwarchive_image_release_page(QwBasePageImage *page);

/* Shared lifecycle for writers that consume exactly one page image.  The
 * provider-owned page is released after every acquire, including failed
 * acquires; encoded page payloads can optionally be decoded into a temporary
 * RGB/gray image before the format-specific writer runs. */
typedef struct QwImageWriterPage {
    QwBasePageImage page;
    QwBasePageImage decoded;
    const QwBasePageImage *source;
    int acquired;
    int decoded_owned;
} QwImageWriterPage;

static inline int qwarchive_image_writer_acquire(const QwPageDocument *document,
                                          int decode_encoded,
                                          QwImageWriterPage *state)
{
    int rc;
    if (!document || !state) return QW_STATUS_ERR_INVALID_ARGUMENT;
    state->page = (QwBasePageImage){0};
    state->decoded = (QwBasePageImage){0};
    state->source = &state->page;
    state->acquired = 0;
    state->decoded_owned = 0;
    if (document->kind != QW_DOCUMENT_PAGE_SOURCE ||
        document->page_count != 1u || !document->acquire_page) {
        return QW_STATUS_ERR_UNSUPPORTED;
    }
    rc = qwarchive_page_document_acquire(document, 0u, &state->page);
    state->acquired = 1;
    if (rc != QW_STATUS_OK || !decode_encoded ||
        state->page.kind == QW_PAGE_IMAGE_GRAY8 ||
        state->page.kind == QW_PAGE_IMAGE_RGB24) {
        return rc;
    }
    rc = qwarchive_image_decode_page(state->page.data, state->page.size,
                              &state->decoded);
    if (rc == QW_STATUS_OK) {
        state->source = &state->decoded;
        state->decoded_owned = 1;
    }
    return rc;
}

static inline void qwarchive_image_writer_release(const QwPageDocument *document,
                                           QwImageWriterPage *state)
{
    if (!state) return;
    if (state->decoded_owned) qwarchive_image_release_page(&state->decoded);
    if (state->acquired && document && document->release_page) {
        qwarchive_page_document_release(document, &state->page);
    }
    state->source = NULL;
    state->acquired = 0;
    state->decoded_owned = 0;
}

static inline int qwarchive_image_stream_write(FILE *stream,
                                        const void *data,
                                        size_t size,
                                        size_t max_output_bytes,
                                        size_t *written)
{
    if (!stream || !written || (size && !data) || size > SIZE_MAX - *written) {
        return QW_STATUS_ERR_FORMAT;
    }
    if (max_output_bytes &&
        (*written > max_output_bytes || size > max_output_bytes - *written)) {
        return QW_STATUS_ERR_RESOURCE_LIMIT;
    }
    if (size && fwrite(data, 1u, size, stream) != size) return QW_STATUS_ERR_IO;
    *written += size;
    return QW_STATUS_OK;
}

int qwarchive_png_write_page_stream_payload(const QwPageDocument *document,
                                    const QwConvertOptions *options,
                                    FILE *stream,
                                    size_t max_output_bytes,
                                    size_t *out_size,
                                    size_t *out_pages);
int qwarchive_qoi_probe(const void *data, size_t size);
int qwarchive_qoi_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_qoi_encode_page(const QwBasePageImage *page,
                       uint8_t **out_data,
                       size_t *out_size);
int qwarchive_wbmp_probe(const void *data, size_t size);
int qwarchive_wbmp_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_wbmp_encode_page(const QwBasePageImage *page,
                        uint8_t **out_data,
                        size_t *out_size);
int qwarchive_pnm_probe(const void *data, size_t size);
int qwarchive_pam_probe(const void *data, size_t size);
int qwarchive_pnm_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_pnm_encode_page(const QwBasePageImage *page, int pam,
                       uint8_t **out_data, size_t *out_size);
int qwarchive_xbm_probe(const void *data, size_t size);
int qwarchive_xbm_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_xbm_encode_page(const QwBasePageImage *page,
                       uint8_t **out_data, size_t *out_size);
int qwarchive_pcx_probe(const void *data, size_t size);
int qwarchive_pcx_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_pcx_encode_page(const QwBasePageImage *page,
                       uint8_t **out_data, size_t *out_size);
int qwarchive_tga_encode_page(const QwBasePageImage *page,
                       uint8_t **out_data, size_t *out_size);
int qwarchive_pfm_probe(const void *data, size_t size);
int qwarchive_pfm_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_icns_probe(const void *data, size_t size);
int qwarchive_icns_page_count(const void *data, size_t size, size_t *out_count);
int qwarchive_icns_decode_page(const void *data, size_t size, size_t page_index,
                        QwBasePageImage *out_page);
int qwarchive_dds_probe(const void *data, size_t size);
int qwarchive_dds_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_xpm_probe(const void *data, size_t size);
int qwarchive_xpm_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_sgi_probe(const void *data, size_t size);
int qwarchive_sgi_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_ras_probe(const void *data, size_t size);
int qwarchive_ras_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_dcm_probe(const void *data, size_t size);
int qwarchive_dcm_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_psb_probe(const void *data, size_t size);
int qwarchive_psb_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_miff_probe(const void *data, size_t size);
int qwarchive_miff_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_mng_probe(const void *data, size_t size);
int qwarchive_mng_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_apng_probe(const void *data, size_t size);
int qwarchive_exr_probe(const void *data, size_t size);
int qwarchive_exr_decode_page(const void *data, size_t size, QwBasePageImage *out_page);
int qwarchive_jp2_probe(const void *data, size_t size);
int qwarchive_avif_probe(const void *data, size_t size);
int qwarchive_avif_decode_page(const void *data, size_t size,
                        QwBasePageImage *out_page);
int qwarchive_avif_encode_page(const QwBasePageImage *page,
                        uint8_t **out_data, size_t *out_size);
int qwarchive_jxl_probe(const void *data, size_t size);
int qwarchive_jxl_decode_page(const void *data, size_t size,
                       QwBasePageImage *out_page);
int qwarchive_jxl_encode_page(const QwBasePageImage *page,
                       uint8_t **out_data, size_t *out_size);
int qwarchive_ico_probe(const void *data, size_t size);
int qwarchive_cur_probe(const void *data, size_t size);
int qwarchive_icon_page_count(const void *data, size_t size, int kind,
                       size_t *out_count);
int qwarchive_icon_decode_page(const void *data, size_t size, int kind,
                        size_t page_index, QwBasePageImage *out_page);
int qwarchive_icon_encode_page(const QwBasePageImage *page, int kind,
                        uint8_t **out_data, size_t *out_size);
int qwarchive_image_name_is_supported(const char *name);
int qwarchive_webp_animation_create(const void *data, size_t size,
                             QwWebPAnimation **out_animation,
                             size_t *out_frame_count);
/* The borrowed data must outlive the animation object. */
int qwarchive_webp_animation_create_borrowed(const void *data, size_t size,
                                     QwWebPAnimation **out_animation,
                                     size_t *out_frame_count);
int qwarchive_webp_animation_read(QwWebPAnimation *animation, size_t index,
                           QwBasePageImage *out_page);
int qwarchive_webp_animation_frame_duration(const QwWebPAnimation *animation,
                                     size_t index,
                                     uint32_t *out_duration_ms);
void qwarchive_webp_animation_free(QwWebPAnimation *animation);

#endif
