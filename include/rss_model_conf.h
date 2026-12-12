/*
 * rss_model_conf.h — a detector's [motion] model keys
 *
 * One parser for every daemon that runs a yolo model (rvd's in-process
 * detector, rai), so both read the same keys the same way.
 *
 * The keys: num_classes, conf_threshold, nms_threshold (percent),
 * class_thresholds (percent per class, in class order; 0 or missing =
 * conf_threshold), anchors_8 / anchors_16 / anchors_32 ((w,h) x 3 in model
 * input pixels; a stride left out keeps the backend's anchors), class_names
 * and preprocess (stretch or letterbox).
 *
 * A model's own conf supplies defaults: X.conf, else X.bin.conf, beside
 * model = X.bin (its [motion] section; thingino-ai docs/model-conf.md). A key
 * with a value in raptor.conf's [motion] wins, and an empty value there
 * counts as unset (the web UI writes empty fields).
 *
 * A value that is out of range or malformed is logged and left out (the
 * default is used instead); one that does not fit is cut. Each one counts in
 * warnings. An unknown preprocess is the one value that is refused.
 */

#ifndef RSS_MODEL_CONF_H
#define RSS_MODEL_CONF_H

#include "rss_common.h"

#define RSS_MODEL_MAX_CLASSES 16 /* classes with a threshold or name of their own */
#define RSS_MODEL_NAMES_SIZE 128 /* class_names, all of them, NUL included */
#define RSS_MODEL_ANCHOR_MAX 4096.0f

typedef enum {
    RSS_MODEL_STRETCH = 0, /* scaled to the input on each axis (default) */
    RSS_MODEL_LETTERBOX,   /* aspect kept, padded to the input */
} rss_model_preprocess_t;

typedef struct {
    int num_classes;                              /* 1..255, default 4 */
    float conf_threshold;                         /* 0..1, default 0.40 */
    float nms_threshold;                          /* 0..1, default 0.50 */
    float class_threshold[RSS_MODEL_MAX_CLASSES]; /* 0..1, 0 = conf_threshold */
    float anchors[3][6];                          /* strides 8/16/32, all 0 = backend's */
    rss_model_preprocess_t preprocess;

    /* class names; read them with rss_model_class_name() */
    char names[RSS_MODEL_NAMES_SIZE];
    unsigned char name_at[RSS_MODEL_MAX_CLASSES]; /* offset in names + 1, 0 = none */

    /* where the values came from */
    char conf_path[256]; /* the model's conf, "" = none */
    int used;            /* keys whose value came from it */
    int overridden;      /* keys it has that raptor.conf set */
    int warnings;        /* values left out or cut, each logged */
} rss_model_keys_t;

/*
 * Fill keys from cfg's [motion] and the conf beside model (model may be NULL:
 * raptor.conf alone). Logs one line with how many keys the model's conf gave
 * and how many raptor.conf overrode. -1 on an unknown preprocess (keys
 * is filled all the same, preprocess = stretch). The struct holds no
 * pointers: copy it freely.
 */
int rss_model_keys_load(rss_model_keys_t *keys, rss_config_t *cfg, const char *model);

/* Class id's name, NULL = none or out of range. */
const char *rss_model_class_name(const rss_model_keys_t *keys, int class_id);

/* Unset or empty = stretch; -1 for any other name than stretch or
 * letterbox. Whether the backend does that fit is its call. */
int rss_model_preprocess_parse(const char *s, rss_model_preprocess_t *out);

#endif /* RSS_MODEL_CONF_H */
