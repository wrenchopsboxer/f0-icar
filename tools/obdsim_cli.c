#include <stdio.h>
#include <string.h>

// Skeleton: reads ELM327 lines from stdin, echoes to stdout. Replaced by the
// real ELM327/OBD pipeline in Task 11.
int main(void) {
    char line[512];
    while(fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = 0;
        printf("%s\n", line);
    }
    return 0;
}
