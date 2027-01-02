; Jason's Look and Lucia's Look rows and the three for hair and beard alone (faces.h): another person's own hair, beard and their colours, for the two
; players only.
; A cut is a piece number that many people wear, so its record cannot be changed as a face's can. Here one thing is changed for one body: when
; the game dresses somebody it makes one result for each piece, looks the piece's record up and copies four numbers of the drawing (model,
; picture, relief, material) into the result, each one only while it is still 0. The call of that lookup comes here first: for a piece of hair
; or beard of Jason or Lucia the four are put in before the game looks, and it keeps them.
; No piece number changes, not in the job either: the game takes the pieces for the next change of clothes from there, and scripts read them.
; The colours are lines in the job's list (kind of piece, name of the colour), which is complete before the first result; the game reads it for each
; result, and once more when the hair is drawn. The hair's line gets the other person's name. The beard's, which Jason wears for a coloured one, gets 0:
; then the game takes the colour that belongs to the beard's model, as it does for the other person, who has no such line. Who has one (the Skunk Ape) gets
; his name into it, and so has a dyed one (DYED). Where Jason has no line for the beard, the one for his lashes is made one: a line more would need room in the game's list.
; Hair and beard are chosen apart. Who somebody is: only Jason and Lucia have these head pieces. Jason has another one with one set of clothes;
; there he keeps his own face (faces.h) and so his own hair.
; Only a cut in its usual form is changed. "Hidden" stays hidden, and a form for under a hat or a mask stays the player's own.
; A cut also paints short hair on the skin, a picture named in its record: the other person's comes along, or the player's own shows where the other
; one is bald. The game asks for that entry and 14 others in one call (SKIN); the answer is changed behind it, also for a hidden cut. For a beard
; the entry with that picture's colour too; the hair's is found by its line.
; Two sites, both calls: LH_SITE `call LH_FIND`, 5 B, the first lookup for a new result. rdi, rsi = the lookup's arguments, rdx = the piece, r11 =
; the job, r15 = the result. LH_SKIN `call LH_ENTRIES`, 5 B: rdi = the list {u32 room, u32 count, {u32 key, u64 where the answer goes at +8}[]},
; on the caller's stack, rbx = the caller's frame with the job at +0 and the result at +0x10. All registers a call may change are free, and the flags.
; On the game's worker threads, several at a time: nothing is kept here, what is read changes in one write (SEL) or only while nobody can choose
; it (the slots).
; nasm -f bin -o looks_hair.bin looks_hair.asm
BITS 64
DEFAULT REL
%define CAVE   0xE81DF80
%define S      0xE81E200          ; struct lh_box, looks_hair.h; zero when the own block is made
%define SEL    S                  ; for Jason, for Lucia: u16 whose slot for the hair, u16 for the beard, 1 to SLOTS, 0 = the player's own
%define DONE   S + 0x08           ; u32 how many pieces got other numbers
%define BROW   S + 0x0C           ; u32 the colour of Lucia's brows, which are on a piece many people wear; 0 = her own
%define DYED   S + 0x790          ; u32 a bit for each slot, 1 to SLOTS: a beard that paints on the skin has that colour itself too, by a piece its owner wears
%define SLOT   S + 0x10           ; the slots: u64 hair[4], u64 beard[4], u32 colour, u32 picture on the skin for the hair, for the beard, u32 its colour, or with no such picture the beard's own colour
%define SLOTS  24
%define HERS   12                 ; the slots behind this one are Lucia's
%define SIZE   0x50
%define MANY   255                ; the most pieces the job's own steps can count
%define PIECES 0x114              ; in the job: u32 how many, u64 their list at +4: 24 B each, +0 number, +8 form, +0xC kind
%define COLOURS 0x2AC             ; u32 how many numbers, u64 their list at +4: a kind of piece and the colour's name in turn
%define FORM   0x3C               ; in a result
%define KIND   0x54
%define HAIR   0x864B03AE
%define BEARD  0x44D2709F
%define LASHES 0x83A664E7
%define BROWS  0x7C50AD43
%define USUAL  0x44E21C90         ; the form of a cut without hat or mask
%define HIDDEN 0x612D31EA
%define TINT   0xF7B14EB8         ; the entry with the colour of the picture on the skin when no line names one, the second in the list
%define PAINT  0x023E5A2F         ; the entry with that picture, the third
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))

piece:  call    who
        test    eax, eax
        jz      .game
        push    rax
        movzx   eax, ax
        call    slot
        jz      .beard
        mov     eax, HAIR           ; at the first result already, whatever piece it is
        mov     r9d, [r8 + 0x40]
        test    r9d, r9d
        jz      .hair
        call    line
