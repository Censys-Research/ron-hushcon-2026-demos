/* vuln - a textbook stack overflow: reads stdin onto a fixed stack
 * buffer with no bounds check and no stack cookie.
 *
 *   echo -n "AAAA..." | ./vuln
 *
 * 16 bytes fills the buffer; byte 17 onward overwrites the saved return
 * address of read_input(). The win() function is right there in the
 * binary - just never called.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* noptr: never called from anywhere. Target for the return-address
 * hijack. raw syscall so no libc shenanigans in the frame. */
void win(void) {
    const char msg[] = "I WASN'T SUPPOSED TO BE HERE!!!";
    fputs(msg, stdout);
    fputc('\n', stdout);
    fflush(stdout);
    exit(0);
}

void read_input(void) {
    char buf[16];
    fread(buf, 1, 64, stdin);   /* the bug: 64 into 16 */
    puts("read_input: back from fread");
}

int main(void) {
    read_input();
    puts("main: back from read_input");
    return 0;
}
