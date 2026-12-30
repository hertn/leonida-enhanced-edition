; Prone row (vipatch.c prone.h): crouch pressed twice lies down, twice while lying stands up again. Crouch is whatever button the player's
; control scheme has it on (Circle, or L3 in Classic).
; The first tap is the game's own crouch action, in the list this function reads right behind the site: so it counts only where that button
; means crouch. The button is learned from it: the one that went down or up just before. The second tap is that button going down again,
; because the game holds its own second action back for 776 ms when he stood. An action within the 400 ms counts as a second tap too.
; An action that comes so soon after the last one while the button did not move is that late answer to an old press: no tap, and nothing
; is learned from it.
; The game can still lie down: its stance function has the code, crawling and the animation are there, only nothing ever allows it.
; Site PR_SITE (`call PR_WAS` in that function, which runs once a frame for the player on foot) -> call here. This makes the call
; itself and keeps its al. After a call every register but rax, rbx, rbp and r12-r15 is free; bl is set anew right behind the call.
; r15d is his stance in this frame: 0 stands, 1 crouches, 2 lies, more = something else (the game's own, never touched).
; It leaves by its return address, all five ways on are places of the same function:
;   as it is   the game goes on as always, a single tap too
;   PR_LIE     past "not allowed" with bl 0: the game itself decides (standing still enough?) and lies him down
;   PR_STAND   the game's own "stand up" at the function's end
;   PR_END     the function's way out: for 700 ms after a double tap, and at least 900 ms after its first tap, nothing here changes his
;              stance, so what the game makes of the second tap, even that late, cannot undo it. The game's action comes when the
;              button is let go: while it is still held the time goes on
; Lying and standing are only wishes: his animations take them up, and there the game asks once more whether he may (PR_MAY) before his
; stance changes, in this frame or the next.
; A double tap counts only when the first tap changed his stance: where he may not crouch nothing happens. A second tap that comes before
; that waits for it. The first tap runs before the game's own answer to it, so the stance kept is the one before the tap.
; Getting up is different: the game has one whole movement from lying to standing (1.4 s, both hands push him off the ground), and another
; one to a crouch, but from a crouch to standing it only blends the two poses. So a first tap that is passed on at once ends in a cut: the
; second one stops the movement to the crouch in its first moments, and the hands leave the ground at once. While he lies the first tap is
; therefore kept back for KEEP ms. Tapped again in that time he goes from lying to standing, else he crouches as ever, only that much later:
;   PR_CROUCH  when the time is over
;   PR_STAND   at the second tap, if the game's own question PR_MAY allows it (room above him); if not, PR_CROUCH
; Where the game's answer at the site forbids the button it is not kept, and nothing happens, as ever; one that was kept before counts, as
; it did when he crouched at once. The game looks at bits 0xC of +0x174 in his stance part too, this code does not.
; First person and lying do not go together: with a gun he stayed down, one tap of R2 fired two or three rounds, and once the view was under
; the ground (seen on the console, the game asks nobody there). So while the first-person view is on he does not lie down, two taps are two of
; the game's, and a view that is switched on while he lies gets him up:
;   PR_CROUCH  the game's own "crouch", where it goes when he aims lying. Every frame until his stance has changed
; Idea and the 400 / 700 ms: VIVR by thenayr (GPL-3.0), written anew.
; nasm -f bin -o prone.bin prone.asm
BITS 64
DEFAULT REL
%define CAVE   0xE81D400
%define S      0xE81D340          ; struct pr_box, prone.h; zero when the own block is made
%define DONE   0x00               ; u32 the crouch action in the last frame, 0 = not done; the game can leave one done for a second frame
%define FIRST  0x04               ; u32 time of the first tap, ms
%define FROM   0x08               ; u32 his stance at that tap + 1, 0 = none that counts
%define UNTIL  0x0C               ; u32 the end of the 700 ms
%define CALLS  0x10               ; u32 frames
%define DOWNS  0x14               ; u32 double taps to lie down
%define UPS    0x18               ; u32 double taps to get up
%define BUTTON 0x1C               ; u32 the button crouch is on, 0 = not known yet
%define HELD   0x20               ; u32 the pads' buttons in the last frame
%define MOVED  0x24               ; u32 the buttons that went down or up the last time
%define WHEN   0x28               ; u32 that time, ms
%define AGAIN  0x2C               ; u32 1 = tapped again, his stance has not changed yet
%define LAST   0x30               ; u32 the time that button went down or up, ms
%define KEPT   0x34               ; u32 not 0 = he lies and the first tap is kept back
%define WHOLE  0x38               ; u32 double taps that went from lying to standing in one movement
%define TWICE  400                ; ms from the first tap to the second
%define KEEP   250                ; ms the first tap is kept back while he lies
%define NEAR   100                ; ms from the button to the game's action
%define LONGEST TWICE + 700
%define LATE   900                ; ms from one action to the next: the game's late one is within it
%define AFTER  150                ; ms after the second tap is let go: the game's action is over then
%define PAD_SIZE 0x5C0
%define VIEW   0x2b95ea5e         ; the view's key in the camera registry (asm/fov_fp.asm)
%define VIEW_HASH 0x00572bd4
%define CROUCH 0x4830A7C7         ; the action: its input is INPUT_DUCK in the game's playeractions
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))
%define GO(x) add qword [rsp], (x) - (PR_SITE + 5)

        sub     rsp, 8
        call    R(PR_WAS)
        add     rsp, 8
        lea     r8, [R(S)]
        inc     dword [r8 + CALLS]
        mov     esi, [R(PR_CLOCK)]

        lea     r9, [R(PAD0)]           ; the four pads' held buttons
        mov     r10d, [r9 + 0x30]
        or      r10d, [r9 + PAD_SIZE + 0x30]
        or      r10d, [r9 + 2 * PAD_SIZE + 0x30]
        or      r10d, [r9 + 3 * PAD_SIZE + 0x30]
        mov     edx, [r8 + HELD]
        mov     [r8 + HELD], r10d
        xor     edx, r10d
        jz      .same
        test    edx, [r8 + BUTTON]
        jz      .other
        mov     [r8 + LAST], esi
