; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      disk.asm
;       Purpose :   Format a track, write a sector, and read it back
;       Date :      27th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       run.py puts these before it : model1 (1 or 0), format (0 doesn't write a track), writing (0 only reads), select (the drive's bits), density ($80 double),
;       track, first (the first sector), and puts the track to write at $6000.
;
;       It shows each status, and Y or N for if what was read is right :
;
;           Write track, write sector, read sector, Y, read the next sector, Y
;

buffer: equ     0a000h

        org     5200h
        di
        ld      sp,5200h
        ld      ix,3c00h
        xor     a
        call    command2                        ; Restore
        ld      a,track
        call    setdata
        ld      a,018h                          ; Seek
        call    command2
        if      format
        ld      hl,06000h
        ld      a,0f4h
        call    write
        call    hex
        endif
        if      writing
        ld      hl,buffer
fill:   ld      (hl),l
        inc     l
        jr      nz,fill
        ld      a,first
        call    setsector
        ld      hl,buffer
        ld      a,0a0h
        call    write
        call    hex
        endif
        ld      a,first
        call    readit
        ld      hl,buffer
        ld      b,0
check:  ld      a,(hl)
        cp      l
        jr      nz,wrong
        inc     hl
        djnz    check
        ld      a,'Y'
        jr      say
wrong:  ld      a,'N'
say:    call    print
        ld      a,first+1
        call    readit
        ld      hl,buffer
        ld      b,0
check2: ld      a,(hl)
        cp      0e5h
        jr      nz,wrong2
        inc     hl
        djnz    check2
        ld      a,'Y'
        jr      say2
wrong2: ld      a,'N'
say2:   call    print
        ld      a,'.'
        call    print
stop:   jr      stop

readit: call    setsector
        ld      hl,buffer
clear:  ld      (hl),0aah
        inc     l
        jr      nz,clear
        ld      a,080h
        call    read
hex:    push    af
        rrca
        rrca
        rrca
        rrca
        call    digit
        pop     af
        call    digit
        ld      a,' '
        jr      print
digit:  and     15
        add     a,'0'
        cp      '9'+1
        jr      c,print
        add     a,7
print:  ld      (ix+0),a
        inc     ix
        ret

        if      model1

choose: ld      a,select
        ld      (037e1h),a
        ret
setdata: ld     (037efh),a
        ret
setsector: ld   (037eeh),a
        ret
command2: push  af
        call    choose
        pop     af
        ld      (037ech),a
        ld      b,20
wait:   djnz    wait
wait2:  ld      a,(037ech)
        rrca
        jr      c,wait2
        ret
start:  push    af
        call    choose
        pop     af
        ld      (037ech),a
        ld      b,20
start2: djnz    start2
        ret
read:   call    start
read2:  ld      a,(037ech)
        bit     1,a
        jr      nz,read3
        rrca
        jr      c,read2
        rlca
        ret
read3:  ld      a,(037efh)
        ld      (hl),a
        inc     hl
        jr      read2
write:  call    start
write2: ld      a,(037ech)
        bit     1,a
        jr      nz,write3
        rrca
        jr      c,write2
        rlca
        ret
write3: ld      a,(hl)
        ld      (037efh),a
        inc     hl
        jr      write2

        else

choose: ld      a,select+density
        out     (0f4h),a
        ret
setdata: out    (0f3h),a
        ret
setsector: out  (0f2h),a
        ret
command2: push  af
        call    choose
        pop     af
        out     (0f0h),a
        ld      b,20
wait:   djnz    wait
wait2:  in      a,(0f0h)
        rrca
        jr      c,wait2
        ret

begin:  push    af                              ; The command in A, with an NMI to end it
        call    choose
        ld      a,0c3h
        ld      (04049h),a
        push    hl
        ld      hl,done
        ld      (0404ah),hl
        pop     hl
        ld      a,080h
        out     (0e4h),a
        ld      c,0f3h
        ld      d,select+density+040h
        pop     af
        out     (0f0h),a
        ld      b,10
begin2: djnz    begin2
        ret
read:   call    begin
read2:  in      a,(0f0h)
        and     2
        jr      z,read2
        ini
        ld      a,d
read3:  out     (0f4h),a
        ini
        jr      read3
write:  call    begin
write2: in      a,(0f0h)
        and     2
        jr      z,write2
        outi
write4: in      a,(0f0h)                        ; The second for a track isn't until its index, which is more
        and     2                               ; than the hardware waits for.
        jr      z,write4
        outi
        ld      a,d
write3: out     (0f4h),a
        outi
        jr      write3
done:   pop     hl                              ; Where it was
        xor     a
        out     (0e4h),a
        in      a,(0f0h)
        ret                                     ; From read or write

        endif