.hair:  cmp     word [rsp], HERS
        jbe     .cut
        mov     r9d, [R(BROW)]
        test    r9d, r9d
        jz      .cut
        mov     eax, BROWS
        call    line
.cut:   cmp     dword [rdx + 0xC], HAIR
        je      .usual
.beard: cmp     dword [rdx + 0xC], BEARD
        jne     .out
        mov     eax, [rsp]
        shr     eax, 16
        call    slot
        jz      .out
        cmp     dword [rdx + 8], HIDDEN
        je      .own
        cmp     dword [rdx + 8], USUAL
        jne     .out
.own:   movzx   ecx, word [rsp + 2]
        bt      dword [R(DYED)], ecx
        mov     eax, BEARD
        mov     r9d, [r8 + 0x4C]
        jc      .dyed
        cmp     dword [r8 + 0x48], 0
        je      .tell
        xor     r9d, r9d
.dyed:  call    line
        jmp     .told
.tell:  call    line
        jz      .told
        test    r9d, r9d
        jz      .told
        mov     eax, LASHES
        call    line
        jnz     .told
        mov     dword [r10 + rcx * 4], BEARD
.told:  add     r8, 0x20
.usual: cmp     dword [rdx + 8], USUAL
        jne     .out
        mov     rax, [r8]
        mov     rcx, [r8 + 8]
        mov     r9, [r8 + 0x10]
        mov     r10, [r8 + 0x18]
        mov     [r15 + 0x10], rax
        mov     [r15 + 0x18], rcx
        mov     [r15 + 0x20], r9
        mov     [r15 + 0x28], r10
        lock inc dword [R(DONE)]
.out:   pop     rax
.game:  jmp     R(LH_FIND)

; r11 = the job -> eax = what is chosen for the one it dresses: hair, beard << 16; 0 = nothing. Changes rcx, r8, r9
who:    mov     rax, [R(SEL)]
        test    rax, rax
        jz      .none
        mov     ecx, [r11 + PIECES]
        mov     r8, [r11 + PIECES + 4]
        lea     r9d, [rcx - 1]
        cmp     r9d, MANY
        jae     .none
        test    r8, r8
        jz      .none
.next:  mov     r9d, [r8]
        cmp     r9d, 0x1FFA54DC
        je      .found
        cmp     r9d, 0x144E6EE3
        je      .lucia
        cmp     r9d, 0xA4EE28A8
        je      .lucia
        add     r8, 24
        dec     ecx
        jnz     .next
.none:  xor     eax, eax
        ret
.lucia: shr     rax, 32
.found: ret

; eax = a number of a slot -> r8 = the slot; ZF = none, or nobody has written it. Changes rax
slot:   dec     eax
        cmp     eax, SLOTS
        jae     .none
        imul    eax, eax, SIZE
        lea     r8, [R(SLOT)]
        add     r8, rax
        cmp     qword [r8], 0
        ret
.none:  cmp     eax, eax
        ret

; the job's (r11) line for this kind of piece (eax), when it has one, gets the colour r9d: ZF, and it is at r10 + rcx * 4. ZF too without any list. Changes rcx, r10
line:   mov     ecx, [r11 + COLOURS]
        mov     r10, [r11 + COLOURS + 4]
        test    r10, r10
        jz      .none
        cmp     ecx, 2 * MANY
        ja      .none
        and     ecx, -2
.next:  sub     ecx, 2
        js      .none
        cmp     [r10 + rcx * 4], eax
        jne     .next
        mov     [r10 + rcx * 4 + 4], r9d
.none:  ret

        times   0x1B0 - ($ - $$) int3
skin:   push    rdi
        call    R(LH_ENTRIES)
        pop     rdi
        mov     r11, [rbx]
        call    who
        test    eax, eax
        jz      .out
        cmp     dword [rdi + 0x28], PAINT
        jne     .out
        mov     r10, [rbx + 0x10]
        cmp     dword [r10 + FORM], USUAL
        je      .kind
        cmp     dword [r10 + FORM], HIDDEN
        jne     .out
.kind:  cmp     dword [r10 + KIND], HAIR
        je      .hair
        cmp     dword [r10 + KIND], BEARD
        jne     .out
        shr     eax, 16
        call    slot
        jz      .out
        mov     ecx, [r8 + 0x48]
        cmp     dword [rdi + 0x18], TINT
        jne     .put
        mov     r9d, [r8 + 0x4C]
        mov     rax, [rdi + 0x20]
        mov     [rax], r9d
        jmp     .put
.hair:  movzx   eax, ax
        call    slot
        jz      .out
        mov     ecx, [r8 + 0x44]
.put:   mov     rax, [rdi + 0x30]
        mov     [rax], ecx
.out:   ret
