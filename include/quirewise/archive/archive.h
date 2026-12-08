#ifndef QUIREWISE_ARCHIVE_ARCHIVE_H
#define QUIREWISE_ARCHIVE_ARCHIVE_H

/*
 * Quirewise::Archive - archive-container listing provider for the v0.4 contract.
 *
 * The restored v0.3 archive readers expose entry metadata, not a document
 * model. This T3/C provider projects the entry list into a Flow table. It is
 * read-only; the restored archive library has no writer.
 */

#include "quirewise/core/core.h"

#ifdef __cplusplus
extern "C" {
#endif

QW_API const QwProvider *quirewise_archive_provider(void);
QW_API QwStatus quirewise_archive_register(QwError *error);

#ifdef __cplusplus
}
#endif

#endif /* QUIREWISE_ARCHIVE_ARCHIVE_H */
