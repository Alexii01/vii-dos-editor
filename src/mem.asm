.286
.model large
jumps

    public _xms_init, _xms_free_kb, _xms_alloc, _xms_free, _xms_move

.code

    ; data lives in the code segment and is reached through CS:
    mv_struct label byte                ; the "move block" record of XMS function 0Bh (16 bytes)
    mv_len  dd 0                        ;   length in bytes (even)
    mv_sh   dw 0                        ;   source handle (0 = offset is a far pointer)
    mv_so   dd 0                        ;   source offset
    mv_dh   dw 0                        ;   destination handle
    mv_do   dd 0                        ;   destination offset
    xms_entry dd 0                      ; far entry point of the XMS driver

    ; int xms_init(void)
    _xms_init proc far
        push es
        push bx
        mov  ax, 4300h              ; is an XMS driver installed?
        int  2Fh
        cmp  al, 80h
        jne  xi_none
        mov  ax, 4310h              ; get its entry point in ES:BX
        int  2Fh
        mov  word ptr cs:xms_entry, bx
        mov  word ptr cs:xms_entry+2, es
        mov  ax, 1
        jmp  short xi_done
xi_none:
        xor  ax, ax
xi_done:
        pop  bx
        pop  es
        ret  
    _xms_init endp

    ; unsigned xms_free_kb(void)  - largest free block in KB (function 08h)
    _xms_free_kb proc far
        push bx
        push dx
        mov  ah, 08h
        call dword ptr cs:xms_entry
        pop  dx
        pop  bx
        ret  
    _xms_free_kb endp

    ; unsigned xms_alloc(unsigned kb)  - handle, or 0 on failure (function 09h)
    _xms_alloc proc far
        push bp
        mov  bp, sp
        push bx
        mov  dx, [bp+6]
        mov  ah, 09h
        call dword ptr cs:xms_entry
        cmp  ax, 1
        je   xa_ok
        xor  dx, dx                 ; failure -> handle 0
xa_ok:
        mov  ax, dx
        pop  bx
        pop  bp
        ret  
    _xms_alloc endp

    ; void xms_free(unsigned handle)  (function 0Ah)
    _xms_free proc far
        push bp
        mov  bp, sp
        push bx
        mov  dx, [bp+6]
        mov  ah, 0Ah
        call dword ptr cs:xms_entry
        pop  bx
        pop  bp
        ret  
    _xms_free endp

    ; int xms_move(unsigned long len, unsigned src_h, unsigned long src_off,
    ;              unsigned dst_h, unsigned long dst_off)          (function 0Bh)
    ; stack: [bp+6] len  [bp+10] src_h  [bp+12] src_off  [bp+16] dst_h  [bp+18] dst_off
    _xms_move proc far
        push bp
        mov  bp, sp
        push ds
        push si
        push es
        push di
        push bx
        mov  ax, [bp+6]
        mov  word ptr cs:mv_len, ax
        mov  ax, [bp+8]
        mov  word ptr cs:mv_len+2, ax
        mov  ax, [bp+10]
        mov  cs:mv_sh, ax
        mov  ax, [bp+12]
        mov  word ptr cs:mv_so, ax
        mov  ax, [bp+14]
        mov  word ptr cs:mv_so+2, ax
        mov  ax, [bp+16]
        mov  cs:mv_dh, ax
        mov  ax, [bp+18]
        mov  word ptr cs:mv_do, ax
        mov  ax, [bp+20]
        mov  word ptr cs:mv_do+2, ax
        push cs
        pop  ds
        mov  si, offset mv_struct   ; DS:SI -> the record
        mov  ah, 0Bh
        call dword ptr cs:xms_entry ; AX = 1 success, 0 failure
        pop  bx
        pop  di
        pop  es
        pop  si
        pop  ds
        pop  bp
        ret  
    _xms_move endp

end