OPTION CASEMAP:NONE
.const
ALIGN 16
Pattern6  DQ 1111111111111111h, 6666666666666666h
Pattern7  DQ 2222222222222222h, 7777777777777777h
Pattern8  DQ 3333333333333333h, 8888888888888888h
Pattern9  DQ 4444444444444444h, 9999999999999999h
Pattern10 DQ 5555555555555555h, 0AAAAAAAAAAAAAAAh
.code
CaptureFourU64 PROC
    mov rax, QWORD PTR [rsp+28h]
    mov QWORD PTR [rax+00h], rcx
    mov QWORD PTR [rax+08h], rdx
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    ret
CaptureFourU64 ENDP

; ABI-01: narrow signed/unsigned values are interpreted from their declared widths.
CaptureNarrow PROC
    mov rax, QWORD PTR [rsp+28h]
    movsx rcx, cl
    mov QWORD PTR [rax+00h], rcx
    movzx ecx, dx
    mov QWORD PTR [rax+08h], rcx
    movsxd r8, r8d
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    ret
CaptureNarrow ENDP

; ABI-01: verify a true pointer argument is preserved and dereferenced.
CapturePointer PROC
    mov QWORD PTR [rdx+00h], rcx
    mov rax, QWORD PTR [rcx]
    mov QWORD PTR [rdx+08h], rax
    ret
CapturePointer ENDP

; ABI-07: a C/C++ array parameter is passed as a pointer to its first element.
CaptureArray3 PROC
    mov QWORD PTR [rdx+00h], rcx
    mov eax, DWORD PTR [rcx+00h]
    mov DWORD PTR [rdx+08h], eax
    mov eax, DWORD PTR [rcx+04h]
    mov DWORD PTR [rdx+0Ch], eax
    mov eax, DWORD PTR [rcx+08h]
    mov DWORD PTR [rdx+10h], eax
    ret
CaptureArray3 ENDP
CaptureMixed PROC
    mov rax, QWORD PTR [rsp+28h]
    mov QWORD PTR [rax+00h], rcx
    movq QWORD PTR [rax+08h], xmm1
    mov QWORD PTR [rax+10h], r8
    movd DWORD PTR [rax+18h], xmm3
    ret
CaptureMixed ENDP
CaptureEightU64 PROC
    mov rax, QWORD PTR [rsp+48h]
    mov QWORD PTR [rax+00h], rcx
    mov QWORD PTR [rax+08h], rdx
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    mov rcx, QWORD PTR [rsp+28h]
    mov QWORD PTR [rax+20h], rcx
    mov rcx, QWORD PTR [rsp+30h]
    mov QWORD PTR [rax+28h], rcx
    mov rcx, QWORD PTR [rsp+38h]
    mov QWORD PTR [rax+30h], rcx
    mov rcx, QWORD PTR [rsp+40h]
    mov QWORD PTR [rax+38h], rcx
    ret
CaptureEightU64 ENDP

; ABI-03: mixed stack arguments at positions five through eight.
CaptureEightMixed PROC
    mov rax, QWORD PTR [rsp+48h]
    mov QWORD PTR [rax+00h], rcx
    movq QWORD PTR [rax+08h], xmm1
    mov QWORD PTR [rax+10h], r8
    movd DWORD PTR [rax+18h], xmm3
    mov rcx, QWORD PTR [rsp+28h]
    mov QWORD PTR [rax+20h], rcx
    mov rcx, QWORD PTR [rsp+30h]
    mov QWORD PTR [rax+28h], rcx
    mov rcx, QWORD PTR [rsp+38h]
    mov QWORD PTR [rax+30h], rcx
    mov ecx, DWORD PTR [rsp+40h]
    mov DWORD PTR [rax+38h], ecx
    ret
CaptureEightMixed ENDP
CaptureHomeSpace PROC
    mov rax, QWORD PTR [rsp+28h]
    mov QWORD PTR [rsp+08h], rcx
    mov QWORD PTR [rsp+10h], rdx
    mov QWORD PTR [rsp+18h], r8
    mov QWORD PTR [rsp+20h], r9
    mov rcx, QWORD PTR [rsp+08h]
    mov rdx, QWORD PTR [rsp+10h]
    mov r8,  QWORD PTR [rsp+18h]
    mov r9,  QWORD PTR [rsp+20h]
    mov QWORD PTR [rax+00h], rcx
    mov QWORD PTR [rax+08h], rdx
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    ret
CaptureHomeSpace ENDP

