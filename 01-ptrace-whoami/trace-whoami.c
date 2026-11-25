// 01: the smallest useful ptrace program.
//
// What it demonstrates: ptrace is just a syscall you can call yourself.
// This forks, the child asks to be traced (PTRACE_TRACEME) and runs
// `whoami`; the parent receives a stop notification at each exec, then
// tells it to continue. That's the whole loop gdb is built on.
//
// Build: make
// Run:   ./trace-whoami
//        stagecoach

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ptrace.h>
#include <sys/wait.h>

int main(void) {
    pid_t pid = fork();

    if (pid == 0) { // child-only
        ptrace(PTRACE_TRACEME, 0, 0, 0);  // "debug me, daddy"
        execlp("whoami", "whoami", (char *)NULL);
        _exit(127);
    }

    // Parent-only
    int status;
    waitpid(pid, &status, 0);
    printf("[debugger] child exec'd into whoami\n");

    ptrace(PTRACE_CONT, pid, 0, 0); // "carry on"
    waitpid(pid, &status, 0);

    printf("[debugger] child done\n");
    return 0;
}
