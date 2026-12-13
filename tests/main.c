#include "greatest.h"

extern SUITE(config_suite);
extern SUITE(util_suite);
extern SUITE(json_suite);
extern SUITE(http_suite);
extern SUITE(file_suite);
extern SUITE(sei_suite);
extern SUITE(jpeg_suite);
extern SUITE(aac_suite);
extern SUITE(ts_suite);
extern SUITE(model_conf_suite);
extern SUITE(model_find_suite);
#ifdef RSS_HAS_TLS
extern SUITE(tls_suite);
#endif

GREATEST_MAIN_DEFS();

int main(int argc, char **argv)
{
    GREATEST_MAIN_BEGIN();
    RUN_SUITE(config_suite);
    RUN_SUITE(util_suite);
    RUN_SUITE(json_suite);
    RUN_SUITE(http_suite);
    RUN_SUITE(file_suite);
    RUN_SUITE(sei_suite);
    RUN_SUITE(jpeg_suite);
    RUN_SUITE(aac_suite);
    RUN_SUITE(ts_suite);
    RUN_SUITE(model_conf_suite);
    RUN_SUITE(model_find_suite);
#ifdef RSS_HAS_TLS
    RUN_SUITE(tls_suite);
#endif
    GREATEST_MAIN_END();
}
