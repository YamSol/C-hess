#include "test.h"

int test_failures = 0;
int test_checks = 0;

int main(void)
{
    printf("chess core tests\n");
    TEST_RUN(test_types);
    TEST_RUN(test_fen);
    TEST_RUN(test_perft);
    TEST_RUN(test_make_unmake);
    TEST_RUN(test_san);
    TEST_RUN(test_game);
    TEST_RUN(test_protocol);
    TEST_RUN(test_relay_loopback);
    TEST_RUN(test_online_loopback);
    printf("%d checks, %d failures\n", test_checks, test_failures);
    return test_failures == 0 ? 0 : 1;
}