; ABI-04: the caller still provides all four home slots to a two-argument callee.
CaptureHomeSpaceOne PROC
    mov rax, rdx
    mov QWORD PTR [rsp+08h], rcx
    mov QWORD PTR [rsp+10h], rdx
    mov r8, 3333333333333333h
    mov r9, 4444444444444444h
    mov QWORD PTR [rsp+18h], r8
    mov QWORD PTR [rsp+20h], r9
    mov rcx, QWORD PTR [rsp+08h]
    mov rdx, QWORD PTR [rsp+10h]
    mov r8, QWORD PTR [rsp+18h]
    mov r9, QWORD PTR [rsp+20h]
    mov QWORD PTR [rax+00h], rcx
    mov QWORD PTR [rax+08h], rdx
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    ret
CaptureHomeSpaceOne ENDP
CaptureStackLayout PROC
    mov r10, QWORD PTR [rsp+30h]
    mov rax, rsp
    and eax, 0Fh
    mov QWORD PTR [r10+00h], rax
    mov rax, QWORD PTR [rsp+28h]
    mov QWORD PTR [r10+08h], rax
    mov rax, QWORD PTR [rsp]
    mov QWORD PTR [r10+10h], rax
    ret
CaptureStackLayout ENDP

; ABI-05: make a nested call with stack arguments from an assembly caller.
ProbeNestedStackLayout PROC FRAME
    sub rsp, 38h
    .allocstack 38h
    .endprolog
    mov QWORD PTR [rsp+20h], rcx
    mov QWORD PTR [rsp+28h], rdx
    mov rcx, 1111111111111111h
    mov rdx, 2222222222222222h
    mov r8,  3333333333333333h
    mov r9,  4444444444444444h
    call CaptureStackLayout
    add rsp, 38h
    ret
ProbeNestedStackLayout ENDP
CaptureVarArgs PROC
    ; Seven arguments: fixed integer, four varargs, one stack integer,
    ; one stack floating-point value, and the output pointer.
    mov rax, QWORD PTR [rsp+38h]
    mov QWORD PTR [rax+00h], rcx
    mov QWORD PTR [rax+08h], rdx
    mov QWORD PTR [rax+10h], r8
    mov QWORD PTR [rax+18h], r9
    movq QWORD PTR [rax+20h], xmm1
    movq QWORD PTR [rax+28h], xmm3
    mov rcx, QWORD PTR [rsp+28h]
    mov QWORD PTR [rax+30h], rcx
    mov rcx, QWORD PTR [rsp+30h]
    mov QWORD PTR [rax+38h], rcx
    ret
CaptureVarArgs ENDP
CapturePod1 PROC
    mov BYTE PTR [rdx], cl
    ret
CapturePod1 ENDP
CapturePod2 PROC
    mov WORD PTR [rdx], cx
    ret
CapturePod2 ENDP
CapturePod4 PROC
    mov DWORD PTR [rdx], ecx
    ret
CapturePod4 ENDP
CaptureM64 PROC
    mov QWORD PTR [rdx], rcx
    ret
CaptureM64 ENDP

CapturePod8 PROC
    mov QWORD PTR [rdx], rcx
    ret
CapturePod8 ENDP
CapturePod12 PROC
    mov eax, DWORD PTR [rcx+00h]
    mov DWORD PTR [rdx+00h], eax
    mov eax, DWORD PTR [rcx+04h]
    mov DWORD PTR [rdx+04h], eax
    mov eax, DWORD PTR [rcx+08h]
    mov DWORD PTR [rdx+08h], eax
    test rcx, 0Fh
    setz BYTE PTR [r8]
    ret
CapturePod12 ENDP
CaptureM128 PROC
    movdqu xmm0, XMMWORD PTR [rcx]
    movdqu XMMWORD PTR [rdx], xmm0
    test rcx, 0Fh
    setz BYTE PTR [r8]
    ret
CaptureM128 ENDP
ReturnPod1 PROC
    mov rax, rcx
    ret
ReturnPod1 ENDP
ReturnPod2 PROC
    mov rax, rcx
    ret
ReturnPod2 ENDP
ReturnPod4 PROC
    mov rax, rcx
    ret
ReturnPod4 ENDP
ReturnM64 PROC
    mov rax, rcx
    ret
ReturnM64 ENDP
ReturnPointer PROC
    mov rax, rcx
    ret
ReturnPointer ENDP

ReturnU64 PROC
    mov rax, rcx
    ret
