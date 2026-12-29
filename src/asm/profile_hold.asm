; Lock Criminal Profile row (vipatch.c profile_hold.h): no action moves the criminal profile of Jason or Lucia, up or down.
; Everything that happens in the game changes the score in one function (01.003.001: 0x5D32E50): crimes, good deeds, what comes back with time and
; the copy for the other one of the two. Here the points become 0 just before the game adds them. Everything behind it stays the game's: with no
; points the step stays, the scripts hear of an action without points, and the stages below the lowest step do not begin.
; Two actions go through, PROFILE_UP and PROFILE_DOWN: one step of the scripts reports only them, again and again, until the profile is where
; the story wants it. What sets the score directly, for the story or from a save, does not come here.
; At its end the game counts the player's actions of one whole point and more for a trophy (500). Without points it would not, so what is held
; back is counted here, under the game's own conditions and with its own two functions.
; xmm1 = the points, [rbp - 0x100] = the action, rbx = the profile. The game's next step is a call: rax, rcx, rdx, rsi, rdi, r8 to r11 and all xmm
; registers but xmm1 and the sum in xmm0 are free here. The stack is aligned, as at the function's own calls.
; Site PH_SITE `vaddss xmm0, xmm1, [rbx + 0x144]`, 8 B -> jmp here, which does its work and goes on behind it. 01.002.001 has a file of its own.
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
        mov     eax, [rbp - 0x100]
        cmp     eax, 0x3B5969E7         ; PROFILE_UP
        je      .pass
        cmp     eax, 0xFBB59AEC         ; PROFILE_DOWN
        je      .pass
        vmovd   ecx, xmm1
        add     ecx, ecx                ; 0 and -0: nothing to hold
        jz      .add
        vmovss  [R(LAST)], xmm1
        inc     dword [R(HELD)]
        cmp     eax, 0x943FC5F5         ; the one action the game never counts
        je      .hold
        vcvttss2si eax, xmm1
        test    eax, eax                ; less than a whole point does not count
        jz      .hold
        mov     rdi, [R(PLAYER_PED)]
        call    $$ + (PH_WHO - CAVE)     ; the profile of the one who is played, or 0
        test    rax, rax
        jz      .hold
        mov     eax, [rax + 4]
        cmp     eax, [rbx + 4]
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
        jmp     .add
.pass:  inc     dword [R(PASSED)]
.add:   vaddss  xmm0, xmm1, [rbx + 0x144]
        jmp     $$ + (PH_SITE + 8 - CAVE)
