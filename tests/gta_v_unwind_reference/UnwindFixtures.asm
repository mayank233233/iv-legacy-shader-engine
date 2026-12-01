OPTION CASEMAP:NONE

.code
PUBLIC UnwindLeafBody
PUBLIC UnwindBasicStart
PUBLIC UnwindBasicAfterPushRbp
PUBLIC UnwindBasicAfterPushRbx
PUBLIC UnwindBasicAfterAlloc
PUBLIC UnwindBasicBody
PUBLIC UnwindBasicEpilogStart
PUBLIC UnwindBasicAfterAdd
PUBLIC UnwindBasicAfterPopRbx
PUBLIC UnwindBasicAfterPopRbp
PUBLIC UnwindComplexBody

; True leaf: no stack allocation, no nonvolatile-register changes, no .pdata entry.
UnwindLeaf PROC
UnwindLeafBody LABEL BYTE
    nop
    ret
UnwindLeaf ENDP

; P0 basic frame: two nonvolatile pushes, a 72-byte allocation, and an RBP frame pointer.
UnwindBasicFrame PROC FRAME
UnwindBasicStart LABEL BYTE
    push rbp
    .pushreg rbp
UnwindBasicAfterPushRbp LABEL BYTE
    push rbx
    .pushreg rbx
UnwindBasicAfterPushRbx LABEL BYTE
    sub rsp, 48h
    .allocstack 48h
UnwindBasicAfterAlloc LABEL BYTE
    lea rbp, [rsp+20h]
    .setframe rbp, 20h
    .endprolog
UnwindBasicBody LABEL BYTE
    nop
UnwindBasicEpilogStart LABEL BYTE
    add rsp, 48h
UnwindBasicAfterAdd LABEL BYTE
    pop rbx
UnwindBasicAfterPopRbx LABEL BYTE
    pop rbp
UnwindBasicAfterPopRbp LABEL BYTE
    ret
UnwindBasicFrame ENDP

; P0 extended frame: emits ALLOC_LARGE, SAVE_NONVOL, SAVE_NONVOL_FAR,
; SAVE_XMM128 and SAVE_XMM128_FAR in addition to PUSH_NONVOL and SET_FPREG.
UnwindComplexFrame PROC FRAME
    push rbp
    .pushreg rbp
    push rbx
    .pushreg rbx
    sub rsp, 110008h
    .allocstack 110008h

    mov QWORD PTR [rsp+100h], r12
    .savereg r12, 100h
    mov QWORD PTR [rsp+80000h], r13
    .savereg r13, 80000h

    movdqa XMMWORD PTR [rsp+300h], xmm6
    .savexmm128 xmm6, 300h
    movdqa XMMWORD PTR [rsp+100000h], xmm7
    .savexmm128 xmm7, 100000h

    lea rbp, [rsp+20h]
    .setframe rbp, 20h
    .endprolog
UnwindComplexBody LABEL BYTE
    nop
    add rsp, 110008h
    pop rbx
    pop rbp
    ret
UnwindComplexFrame ENDP
END
