; Lock Criminal Profile, 01.002.001: as src/asm/profile_hold.asm, but here the function (0x5E29810) keeps the entry in r14 and the action in ebx,
; and its 0 in xmm2 must stay.
; Site PH_SITE `vaddss xmm0, xmm1, [r14 + 0x144]`, 9 B.
BITS 64
%define CAVE   0xE81B900
%define S      0xE81B9E0          ; struct ph_box, profile_hold.h; zero when the own block is made
%define EVENTS S + 0              ; u32 how often the game added points
%define HELD   S + 4              ; u32 how often they became 0
%define LAST   S + 8              ; f32 the last ones of them
%define PASSED S + 12             ; u32 let through for the story
%define TROPHY S + 16             ; u32 held back, but counted for the trophy
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        inc     dword [R(EVENTS)]
        cmp     ebx, 0x3B5969E7         ; PROFILE_UP
        je      .pass
        cmp     ebx, 0xFBB59AEC         ; PROFILE_DOWN
        je      .pass
        vmovd   ecx, xmm1
        add     ecx, ecx                ; 0 and -0: nothing to hold
        jz      .add
        vmovss  [R(LAST)], xmm1
        inc     dword [R(HELD)]
        cmp     ebx, 0x943FC5F5         ; the one action the game never counts
        je      .hold
        vcvttss2si eax, xmm1
        test    eax, eax                ; less than a whole point does not count
        jz      .hold
        mov     rdi, [R(PLAYER_PED)]
        call    $$ + (PH_WHO - CAVE)     ; the profile of the one who is played, or 0
        test    rax, rax
        jz      .hold
        mov     eax, [rax + 4]
        cmp     eax, [r14 + 4]
        jne     .hold
        mov     rdi, [R(PH_COUNTS)]
        add     rdi, 0x60
        mov     esi, 0xE37DF98C         ; the counter
        xor     edx, edx
        mov     ecx, 2
        mov     r8, 0x100000001         ; one more
        call    $$ + (PH_COUNT - CAVE)
        inc     dword [R(TROPHY)]
.hold:  vxorps  xmm1, xmm1, xmm1
        vxorps  xmm2, xmm2, xmm2
        jmp     .add
.pass:  inc     dword [R(PASSED)]
.add:   vaddss  xmm0, xmm1, [r14 + 0x144]
        jmp     $$ + (PH_SITE + 9 - CAVE)
