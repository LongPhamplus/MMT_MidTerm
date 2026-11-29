#ifndef TEST_H
#define TEST_H

#include <stdio.h>

static int g_test_fail = 0;

#define CHECK(cond, desc) 
    do {
        if (cond) {
            print("[PASS] %s\n", desc);
        } else {
            print("[FAIL] %s    (%s:%d)\n", desc, __FILE__, __LINE__);
            g_test_fail++;
        }
    }

#define TEST_DONE()
    do {
        if (g_test_fail == 0) {
            print("[TEST DONE] All tests passed.\n");
        } else {
            print("[TEST DONE] %d tests failed.\n", g_test_fail);
        }
    }