ReturnU64 ENDP
ReturnPod8 PROC
    mov rax, rcx
    ret
ReturnPod8 ENDP
ReturnPod12 PROC
    mov DWORD PTR [rcx+00h], edx
    mov eax, edx
    xor eax, 5A5A1234h
    mov DWORD PTR [rcx+04h], eax
    mov eax, edx
    inc eax
    mov DWORD PTR [rcx+08h], eax
    mov rax, rcx
    ret
ReturnPod12 ENDP

; Capture the hidden structure-result pointer returned in RAX by ReturnPod12.
ProbeReturnPod12 PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    mov r8d, ecx
    mov rcx, rdx
    mov edx, r8d
    call ReturnPod12
    add rsp, 28h
    ret
ProbeReturnPod12 ENDP

ReturnFloat PROC
    ret
ReturnFloat ENDP
ReturnDouble PROC
    ret
ReturnDouble ENDP
ReturnM128 PROC
    movdqu xmm0, XMMWORD PTR [rcx]
    ret
ReturnM128 ENDP
ClobberVolatileGprs PROC
    mov rax, 0A1h
    mov rcx, 0A2h
    mov rdx, 0A3h
    mov r8, 0A4h
    mov r9, 0A5h
    mov r10, 0A6h
    mov r11, 0A7h
    ret
ClobberVolatileGprs ENDP
ProbeGprPreservation PROC FRAME
    push rbx
    .pushreg rbx
    push rbp
    .pushreg rbp
    push rdi
    .pushreg rdi
    push rsi
    .pushreg rsi
    push r12
    .pushreg r12
    push r13
    .pushreg r13
    push r14
    .pushreg r14
    push r15
    .pushreg r15
    sub rsp, 38h
    .allocstack 38h
    .endprolog
    mov rbx, 1111111111111111h
    mov rbp, 2222222222222222h
    mov rdi, 3333333333333333h
    mov rsi, 4444444444444444h
    mov r12, 5555555555555555h
    mov r13, 6666666666666666h
    mov r14, 7777777777777777h
    mov r15, 8888888888888888h
    ; The caller keeps two volatile values live across the call in its own frame.
    mov r10, 0B6B6B6B6B6B6B6B6h
    mov QWORD PTR [rsp+20h], r10
    mov r11, 0B7B7B7B7B7B7B7B7h
    mov QWORD PTR [rsp+28h], r11
    call ClobberVolatileGprs
    ; Restore the caller's live volatile values from its own spill slots.
    mov r10, QWORD PTR [rsp+20h]
    mov r11, QWORD PTR [rsp+28h]
    xor eax, eax
    mov r9, 0B6B6B6B6B6B6B6B6h
    cmp r10, r9
    jne gpr_volatile_r11
    or eax, 100h
gpr_volatile_r11:
    mov r9, 0B7B7B7B7B7B7B7B7h
    cmp r11, r9
    jne gpr_volatile_saved
    or eax, 200h
gpr_volatile_saved:
    mov QWORD PTR [rsp+30h], rax
    xor r10d, r10d
    mov rax, 1111111111111111h
    cmp rbx, rax
    jne gpr_check_rbp
    or r10d, 01h
gpr_check_rbp:
    mov rax, 2222222222222222h
    cmp rbp, rax
    jne gpr_check_rdi
    or r10d, 02h
gpr_check_rdi:
    mov rax, 3333333333333333h
    cmp rdi, rax
    jne gpr_check_rsi
    or r10d, 04h
gpr_check_rsi:
    mov rax, 4444444444444444h
    cmp rsi, rax
    jne gpr_check_r12
    or r10d, 08h
gpr_check_r12:
    mov rax, 5555555555555555h
    cmp r12, rax
    jne gpr_check_r13
    or r10d, 10h
gpr_check_r13:
    mov rax, 6666666666666666h
    cmp r13, rax
    jne gpr_check_r14
    or r10d, 20h
gpr_check_r14:
    mov rax, 7777777777777777h
    cmp r14, rax
    jne gpr_check_r15
    or r10d, 40h
gpr_check_r15:
    mov rax, 8888888888888888h
    cmp r15, rax
    jne gpr_restore
    or r10d, 80h
gpr_restore:
    mov eax, DWORD PTR [rsp+30h]
    or r10d, eax
gpr_restore_done:
    add rsp, 38h
    pop r15
    pop r14
    pop r13
    pop r12
    pop rsi
    pop rdi
    pop rbp
    pop rbx
    mov eax, r10d
    ret
