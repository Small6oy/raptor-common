/*
 * test_model_conf.c — the [motion] model keys: where each value comes from
 * (raptor.conf over X.conf over X.bin.conf, empty = unset), how the lists
 * parse, the preprocess refusal, and a warning for each value that is out of
 * range or does not fit.
 */

#include "greatest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "rss_model_conf.h"

static char dir[64], model[96], x_conf[96], xbin_conf[96], own_path[96];

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static void setup(void *arg)
{
    (void)arg;
    snprintf(dir, sizeof(dir), "/tmp/rss_model_conf_XXXXXX");
    if (!mkdtemp(dir))
        abort();
    snprintf(model, sizeof(model), "%s/m.bin", dir);
    snprintf(x_conf, sizeof(x_conf), "%s/m.conf", dir);
    snprintf(xbin_conf, sizeof(xbin_conf), "%s/m.bin.conf", dir);
    snprintf(own_path, sizeof(own_path), "%s/raptor.conf", dir);
}

static void teardown(void *arg)
{
    (void)arg;
    unlink(x_conf);
    unlink(xbin_conf);
    unlink(own_path);
    rmdir(dir);
}

static rss_model_keys_t r;
static int ret;

/* own_text = raptor.conf's text */
static void run(const char *own_text)
{
    write_file(own_path, own_text ? own_text : "");
    rss_config_t *own = rss_config_load(own_path);
    ret = rss_model_keys_load(&r, own, model);
    rss_config_free(own);
}

static const char *name(int id)
{
    return rss_model_class_name(&r, id);
}

#define ASSERT_PCT(want, got) ASSERT_IN_RANGE((want) / 100.0f, (got), 0.0001f)

/* ── where a value comes from ── */

TEST nothing_set_gives_the_defaults(void)
{
    run(NULL);
    ASSERT_EQ(0, ret);
    ASSERT_EQ(4, r.num_classes);
    ASSERT_PCT(40, r.conf_threshold);
    ASSERT_PCT(50, r.nms_threshold);
    ASSERT_EQ(RSS_MODEL_STRETCH, r.preprocess);
    for (int i = 0; i < RSS_MODEL_MAX_CLASSES; i++) {
        ASSERT_EQ(0.0f, r.class_threshold[i]);
        ASSERT_EQ(NULL, name(i));
    }
    for (int s = 0; s < 3; s++)
        for (int i = 0; i < 6; i++)
            ASSERT_EQ(0.0f, r.anchors[s][i]);
    ASSERT_STR_EQ("", r.conf_path);
    ASSERT_EQ(0, r.used);
    ASSERT_EQ(0, r.warnings);
    PASS();
}

TEST no_model_and_no_config(void)
{
    ASSERT_EQ(0, rss_model_keys_load(&r, NULL, NULL));
    ASSERT_EQ(4, r.num_classes);
    ASSERT_STR_EQ("", r.conf_path);
    ASSERT_EQ(NULL, name(-1));
    ASSERT_EQ(NULL, name(RSS_MODEL_MAX_CLASSES));
    PASS();
}

TEST model_conf_fills_what_raptor_conf_leaves_unset(void)
{
    write_file(x_conf, "[motion]\nnum_classes = 3\nconf_threshold = 30\nnms_threshold = 45\n");
    run("[motion]\nconf_threshold = 55\n");
    ASSERT_EQ(3, r.num_classes);
    ASSERT_PCT(55, r.conf_threshold); /* raptor.conf wins */
    ASSERT_PCT(45, r.nms_threshold);
    ASSERT_STR_EQ(x_conf, r.conf_path);
    ASSERT_EQ(2, r.used);
    ASSERT_EQ(1, r.overridden);
    PASS();
}

TEST empty_raptor_conf_value_counts_as_unset(void)
{
    write_file(x_conf, "[motion]\nconf_threshold = 30\nclass_names = person\n");
    run("[motion]\nconf_threshold =\nclass_names =\n");
    ASSERT_PCT(30, r.conf_threshold);
    ASSERT_STR_EQ("person", name(0));
    ASSERT_EQ(2, r.used);
    ASSERT_EQ(0, r.overridden);
    PASS();
}

TEST x_conf_before_x_bin_conf(void)
{
    write_file(x_conf, "[motion]\nnum_classes = 2\n");
    write_file(xbin_conf, "[motion]\nnum_classes = 7\n");
    run(NULL);
    ASSERT_EQ(2, r.num_classes);
    ASSERT_STR_EQ(x_conf, r.conf_path);

    unlink(x_conf);
    run(NULL);
    ASSERT_EQ(7, r.num_classes);
    ASSERT_STR_EQ(xbin_conf, r.conf_path);
    PASS();
}

/* ── parsing ── */

TEST lists_parse(void)
{
    write_file(x_conf, "[motion]\n"
                       "class_thresholds = 50, 0,70.5\n"
                       "anchors_16 = 30,61, 62,45, 59,119\n"
                       "class_names =  person , ,vehicle\n");
    run(NULL);
    ASSERT_EQ(0, r.warnings);
    ASSERT_PCT(50, r.class_threshold[0]);
    ASSERT_EQ(0.0f, r.class_threshold[1]);
    ASSERT_PCT(70.5f, r.class_threshold[2]);
    ASSERT_EQ(0.0f, r.class_threshold[3]);
    const float a16[6] = {30, 61, 62, 45, 59, 119};
    for (int i = 0; i < 6; i++) {
        ASSERT_EQ(0.0f, r.anchors[0][i]);
        ASSERT_EQ(a16[i], r.anchors[1][i]);
        ASSERT_EQ(0.0f, r.anchors[2][i]);
    }
    ASSERT_STR_EQ("person", name(0));
    ASSERT_EQ(NULL, name(1));
    ASSERT_STR_EQ("vehicle", name(2));
    ASSERT_EQ(NULL, name(3));
    PASS();
}

