; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      memory.asm
;       Purpose :   The Model 4's maps of memory
;       Date :      27th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       run.py puts where (its address) and page (the half that it changes : $20 the upper, $60 the lower) before it.
;       It is run from the other half. It shows Y or N for each thing that is right :
;
;           Banks 3 and 4 have their own memory in that half, and bank 1 or 2 is still what it was
;           Mode 1 : RAM where the ROM was. Mode 2 : the picture at F800, and RAM at 3C00. Mode 3 : RAM at F800
;           Mode 0 : the ROM again
;

        org     where
        di
        ld      sp,where
        ld      ix,3c00h
        if      page-020h
        ld      hl,07000h
        else
        ld      hl,0f000h
        endif
        ld      (hl),1
        ld      a,page
        out     (084h),a
        ld      (hl),3
        ld      a,page+010h
        out     (084h),a
        ld      (hl),4
        ld      a,page
        ld      c,3
        call    check
        ld      a,page+010h
        ld      c,4
        call    check
        xor     a
        ld      c,1
        call    check

        ld      hl,1000h
        ld      a,1
        out     (084h),a
        ld      (hl),55h
        ld      c,55h
        call    check
        ld      hl,3c00h
        ld      a,2
        out     (084h),a
        ld      (hl),66h
        ld      a,'2'
        ld      (0f800h+80),a
        ld      a,2
        ld      c,66h
        call    check
        ld      hl,0f800h
        ld      a,3
        out     (084h),a
        ld      (hl),77h
        ld      a,3
        ld      c,77h
        call    check
        ld      hl,0
        xor     a
        ld      c,0f3h
        call    check
        ld      a,'.'
        ld      (ix+0),a
stop:   jr      stop

check:  out     (084h),a
        ld      b,(hl)
        xor     a
        out     (084h),a
        ld      a,b
        cp      c
        ld      a,'Y'
        jr      z,right
        ld      a,'N'
right:  ld      (ix+0),a
        inc     ix
        ret
