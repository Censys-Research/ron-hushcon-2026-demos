// 03: target for gdb memory-searching demos.
//
// Three interesting things in one process:
//   1. a static string  - easy `find` target (whole-string search)
//   2. a binary pattern - a fake "protocol header" (not printable)
//   3. an mmap'd region - memory the loader didn't create (find still
//      works) - holds a second copy of the secret string
//
// The program prints the addresses it put things at, then idles so you can
// search at leisure.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

static const char *secret = "the magic word is: xylophone";

// A binary pattern with no printable string: 0xDE 0xC0 0xAD 0xDE + version
// bytes. Invisible to `strings`, obvious to `find /b`.
static unsigned char header[8] = { 0xDE, 0xC0, 0xAD, 0xDE, 0x02, 0x00, 0x01, 0x00 };

int main(void) {
    // mmap our own region - anonymous, RW, outside the loader's business
    void *arena = mmap(NULL, 4096, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (arena == MAP_FAILED) { perror("mmap"); return 1; }

    // stash a copy of the secret string in the mmap'd region
    memcpy(arena, secret, strlen(secret) + 1);

    printf("secret string:  %p  \"%s\"\n", secret, secret);
    printf("binary pattern: %p  (DE C0 AD DE 02 00 01 00)\n", header);
    printf("mmap'd arena:   %p  (copy of the secret at +0)\n", arena);
    printf("\nidling so you can search - press Enter to exit...\n");
    getchar();
    return 0;
}
