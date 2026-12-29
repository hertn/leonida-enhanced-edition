; Lock Criminal Profile row (vipatch.c profile_hold.h): no action moves the criminal profile of Jason or Lucia, up or down.
; Everything that happens in the game changes the score in one function (01.003.001: 0x5D32E50): crimes, good deeds, what comes back with time and
; the copy for the other one of the two. Here the points become 0 just before the game adds them. Everything behind it stays the game's: with no
; points the step stays, the scripts hear of an action without points, and the stages below the lowest step do not begin.
; Two actions go through, PROFILE_UP and PROFILE_DOWN: one step of the scripts reports only them, again and again, until the profile is where
; the story wants it. What sets the score directly, for the story or from a save, does not come here.
; xmm1 = the points, [rbp - 0x100] = the action; rax, xmm0 and the flags are free here, no other register changes.
; Site PH_SITE `vaddss xmm0, xmm1, [rbx + 0x144]`, 8 B -> jmp here, which does its work and goes on behind it. 01.002.001 has a file of its own.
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
        mov     eax, [rbp - 0x100]
        cmp     eax, 0x3B5969E7         ; PROFILE_UP
        je      .pass
        cmp     eax, 0xFBB59AEC         ; PROFILE_DOWN
        je      .pass
        vmovd   eax, xmm1
        add     eax, eax                ; 0 and -0: nothing to hold
        jz      .add
        vmovss  [R(LAST)], xmm1
        inc     dword [R(HELD)]
        vxorps  xmm1, xmm1, xmm1
        jmp     .add
.pass:  inc     dword [R(PASSED)]
.add:   vaddss  xmm0, xmm1, [rbx + 0x144]
        jmp     $$ + (PH_SITE + 8 - CAVE)