ProbeGprPreservation ENDP
ClobberVolatileXmms PROC
    pxor xmm0, xmm0
    pcmpeqb xmm1, xmm1
    pxor xmm2, xmm2
    pcmpeqb xmm3, xmm3
    pxor xmm4, xmm4
    pcmpeqb xmm5, xmm5
    ret
ClobberVolatileXmms ENDP
ProbeXmmPreservation PROC FRAME
    sub rsp, 128h
    .allocstack 128h
    movdqa XMMWORD PTR [rsp+020h], xmm6
    .savexmm128 xmm6, 020h
    movdqa XMMWORD PTR [rsp+030h], xmm7
    .savexmm128 xmm7, 030h
    movdqa XMMWORD PTR [rsp+040h], xmm8
    .savexmm128 xmm8, 040h
    movdqa XMMWORD PTR [rsp+050h], xmm9
    .savexmm128 xmm9, 050h
    movdqa XMMWORD PTR [rsp+060h], xmm10
    .savexmm128 xmm10, 060h
    movdqa XMMWORD PTR [rsp+070h], xmm11
    .savexmm128 xmm11, 070h
    movdqa XMMWORD PTR [rsp+080h], xmm12
    .savexmm128 xmm12, 080h
    movdqa XMMWORD PTR [rsp+090h], xmm13
    .savexmm128 xmm13, 090h
    movdqa XMMWORD PTR [rsp+0A0h], xmm14
    .savexmm128 xmm14, 0A0h
    movdqa XMMWORD PTR [rsp+0B0h], xmm15
    .savexmm128 xmm15, 0B0h
    .endprolog
    movdqa xmm6, XMMWORD PTR [Pattern6]
    movdqa xmm7, XMMWORD PTR [Pattern7]
    movdqa xmm8, XMMWORD PTR [Pattern8]
    movdqa xmm9, XMMWORD PTR [Pattern9]
    movdqa xmm10, XMMWORD PTR [Pattern10]
    movdqa xmm11, XMMWORD PTR [Pattern6]
    movdqa xmm12, XMMWORD PTR [Pattern7]
    movdqa xmm13, XMMWORD PTR [Pattern8]
    movdqa xmm14, XMMWORD PTR [Pattern9]
    movdqa xmm15, XMMWORD PTR [Pattern10]

    ; This caller must spill/reload volatile XMM0-XMM5 across its helper call.
    movdqa xmm0, XMMWORD PTR [Pattern6]
    movdqa xmm1, XMMWORD PTR [Pattern7]
    movdqa xmm2, XMMWORD PTR [Pattern8]
    movdqa xmm3, XMMWORD PTR [Pattern9]
    movdqa xmm4, XMMWORD PTR [Pattern10]
    movdqa xmm5, XMMWORD PTR [Pattern6]
    movdqa XMMWORD PTR [rsp+0C0h], xmm0
    movdqa XMMWORD PTR [rsp+0D0h], xmm1
    movdqa XMMWORD PTR [rsp+0E0h], xmm2
    movdqa XMMWORD PTR [rsp+0F0h], xmm3
    movdqa XMMWORD PTR [rsp+100h], xmm4
    movdqa XMMWORD PTR [rsp+110h], xmm5
    call ClobberVolatileXmms
    xor r11d, r11d
    movdqa xmm0, xmm6
    pcmpeqb xmm0, XMMWORD PTR [Pattern6]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check7
    or r11d, 001h
xmm_check7:
    movdqa xmm0, xmm7
    pcmpeqb xmm0, XMMWORD PTR [Pattern7]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check8
    or r11d, 002h
xmm_check8:
    movdqa xmm0, xmm8
    pcmpeqb xmm0, XMMWORD PTR [Pattern8]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check9
    or r11d, 004h
xmm_check9:
    movdqa xmm0, xmm9
    pcmpeqb xmm0, XMMWORD PTR [Pattern9]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check10
    or r11d, 008h
xmm_check10:
    movdqa xmm0, xmm10
    pcmpeqb xmm0, XMMWORD PTR [Pattern10]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check11
    or r11d, 010h
xmm_check11:
    movdqa xmm0, xmm11
    pcmpeqb xmm0, XMMWORD PTR [Pattern6]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check12
    or r11d, 020h
xmm_check12:
    movdqa xmm0, xmm12
    pcmpeqb xmm0, XMMWORD PTR [Pattern7]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check13
    or r11d, 040h
xmm_check13:
    movdqa xmm0, xmm13
    pcmpeqb xmm0, XMMWORD PTR [Pattern8]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check14
    or r11d, 080h
