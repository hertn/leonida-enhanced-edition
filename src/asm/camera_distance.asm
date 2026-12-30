; Camera Distance and Vehicle Camera Distance rows (vipatch.c camera_distance.h): the third person camera stands nearer or further away.
; Every frame the game works out the shortest and the longest distance this camera may have. Here both are multiplied, before the game uses
; them: near, medium and far of the view button, crouching and speed keep their part in it. The game moves the camera away from a wall
; after this, so that stays right.
; The factor is one of two, on foot or in a vehicle, and 1 while a weapon is up: aiming is the game's own. It moves to a new one within a third
; of a second, by the game's own frame time, also while he stands. At 1 nothing is multiplied. A number that is none, or outside 0.7 to 2, counts as 1.
; The game keeps the distance the camera had the frame before, as long as it is between those two; only when its own data change while he
; stands it takes the same share of the new two. While the factor is on its way that
; distance has to go with it, or the camera stays at the shortest one after he aimed: the second site multiplies it by the step the factor
; made in this frame. So the camera is always at the factor times the distance the game alone would give it.
; Only for the third person camera, known by its class: another one is made of the same parts.
; rbx = the part of the camera with its distances. rdi and rsi are set for the call that comes next in the game: rax, rcx, rdx, r8 to r11,
; the flags and all xmm registers but the distances in xmm0 are free here.
; Site CD_SITE `vmulps xmm0, xmm0, [rbx + 0x10]`, 5 B -> jmp here, which does it and goes on behind it.
; Site CD_KEEP `vmovaps [rbp - 0xA0], xmm1`, 8 B -> jmp HOLD, later in the same function, no branch between the two: xmm1 = the distance the
; camera had, the second argument of the call that comes next. The copy the game stores stays its own, it is for something else. Every other
; register is kept there, the flags are free.
; nasm -f bin -o camera_distance.bin camera_distance.asm
BITS 64
%define CAVE   0xE81BD00
%define HOLD   0xE81BE50          ; the second way in
%define S      0xE81BE80          ; struct cd_box, camera_distance.h; zero when the own block is made
; two of these, on foot and in a vehicle:
%define WANT   0x00               ; f32 the factor, from the payload
%define USED   0x04               ; f32 the last one used
%define FRAMES 0x08               ; u32 how often it ran
%define OWN    0x0C               ; f32 the game's own shortest and longest distance in m, the last time
%define AT     0x14               ; f32 where the camera stood the frame before, in m
%define RIDE   0x18               ; the second one
; and for both:
%define NOW    0x30               ; f32 the factor on its way
%define STEP   0x34               ; f32 this frame's factor / the one before; 1 when it stands still
%define AIMED  0x38               ; u32 how often a weapon was up
%define OTHER  0x3C               ; u32 how often it was another camera
%define CAMERA 0xEA0              ; from the start of the camera to rbx
%define ONE    0x3F800000
%define LEAST  0x3F333333         ; 0.7
%define SPAN   0x40000000 - LEAST ; to 2.0
%define SPEED  0x3649539C         ; 0.000003 a microsecond, 3 a second
%define SHORT  5000               ; us: the frame time counts as one from 5 to 50 ms, so that a load is no jump and a 0 does not stand still
%define LONG   50000
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        vmulps  xmm0, xmm0, [rbx + 0x10]
        lea     r8, [R(S)]
        lea     rax, [R(GY_VT_TP)]
        cmp     [rbx - CAMERA], rax
        jne     .other
        mov     r9, r8
        mov     rax, [R(RADIO_OBJECT)]
        test    rax, rax
        jz      .way
        cmp     qword [rax + 0xF98], 0  ; the vehicle he sits in
        je      .way
        add     r9, RIDE
.way:   inc     dword [r9 + FRAMES]
        vmovlps [r9 + OWN], xmm0
        mov     eax, [rbx + 8]
        mov     [r9 + AT], eax

        mov     ecx, ONE                ; where the factor goes
        mov     rax, [R(GY_DIRECTOR)]
        test    rax, rax
        jz      .from
        cmp     byte [rax + 0x300], 0xFF
        je      .down
        inc     dword [r8 + AIMED]
        jmp     .from
.down:  mov     edx, [r9 + WANT]
        lea     eax, [rdx - LEAST]      ; as whole numbers: 0, a negative one and NaN are outside too
        cmp     eax, SPAN
        cmovbe  ecx, edx
.from:  mov     edx, [r8 + NOW]         ; where it is
        lea     eax, [rdx - LEAST]
        cmp     eax, SPAN
        jbe     .move
        mov     edx, ONE
.move:  vmovd   xmm5, edx
        vmovd   xmm1, ecx
        vmovd   xmm2, edx
        vsubss  xmm1, xmm1, xmm2        ; how far it still is
        mov     eax, [R(FRAME_US)]
        mov     r10d, SHORT
        cmp     eax, r10d
        cmovb   eax, r10d
        mov     r10d, LONG
        cmp     eax, r10d
        cmova   eax, r10d
        vcvtsi2ss xmm3, xmm3, eax
        mov     eax, SPEED
        vmovd   xmm4, eax
        vmulss  xmm3, xmm3, xmm4        ; how far it gets in this frame
        vmovd   eax, xmm1
        mov     edx, eax
        btr     eax, 31
        vmovd   xmm4, eax
        vucomiss xmm4, xmm3
        jbe     .there
        vmovd   eax, xmm3
        and     edx, 0x80000000
        or      eax, edx                ; the same way
        vmovd   xmm3, eax
        vaddss  xmm2, xmm2, xmm3
        vmovd   ecx, xmm2
.there: vmovd   xmm2, ecx
        vdivss  xmm2, xmm2, xmm5        ; both are from 0.7 to 2
        vmovss  [r8 + STEP], xmm2
        mov     [r8 + NOW], ecx
        mov     [r9 + USED], ecx
        cmp     ecx, ONE
        je      .back
        vbroadcastss xmm1, [r8 + NOW]
        vmulps  xmm0, xmm0, xmm1
.back:  jmp     $$ + (CD_SITE + 5 - CAVE)
.other: inc     dword [r8 + OTHER]
        mov     dword [r8 + STEP], ONE
        jmp     .back

        times HOLD - CAVE - ($ - $$) int3
        vmovaps [rbp - 0xA0], xmm1
        vmulss  xmm1, xmm1, [R(S + STEP)]
        jmp     $$ + (CD_KEEP + 8 - CAVE)
