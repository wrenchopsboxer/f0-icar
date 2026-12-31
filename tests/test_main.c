#include <stdio.h>

extern int test_elm327_parser(void);
extern int test_elm327_formatter(void);

int main(void) {
    int r = 0;
    r |= test_elm327_parser();
    r |= test_elm327_formatter();
    if(r == 0) printf("all tests passed\n");
    return r ? 1 : 0;
}