xmm_check14:
    movdqa xmm0, xmm14
    pcmpeqb xmm0, XMMWORD PTR [Pattern9]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check15
    or r11d, 100h
xmm_check15:
    movdqa xmm0, xmm15
    pcmpeqb xmm0, XMMWORD PTR [Pattern10]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_restore
    or r11d, 200h
xmm_check_volatile0:
    movdqa xmm0, XMMWORD PTR [rsp+0C0h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern6]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check_volatile1
    or r11d, 400h
xmm_check_volatile1:
    movdqa xmm0, XMMWORD PTR [rsp+0D0h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern7]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check_volatile2
    or r11d, 800h
xmm_check_volatile2:
    movdqa xmm0, XMMWORD PTR [rsp+0E0h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern8]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check_volatile3
    or r11d, 1000h
xmm_check_volatile3:
    movdqa xmm0, XMMWORD PTR [rsp+0F0h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern9]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check_volatile4
    or r11d, 2000h
xmm_check_volatile4:
    movdqa xmm0, XMMWORD PTR [rsp+100h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern10]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_check_volatile5
    or r11d, 4000h
xmm_check_volatile5:
    movdqa xmm0, XMMWORD PTR [rsp+110h]
    pcmpeqb xmm0, XMMWORD PTR [Pattern6]
    pmovmskb eax, xmm0
    cmp eax, 0FFFFh
    jne xmm_restore
    or r11d, 8000h
xmm_restore:
    movdqa xmm6, XMMWORD PTR [rsp+020h]
    movdqa xmm7, XMMWORD PTR [rsp+030h]
    movdqa xmm8, XMMWORD PTR [rsp+040h]
    movdqa xmm9, XMMWORD PTR [rsp+050h]
    movdqa xmm10, XMMWORD PTR [rsp+060h]
    movdqa xmm11, XMMWORD PTR [rsp+070h]
    movdqa xmm12, XMMWORD PTR [rsp+080h]
    movdqa xmm13, XMMWORD PTR [rsp+090h]
    movdqa xmm14, XMMWORD PTR [rsp+0A0h]
    movdqa xmm15, XMMWORD PTR [rsp+0B0h]
    add rsp, 128h
    mov eax, r11d
    ret
ProbeXmmPreservation ENDP
X87Arithmetic PROC
    fld1
    fld1
    faddp st(1), st(0)
    fstp st(0)
    ret
X87Arithmetic ENDP
ProbeExtendedControlState PROC FRAME
    sub rsp, 48h
    .allocstack 48h
    .endprolog
    stmxcsr DWORD PTR [rsp+20h]
    fnstcw WORD PTR [rsp+24h]
    mov eax, 03F80h
    mov DWORD PTR [rsp+28h], eax
    mov WORD PTR [rsp+2Ch], 077Fh
    ldmxcsr DWORD PTR [rsp+28h]
    fldcw WORD PTR [rsp+2Ch]
    call X87Arithmetic
    stmxcsr DWORD PTR [rsp+30h]
    fnstcw WORD PTR [rsp+34h]
    xor r10d, r10d
    mov eax, DWORD PTR [rsp+30h]
    and eax, 0FFC0h
    cmp eax, 03F80h
    jne mxcsr_check_done
    or r10d, 01h
mxcsr_check_done:
    mov ax, WORD PTR [rsp+34h]
    cmp ax, 077Fh
    jne x87_check_done
    or r10d, 02h
x87_check_done:
    ldmxcsr DWORD PTR [rsp+20h]
    fldcw WORD PTR [rsp+24h]
    mov eax, r10d
    add rsp, 48h
    ret
ProbeExtendedControlState ENDP
; Simulated guest code deliberately leaves DF set at the guest-to-host boundary.
SetDirectionFlag PROC
    std
    ret
SetDirectionFlag ENDP
ProbeDirectionFlag PROC FRAME
    sub rsp, 28h
    .allocstack 28h
    .endprolog
    call SetDirectionFlag
    ; Capture the guest-visible DF before the host boundary sanitizes it.
    pushfq
    pop rax
    shr rax, 10
    and eax, 01h
    shl eax, 01h
    mov r10d, eax
    ; The native service-call bridge must never inherit a set direction flag.
    cld
    pushfq
    pop rax
    shr rax, 10
    and eax, 01h
    or eax, r10d
    add rsp, 28h
    ret
ProbeDirectionFlag ENDP
END
