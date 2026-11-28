#include <ctype.h>
#include <stddef.h>
#include <string.h>

/* Archive entry classification helper. The v0.3 archive code called into the
 * image package for this predicate; keeping it local avoids an archive ->
 * image dependency and preserves the same extension set. */

static int qwarchive_has_suffix(const char *name, const char *suffix) {
    size_t name_length;
    size_t suffix_length;
    size_t index;
    if (name == NULL || suffix == NULL) {
        return 0;
    }
    name_length = strlen(name);
    suffix_length = strlen(suffix);
    if (name_length < suffix_length) {
        return 0;
    }
    name += name_length - suffix_length;
    for (index = 0; index < suffix_length; index++) {
        if (tolower((unsigned char)name[index]) != suffix[index]) {
            return 0;
        }
    }
    return 1;
}

int qwarchive_image_name_is_supported(const char *name) {
    static const char *const suffixes[] = {
        ".jpg", ".jpeg", ".png", ".gif", ".bmp", ".webp",
        ".tif", ".tiff", ".jp2", ".j2k", ".jpx", ".qoi",
        ".ppm", ".pgm", ".pbm", ".pnm", ".pam", ".wbmp",
    };
    size_t index;
    for (index = 0; index < sizeof(suffixes) / sizeof(suffixes[0]); index++) {
        if (qwarchive_has_suffix(name, suffixes[index])) {
            return 1;
        }
    }
    return 0;
}