TEST keys_copy_with_their_names(void)
{
    rss_model_keys_t copy;

    run("[motion]\nclass_names = person,pet\n");
    copy = r;
    memset(&r, 0, sizeof(r));
    ASSERT_STR_EQ("person", rss_model_class_name(&copy, 0));
    ASSERT_STR_EQ("pet", rss_model_class_name(&copy, 1));
    PASS();
}

TEST preprocess_names(void)
{
    run("[motion]\npreprocess = stretch\n");
    ASSERT_EQ(0, ret);
    ASSERT_EQ(RSS_MODEL_STRETCH, r.preprocess);
    run("[motion]\npreprocess = letterbox\n");
    ASSERT_EQ(0, ret);
    ASSERT_EQ(RSS_MODEL_LETTERBOX, r.preprocess);
    PASS();
}

TEST unknown_preprocess_refused(void)
{
    run("[motion]\npreprocess = bogus\n");
    ASSERT_EQ(-1, ret);
    ASSERT_EQ(RSS_MODEL_STRETCH, r.preprocess);
    run("[motion]\npreprocess = Letterbox\n");
    ASSERT_EQ(-1, ret);
    /* from the model's conf too: the message reads the value before the free */
    write_file(x_conf, "[motion]\npreprocess = crop\n");
    run(NULL);
    ASSERT_EQ(-1, ret);
    PASS();
}

/* ── boundaries: each one warns and leaves the value out ── */

TEST threshold_outside_0_100_warns(void)
{
    run("[motion]\nconf_threshold = 150\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_PCT(40, r.conf_threshold);

    run("[motion]\nnms_threshold = -5\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_PCT(50, r.nms_threshold);

    run("[motion]\nconf_threshold = high\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_PCT(40, r.conf_threshold);

    run("[motion]\nclass_thresholds = 60, 101, -1, 100\n");
    ASSERT_EQ(2, r.warnings);
    ASSERT_PCT(60, r.class_threshold[0]);
    ASSERT_EQ(0.0f, r.class_threshold[1]);
    ASSERT_EQ(0.0f, r.class_threshold[2]);
    ASSERT_PCT(100, r.class_threshold[3]);

    run("[motion]\nclass_thresholds = 60, x\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_EQ(0.0f, r.class_threshold[0]);
    PASS();
}

TEST num_classes_not_a_number_warns(void)
{
    run("[motion]\nnum_classes = 3x\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_EQ(4, r.num_classes);
    run("[motion]\nnum_classes = 0\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_EQ(4, r.num_classes);
    PASS();
}

static int anchor_warnings(const char *line)
{
    char text[160];
    snprintf(text, sizeof(text), "[motion]\nanchors_8 = %s\n", line);
    run(text);
    for (int i = 0; i < 6; i++)
        if (r.anchors[0][i] != 0.0f)
            return -1; /* a bad line must leave the backend's anchors */
    return r.warnings;
}

TEST anchors_not_six_positive_numbers_warn(void)
{
    ASSERT_EQ(1, anchor_warnings("10,13, 16,30, 33"));        /* 5 */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,30, 33,23, 40")); /* 7 */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,0, 33,23"));      /* 0 */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,-30, 33,23"));    /* negative */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,30, 33,5000"));   /* > HAL limit */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,30, 33,nan"));    /* not finite */
    ASSERT_EQ(1, anchor_warnings("10,13, 16,30px, 33,23"));   /* junk */
    PASS();
}

TEST more_than_16_classes_warn(void)
{
    run("[motion]\nclass_thresholds = 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_PCT(16, r.class_threshold[15]);

    run("[motion]\nclass_names = a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q\n");
    ASSERT_EQ(1, r.warnings);
    ASSERT_STR_EQ("p", name(15));
    PASS();
}

TEST class_names_past_the_buffer_warn(void)
{
    char text[256] = "[motion]\nclass_names = ";
    /* 12 names of 10 bytes + 11 commas = 131 bytes > 127 */
    for (int i = 0; i < 12; i++)
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%sname%06d", i ? "," : "", i);
    strcat(text, "\n");
    run(text);
    ASSERT_EQ(1, r.warnings);
    ASSERT_STR_EQ("name000010", name(10)); /* whole names only */
    ASSERT_EQ(NULL, name(11));
    PASS();
}

SUITE(model_conf_suite)
{
    SET_SETUP(setup, NULL);
    SET_TEARDOWN(teardown, NULL);
    RUN_TEST(nothing_set_gives_the_defaults);
    RUN_TEST(no_model_and_no_config);
    RUN_TEST(model_conf_fills_what_raptor_conf_leaves_unset);
    RUN_TEST(empty_raptor_conf_value_counts_as_unset);
    RUN_TEST(x_conf_before_x_bin_conf);
    RUN_TEST(lists_parse);
    RUN_TEST(keys_copy_with_their_names);
    RUN_TEST(preprocess_names);
    RUN_TEST(unknown_preprocess_refused);
    RUN_TEST(threshold_outside_0_100_warns);
    RUN_TEST(num_classes_not_a_number_warns);
    RUN_TEST(anchors_not_six_positive_numbers_warn);
    RUN_TEST(more_than_16_classes_warn);
    RUN_TEST(class_names_past_the_buffer_warn);
    SET_SETUP(NULL, NULL);
    SET_TEARDOWN(NULL, NULL);
}
