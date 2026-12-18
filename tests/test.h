#ifndef TEST_H
#define TEST_H

#include <stdio.h>

extern int test_failures;
extern int test_checks;

#define TEST_CHECK(cond)                                                     \
    do {                                                                     \
        ++test_checks;                                                       \
        if (!(cond)) {                                                       \
            ++test_failures;                                                 \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

#define TEST_EQ_INT(actual, expected)                                              \
    do {                                                                           \
        long long test_a_ = (long long)(actual);                                   \
        long long test_e_ = (long long)(expected);                                 \
        ++test_checks;                                                             \
        if (test_a_ != test_e_) {                                                  \
            ++test_failures;                                                       \
            fprintf(stderr, "  FAIL %s:%d: %s == %lld, expected %lld\n",           \
                    __FILE__, __LINE__, #actual, test_a_, test_e_);                \
        }                                                                          \
    } while (0)

#define TEST_RUN(fn)                                                         \
    do {                                                                     \
        int test_before_ = test_failures;                                    \
        fn();                                                                \
        printf("%s %s\n", test_failures == test_before_ ? "PASS" : "FAIL", #fn); \
    } while (0)

#endif /* TEST_H */
