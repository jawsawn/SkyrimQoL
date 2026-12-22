; Same instruction shapes as the game's physics timing function and its call site.
EXTERN s_fMaxTime:BYTE, s_fMaxTimeComplex:BYTE
EXTERN g_timeMult:DWORD, g_delta:DWORD, g_step:DWORD, g_last:DWORD, g_flag:DWORD, g_maxSteps:DWORD, g_dummy:BYTE
.code
FakeSetPhysicsTime PROC
    movaps  xmm3, xmm0
    xorps   xmm2, xmm2
    movss   DWORD PTR [g_last], xmm3
    test    dl, dl
    jne     SHORT complex_mode
    mov     eax, DWORD PTR [g_maxSteps]
    movss   xmm1, DWORD PTR [s_fMaxTime+8]
    mulss   xmm1, DWORD PTR [g_timeMult]
    movss   DWORD PTR [g_step], xmm1
    ret
complex_mode:
    movss   xmm1, DWORD PTR [s_fMaxTimeComplex+8]
    mulss   xmm1, DWORD PTR [g_timeMult]
    movss   DWORD PTR [g_step], xmm1
    ret
FakeSetPhysicsTime ENDP

FakePhysicsTick PROC
    sub     rsp, 28h
    lea     rax, g_dummy
    movss   xmm0, DWORD PTR [g_delta]
    cmp     DWORD PTR [rax+20h], 4
    sete    r8b
    cmp     DWORD PTR [g_flag], 0
    setne   dl
    call    FakeSetPhysicsTime
    add     rsp, 28h
    ret
FakePhysicsTick ENDP
END
