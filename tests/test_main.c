#include <stdio.h>

extern int test_elm327_parser(void);

int main(void) {
    int r = 0;
    r |= test_elm327_parser();
    if(r == 0) printf("all tests passed\n");
    return r ? 1 : 0;
}