.other: mov     ecx, esi
        sub     ecx, [r8 + WHEN]
        mov     [r8 + WHEN], esi
        cmp     ecx, NEAR
        jbe     .more
        and     dword [r8 + MOVED], 0
.more:  or      [r8 + MOVED], edx
.same:  and     r10d, edx               ; gone down in this frame

        mov     rdi, [R(SI_PROMPTS)]
        mov     ecx, [rdi + 0xE94]      ; the actions done in this frame
        mov     rdi, [rdi + 0xE98]
.look:  dec     ecx
        js      .looked
        mov     rdx, [rdi + rcx * 8]
        cmp     dword [rdx + 0x24], CROUCH
        jne     .look
.looked:inc     ecx                     ; 0 = crouch is none of them
        mov     edx, [r8 + DONE]
        mov     [r8 + DONE], ecx
        cmp     r15d, 2
        jne     .taps
        call    first
        je      .crouch
.taps:
        mov     edi, [r8 + UNTIL]
        sub     edi, esi
        dec     edi
        cmp     edi, LONGEST
        jb      .rest                   ; no tap counts either, and after them the last one is too old
        lea     r9d, [r15 + 1]
        mov     edi, esi
        sub     edi, [r8 + FIRST]
        cmp     dword [r8 + KEPT], 0
        je      .none
        cmp     r9d, 3
        jne     .let                    ; he is getting up already, not by us
        cmp     edi, LONGEST
        ja      .let                    ; this function did not run for a while (he aimed): too old
        and     r10d, [r8 + BUTTON]
        jz      .wait
        mov     [r8 + BUTTON], r10d     ; more than one was kept: it is this one
        mov     r11d, [r8 + FIRST]
        jmp     .both
.wait:  test    ecx, ecx
        jz      .over
        test    edx, edx
        jnz     .end                    ; the first tap's own, a second frame long
        jmp     .none                   ; the game's action: a tap too, below
.over:  cmp     edi, KEEP
        jb      .game
        and     dword [r8 + KEPT], 0
.crouch:GO(PR_CROUCH)
        ret
.let:   and     dword [r8 + KEPT], 0
.none:  test    ecx, ecx
        jz      .pad
        test    edx, edx
        jnz     .pad

        cmp     dword [r8 + BUTTON], 0  ; the game's action
        je      .learn
        cmp     edi, LATE
        jae     .learn
        mov     ecx, esi
        sub     ecx, [r8 + LAST]
        cmp     ecx, NEAR
        ja      .game                   ; the late one
