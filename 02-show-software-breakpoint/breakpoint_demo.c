#include <stdio.h>
#include <stdint.h>
#include <unistd.h>

// Address of the target function, captured at startup so the second
// dump reads the same bytes even if the program is attached later.
static void *g_target_addr;

// A watched variable for the watchpoint part of the demo.
static volatile int counter = 0;

static void dump_bytes(void *addr, int n) {
    unsigned char *p = (unsigned char *)addr;
    printf("  %p:", addr);
    for (int i = 0; i < n; i++) {
        printf(" %02x", p[i]);
    }
    printf("\n");
}

void bump(void) {
    counter = counter + 1;
}

void target(void) {
    printf("target() says hello\n");
}

int main(void) {
    g_target_addr = (void *)&target;

    printf("target function is at %p\n", g_target_addr);
    printf("counter variable is at %p\n", (void *)&counter);

    printf("first 8 bytes of target() at startup:\n");
    dump_bytes(g_target_addr, 8);

    printf("you have 5 seconds to set your breakpoint/watchpoint...\n");
    sleep(5);

    printf("first 8 bytes of target() after the wait:\n");
    dump_bytes(g_target_addr, 8);

    printf("counter before: %d\n", counter);
    bump();
    bump();
    bump();
    printf("counter after: %d\n", counter);

    return 0;
}
