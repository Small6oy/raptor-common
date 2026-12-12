/*
 * rss_model_conf.c — a detector's [motion] model keys (see the header)
 */

#include "rss_model_conf.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    rss_model_keys_t *k;
    rss_config_t *own;  /* raptor.conf */
    rss_config_t *side; /* the model's conf, NULL = none */
    const char *from;   /* where the last value came from (for messages) */
} lookup_t;

static const char *const anchor_key[3] = {"anchors_8", "anchors_16", "anchors_32"};

static rss_config_t *side_load(const char *model, char *path, size_t n)
{
    size_t len = model ? strlen(model) : 0;
    rss_config_t *side = NULL;

    if (len == 0) {
        path[0] = 0;
        return NULL;
    }
    if (len > 4 && strcmp(model + len - 4, ".bin") == 0) {
        snprintf(path, n, "%.*s.conf", (int)(len - 4), model);
        side = rss_config_load(path);
    }
    if (!side) {
        snprintf(path, n, "%s.conf", model);
        side = rss_config_load(path);
    }
    if (!side)
        path[0] = 0;
    return side;
}

/* [motion] key: raptor.conf, else the model's conf; NULL = unset in both.
 * Probes store nothing in either config. */
static const char *key_get(lookup_t *l, const char *key)
{
    const char *own = l->own ? rss_config_get_str(l->own, "motion", key, NULL) : NULL;
    const char *side = l->side ? rss_config_get_str(l->side, "motion", key, NULL) : NULL;

    if (own && *own) {
        if (side && *side)
            l->k->overridden++;
        l->from = "raptor.conf";
        return own;
    }
    if (side && *side) {
        l->k->used++;
        l->from = l->k->conf_path;
        return side;
    }
    return NULL;
}

