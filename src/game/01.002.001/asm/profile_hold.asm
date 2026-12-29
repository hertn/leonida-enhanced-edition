; Lock Criminal Profile, 01.002.001: as src/asm/profile_hold.asm, but here the function (0x5E29810) keeps the entry in r14 and the action in ebx.
; Site PH_SITE `vaddss xmm0, xmm1, [r14 + 0x144]`, 9 B.
BITS 64
%define CAVE   0xE81B900
%define S      0xE81B980          ; struct ph_box, profile_hold.h; zero when the own block is made
%define EVENTS S + 0              ; u32 how often the game added points
%define HELD   S + 4              ; u32 how often they became 0
%define LAST   S + 8              ; f32 the last ones of them
%define PASSED S + 12             ; u32 let through for the story
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        inc     dword [R(EVENTS)]
        cmp     ebx, 0x3B5969E7         ; PROFILE_UP
        je      .pass
        cmp     ebx, 0xFBB59AEC         ; PROFILE_DOWN
        je      .pass
        vmovd   eax, xmm1
        add     eax, eax                ; 0 and -0: nothing to hold
        jz      .add
        vmovss  [R(LAST)], xmm1
        inc     dword [R(HELD)]
        vxorps  xmm1, xmm1, xmm1
        jmp     .add
.pass:  inc     dword [R(PASSED)]
.add:   vaddss  xmm0, xmm1, [r14 + 0x144]
        jmp     $$ + (PH_SITE + 9 - CAVE)
