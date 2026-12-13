/*
 * rss_model_find.h -- which model file a daemon loads, and whether it may
 *
 * One copy for every daemon that runs a model (rvd's in-process detector,
 * rai), so both find the same file under the same rules (raptor-docs
 * 32-nn-pipeline-design.md, section 5). From andylee77's rvd_model.c
 * (gtxaspec/raptor#141).
 *
 * [motion] model names a path; a file name alone is a file in the image's
 * /usr/share/models. A card is searched for a file of the model's name
 * (/mnt/<device>/models) only when [rai] model_search opts in, and a model
 * found there loads only when its SHA-256 is [motion] model_sha256, unless
 * model_search = card-any, which loads it unchecked with a warning at every
 * load. Every engine parses the model as root, the vendor engines with a
 * closed parser, so a file on removable media is untrusted input.
 */

#ifndef RSS_MODEL_FIND_H
#define RSS_MODEL_FIND_H

#include <stddef.h>
#include <stdint.h>

#include "rss_common.h"

/* The image's models folder, the folders a card search looks in, and the
 * model rvd has always loaded when [motion] model is unset */
#define RSS_MODEL_IMAGE_DIR "/usr/share/models"
#define RSS_MODEL_CARD_DIRS "/mnt/*/models"
#define RSS_MODEL_DEFAULT "/usr/share/models/magik_model_yolov5.bin"

/* the largest model hashed or taken from a card */
#define RSS_MODEL_MAX_BYTES (64L * 1024 * 1024)
#define RSS_MODEL_MAX_TEXT "64 MiB"

typedef enum {
    RSS_MODEL_SEARCH_IMAGE = 0, /* the path only (default) */
    RSS_MODEL_SEARCH_CARD,      /* also a card, the model checked against model_sha256 */
    RSS_MODEL_SEARCH_CARD_ANY,  /* also a card, unchecked, with a warning */
} rss_model_search_t;

/* "image" (or empty), "card" or "card-any"; -1 for anything else */
int rss_model_search_parse(const char *s, rss_model_search_t *out);

/*
 * The model a daemon loads. path is where it was found: for logs, status and
 * the files beside it (its model.conf). load is the name the engine opens:
 * for a checked model (model_sha256 set, or a card's file) /proc/self/fd/<fd>,
 * the descriptor it was checked on, so a file put in its place after the check
 * is not what loads; otherwise path, and fd is -1. The daemon loads in-process
 * (the name is its own descriptor) and calls rss_model_close() once it will
 * not load the model again (after the load, or at exit for a daemon that
 * reloads it). load fits the HAL's model_path.
 */
typedef struct {
    char path[256];
    char load[256];
    int fd;
} rss_model_file_t;

/*
 * The model to load: model resolved (a file name alone in image_dir); else,
 * when search allows a card, a file of its name in the folders card_dirs (a
 * glob pattern) matches, in their order: a regular file itself, not a
 * symlink, of at most RSS_MODEL_MAX_BYTES. sha256 is the 64 hex digits
 * model_sha256 gives, or NULL or "" for none. When set, the first of those
 * files whose SHA-256 matches loads, the configured one first; when not, the
 * configured file loads as it is, and a card's only under
 * RSS_MODEL_SEARCH_CARD_ANY, with a warning. Logs where the model was found
 * and every refusal with its reason. Fills out and returns 0, or returns -1
 * with out->path and out->load empty and out->fd -1 (also when the path does
 * not fit in out->path).
 */
int rss_model_resolve(const char *model, rss_model_search_t search, const char *sha256,
                      const char *image_dir, const char *card_dirs, rss_model_file_t *out);

/*
 * rss_model_resolve() with the configuration's keys: [motion] model
 * (RSS_MODEL_DEFAULT when unset), [rai] model_search (a value other than the
 * three is logged and taken as image) and [motion] model_sha256, in the
 * image's and the cards' folders above. The one call a daemon makes.
 */
int rss_model_find(rss_config_t *cfg, rss_model_file_t *out);

/* Close the descriptor a found model holds, if any (after the engine's load) */
void rss_model_close(rss_model_file_t *m);

/* SHA-256 of the file at path into out (32 bytes); 0, or -1 if it cannot be read */
int rss_model_sha256_file(const char *path, uint8_t out[32]);

/* SHA-256 of a buffer into out (32 bytes) */
void rss_model_sha256(const void *data, size_t len, uint8_t out[32]);

#endif /* RSS_MODEL_FIND_H */
