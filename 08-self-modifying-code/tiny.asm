; Minimal self-modifying demo: copy a tiny write()/exit() shellcode
; (and its message) into an empty buffer, then execute it.
;
; Assemble: nasm -f bin -o tiny.bin tiny.asm
;
; The payload written into code_buf (7 qwords):
;   b8 01 00 00 00       mov eax, 1           ; sys_write
;   bf 01 00 00 00       mov edi, 1           ; fd = stdout
;   48 8d 35 10 00 00 00 lea rsi, [rip+0x10]  ; rsi = the message below
;   ba 10 00 00 00       mov edx, 0x10        ; length
;   0f 05                syscall              ; write(1, "hello self-mod!\n", 16)
;   b8 3c 00 00 00       mov eax, 0x3c        ; sys_exit
;   31 ff                xor edi, edi         ; exit code 0
;   0f 05                syscall
;   "hello self-mod!\n"                       ; the message itself
;   90 90 ...                                ; qword padding

BITS 64

start:
    lea     rsi, [rel code_buf]           ; where the payload goes

    movabs  rax, 0x0001bf00000001b8       ; payload qword 1
    mov     [rsi+0], rax
    movabs  rax, 0x000010358d480000       ; payload qword 2
    mov     [rsi+8], rax
    movabs  rax, 0x050f00000010ba00       ; payload qword 3
    mov     [rsi+16], rax
    movabs  rax, 0x0fff310000003cb8       ; payload qword 4
    mov     [rsi+24], rax
    movabs  rax, 0x73206f6c6c656805       ; payload qword 5
    mov     [rsi+32], rax
    movabs  rax, 0x21646f6d2d666c65       ; payload qword 6
    mov     [rsi+40], rax
    movabs  rax, 0x909090909090900a       ; payload qword 7
    mov     [rsi+48], rax

    jmp     rsi                           ; execute what we just wrote

code_buf:
    db 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0    ; 56 bytes of "allocated" space, filled at runtime