.learn: mov     ecx, esi
        sub     ecx, [r8 + WHEN]
        cmp     ecx, NEAR
        ja      .known
        mov     ecx, [r8 + MOVED]
        mov     edx, ecx
        and     edx, [r8 + BUTTON]
        cmovz   edx, ecx                ; more than one moved: the one it was before
        mov     [r8 + BUTTON], edx
.known: mov     ecx, [r8 + FROM]       ; it is the first tap of the next pair in any case
        mov     r11d, [r8 + FIRST]
        mov     [r8 + FIRST], esi
        mov     [r8 + FROM], r9d
        and     dword [r8 + AGAIN], 0
        cmp     edi, TWICE
        ja      .one
        cmp     dword [r8 + KEPT], 0
        jne     .both
        cmp     ecx, r9d
        jne     .second
.one:   cmp     r9d, 3                  ; the first one, or the one before did nothing
        jne     .game
        cmp     al, 1                   ; al is still the game's answer: 0 = the button is allowed
        sbb     ecx, ecx
        mov     [r8 + KEPT], ecx
        jz      .game                   ; forbidden: nothing is kept, nor an older one
        jmp     .end
.both:  and     dword [r8 + KEPT], 0
        mov     ecx, 2
        jmp     .time

.pad:   mov     ecx, [r8 + FROM]
        mov     r11d, [r8 + FIRST]
        and     r10d, [r8 + BUTTON]
        jz      .waits
        cmp     edi, TWICE
        ja      .game
        mov     [r8 + BUTTON], r10d     ; more than one was kept: it is this one
        mov     dword [r8 + AGAIN], 1
.waits: cmp     dword [r8 + AGAIN], 0
        je      .game
        cmp     edi, LONGEST
        ja      .forget
        cmp     ecx, r9d
        je      .game
.second:
        cmp     r9d, 3
        jae     .forget                 ; he must stand or crouch now
        dec     ecx
        cmp     ecx, 2
        ja      .forget                 ; there was none, or he did something else then
        and     dword [r8 + AGAIN], 0
        cmp     ecx, 2
        je      .time                   ; he lay
        call    first
        je      .game
.time:  lea     edi, [rsi + 700]
        add     r11d, LATE
        mov     edx, r11d
        sub     edx, edi
        cmovg   edi, r11d
        mov     [r8 + UNTIL], edi
        cmp     ecx, 2
        je      .up
        inc     dword [r8 + DOWNS]
        mov     bl, 0
        GO(PR_LIE)
.game:  ret
.forget:and     dword [r8 + AGAIN], 0
        ret
.up:    inc     dword [r8 + UPS]
        dec     r9d
        jz      .end                    ; he stands already
        dec     r9d
        jz      .stand                  ; he crouches
        sub     rsp, 8
        mov     rdi, r14                ; the stance function keeps his stance part in it
        xor     esi, esi
        call    R(PR_MAY)
        add     rsp, 8
        test    al, al
        jz      .crouch
        inc     dword [R(S + WHOLE)]
.stand: GO(PR_STAND)
        ret
.rest:  mov     ecx, [r8 + BUTTON]
        test    ecx, [r8 + HELD]
        jz      .end
        blsr    ecx, ecx
        jnz     .end                    ; more than one is kept: the other one may be held for long
        cmp     edi, AFTER
        jae     .end
        lea     edi, [rsi + AFTER]
        mov     [r8 + UNTIL], edi
.end:   GO(PR_END)
        ret

; ZF = 1: first person. Only rdi changes; r9d is his stance + 1 behind it.
first:  mov     edi, [R(FOV_REG_CNT)]
        mov     r9, [R(FOV_REG_TBL)]
        test    edi, edi
        jz      .not
        test    r9, r9
        jz      .not
        dec     edi
        and     edi, VIEW_HASH
        imul    rdi, rdi, 0x110
        add     r9, rdi
        mov     edi, 16
.view:  cmp     dword [r9 + 0x10], VIEW
        je      .found
        add     r9, 0x10
        dec     edi
        jnz     .view
.not:   or      edi, -1
        jmp     .out
.found: mov     r9, [r9 + 0x18]
        test    r9, r9
        jz      .not
        cmp     dword [r9 + 0x98], 2
.out:   lea     r9d, [r15 + 1]
        ret
