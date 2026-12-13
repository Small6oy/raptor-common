CC ?= gcc
SAN ?= address
CFLAGS = -Wall -Wextra -std=c11 -D_GNU_SOURCE -g -fsanitize=$(SAN) -I../include -I../third_party/monocypher -I.
LDFLAGS = -fsanitize=$(SAN) -lm

TEST_SRCS = main.c test_config.c test_util.c test_json.c test_http.c test_file.c test_sei.c test_jpeg.c test_aac.c test_ts.c test_model_conf.c test_model_find.c
LIB_SRCS = ../src/rss_config.c ../src/rss_util.c ../src/rss_http.c ../src/rss_log.c ../src/rss_sei.c ../src/rss_sign.c ../src/rss_jpeg.c ../src/rss_aac.c ../src/rss_ts.c ../src/rss_model_conf.c ../src/rss_model_find.c ../src/cJSON.c ../third_party/monocypher/monocypher.c ../third_party/monocypher/monocypher-ed25519.c

# TLS tests need mbedTLS on the host; without it they are left out
HAVE_MBEDTLS := $(shell $(CC) -E -include mbedtls/ssl.h -x c /dev/null >/dev/null 2>&1 && echo 1)
ifeq ($(HAVE_MBEDTLS),1)
TEST_SRCS += test_tls.c
LIB_SRCS += ../src/rss_tls.c
CFLAGS += -DRSS_HAS_TLS
LDFLAGS += -lmbedtls -lmbedx509 -lmbedcrypto -lpthread
endif

tests: $(TEST_SRCS) $(LIB_SRCS) greatest.h
	$(CC) $(CFLAGS) -o $@ $(TEST_SRCS) $(LIB_SRCS) $(LDFLAGS)

test: tests
	./tests

clean:
	rm -f tests

.PHONY: test clean