#define WARN(l, key, v, fmt, ...)                                                                  \
    do {                                                                                           \
        (l)->k->warnings++;                                                                        \
        RSS_WARN("[motion] %s = %s (%s): " fmt, key, v, (l)->from, ##__VA_ARGS__);                 \
    } while (0)

static bool is_sep(char c)
{
    return c == ',' || c == ' ' || c == '\t';
}

/* "a, b, c" -> the first n numbers into out. Returns how many there are
 * (all of them, also past n), -1 when one is not a finite number. */
static int parse_list(const char *s, float *out, int n)
{
    int k = 0;

    for (;;) {
        while (is_sep(*s))
            s++;
        if (!*s)
            return k;
        char *end;
        float v = strtof(s, &end);
        if (end == s || !isfinite(v) || (*end && !is_sep(*end)))
            return -1;
        if (k < n)
            out[k] = v;
        k++;
        s = end;
    }
}

/* One number of percent, 0..100; anything else is left out. */
static float percent(lookup_t *l, const char *key, int def)
{
    const char *v = key_get(l, key);
    float p;

    if (!v)
        return def / 100.0f;
    if (parse_list(v, &p, 1) != 1 || p < 0.0f || p > 100.0f) {
        WARN(l, key, v, "not a percent 0..100, using %d", def);
        return def / 100.0f;
    }
    return p / 100.0f;
}

static int num_classes(lookup_t *l, int def)
{
    const char *v = key_get(l, "num_classes");
    char *end;
    long n;

    if (!v)
        return def;
    n = strtol(v, &end, 10);
    if (end == v || *end || n < 1 || n > 255) {
        WARN(l, "num_classes", v, "not a number 1..255, using %d", def);
        return def;
    }
    return (int)n;
}

/* per class, percent, in class order; missing or 0 = conf_threshold */
static void class_thresholds(lookup_t *l)
{
    const char *key = "class_thresholds";
    const char *v = key_get(l, key);
    float t[RSS_MODEL_MAX_CLASSES];
    int k;

    if (!v)
        return;
    k = parse_list(v, t, RSS_MODEL_MAX_CLASSES);
    if (k < 0) {
        WARN(l, key, v, "not a list of numbers, left out");
        return;
    }
    if (k > RSS_MODEL_MAX_CLASSES) {
        WARN(l, key, v, "%d values, only the first %d are used", k, RSS_MODEL_MAX_CLASSES);
        k = RSS_MODEL_MAX_CLASSES;
    }
    for (int i = 0; i < k; i++) {
        if (t[i] < 0.0f || t[i] > 100.0f) {
            WARN(l, key, v, "class %d: %g is not a percent 0..100, left out", i, (double)t[i]);
            continue;
        }
        l->k->class_threshold[i] = t[i] / 100.0f;
    }
}

/* (w, h) x 3 in model input pixels; a stride left out keeps the backend's */
static void anchors(lookup_t *l)
{
    for (int s = 0; s < 3; s++) {
        const char *v = key_get(l, anchor_key[s]);
        float a[6];
        int k;
        bool ok;

        if (!v)
            continue;
        k = parse_list(v, a, 6);
        ok = k == 6;
        for (int i = 0; ok && i < 6; i++)
            ok = a[i] > 0.0f && a[i] <= RSS_MODEL_ANCHOR_MAX;
        if (!ok) {
            WARN(l, anchor_key[s], v, "not 6 numbers > 0 and <= %g, the backend's anchors are used",
                 (double)RSS_MODEL_ANCHOR_MAX);
            continue;
        }
        memcpy(l->k->anchors[s], a, sizeof(a));
    }
}

/* class_names = person, pet -> names, split in place; name_at[id] = offset + 1 */
static void class_names(lookup_t *l)
{
    const char *key = "class_names";
    const char *v = key_get(l, key);
    rss_model_keys_t *k = l->k;
    size_t len;
    int n = 0;
    char *p = k->names;

    if (!v)
        return;
    len = strlen(v);
    if (len >= sizeof(k->names)) {
        WARN(l, key, v, "longer than %zu bytes, the names past that are left out",
             sizeof(k->names) - 1);
        len = sizeof(k->names) - 1; /* cut at the last comma that fits: no half names */
        while (len > 0 && v[len] != ',')
            len--;
    }
    memcpy(k->names, v, len);
    k->names[len] = 0;

    while (*p) {
        char *start = p + strspn(p, " \t");
        char *comma = start + strcspn(start, ",");
        char *e = comma;
        bool more = *comma != 0;

        while (e > start && (e[-1] == ' ' || e[-1] == '\t'))
            e--;
        *e = 0;
        if (n < RSS_MODEL_MAX_CLASSES && *start)
            k->name_at[n] = (unsigned char)(start - k->names + 1);
        n++;
        if (!more)
            break;
        p = comma + 1;
    }
    if (n > RSS_MODEL_MAX_CLASSES)
        WARN(l, key, v, "%d names, only the first %d are used", n, RSS_MODEL_MAX_CLASSES);
}

int rss_model_preprocess_parse(const char *s, rss_model_preprocess_t *out)
{
    if (!s || !*s || strcmp(s, "stretch") == 0)
        *out = RSS_MODEL_STRETCH;
    else if (strcmp(s, "letterbox") == 0)
        *out = RSS_MODEL_LETTERBOX;
    else
        return -1;
    return 0;
}

const char *rss_model_class_name(const rss_model_keys_t *keys, int class_id)
{
    if (class_id < 0 || class_id >= RSS_MODEL_MAX_CLASSES || !keys->name_at[class_id])
        return NULL;
    return keys->names + keys->name_at[class_id] - 1;
}

int rss_model_keys_load(rss_model_keys_t *keys, rss_config_t *cfg, const char *model)
{
    lookup_t l = {.k = keys, .own = cfg};
    const char *pre;
    int ret = 0;

    memset(keys, 0, sizeof(*keys));
    l.side = side_load(model, keys->conf_path, sizeof(keys->conf_path));

    keys->num_classes = num_classes(&l, 4);
    keys->conf_threshold = percent(&l, "conf_threshold", 40);
    keys->nms_threshold = percent(&l, "nms_threshold", 50);
    class_thresholds(&l);
    anchors(&l);
    class_names(&l);

    pre = key_get(&l, "preprocess");
    if (rss_model_preprocess_parse(pre, &keys->preprocess) != 0) {
        RSS_ERROR("[motion] preprocess = %s (%s): not stretch or letterbox", pre, l.from);
        keys->preprocess = RSS_MODEL_STRETCH;
        ret = -1;
    }

    if (l.side) {
        RSS_INFO("model conf %s: %d key(s) used, %d overridden by raptor.conf", keys->conf_path,
                 keys->used, keys->overridden);
        rss_config_free(l.side);
    }
    return ret;
}
