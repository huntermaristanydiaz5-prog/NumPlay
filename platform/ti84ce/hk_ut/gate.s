.section .text.utgate,"ax",@progbits

.global _utenter
_utenter:

 push af
 push bc
 push de
 push hl
 push ix
 push iy
 ld hl,18
 add hl,sp
 push hl
 call _utenter_c
 pop hl
 pop iy
 pop ix
 pop hl
 pop de
 pop bc
 pop af
 ret
.global _utleave
_utleave:
 push hl
 push af
 push bc
 push de
 push hl
 push ix
 push iy
 ld hl,18
 add hl,sp
 push hl
 call _utleave_c
 pop hl
 pop iy
 pop ix
 pop hl
 pop de
 pop bc
 pop af
 ret
