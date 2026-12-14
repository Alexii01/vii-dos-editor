.286
.model large
jumps

    public _pix_set_palette, _pix_pal565, _pix_rgb565, _pix_swap_rb

.code

    lut_tab dw 256 dup(0)               ; palette -> RGB565, kept in the code segment (reached via CS:)

    ; void pix_set_palette(const unsigned far *lut)      256 words
    _pix_set_palette proc far
        push bp
        mov  bp, sp
        push ds
        push si
        push di
        push es
        lds  si, dword ptr [bp+6]
        push cs
        pop  es
        mov  di, offset lut_tab
        mov  cx, 256
        cld  
        rep  movsw
        pop  es
        pop  di
        pop  si
        pop  ds
        pop  bp
        ret  
    _pix_set_palette endp

    ; void pix_pal565(const unsigned char far *src, unsigned far *dst, unsigned n, unsigned step)
    _pix_pal565 proc far
        push  bp
        mov   bp, sp
        push  ds
        push  si
        push  di
        push  es
        lds   si, dword ptr [bp+6]       ; indices
        les   di, dword ptr [bp+10]      ; destination words
        mov   cx, [bp+14]                ; pixel count
        mov   dx, [bp+16]                ; bytes between source pixels
        cld   
        jcxz  pp_done
pp_loop:
        mov   bl, [si]
        xor   bh, bh
        shl   bx, 1
        mov   ax, cs:lut_tab[bx]
        stosw
        add   si, dx
        loop  pp_loop
pp_done:
        pop   es
        pop   di
        pop   si
        pop   ds
        pop   bp
        ret   
    _pix_pal565 endp

    ; void pix_rgb565(const unsigned char far *src, unsigned far *dst, unsigned n, unsigned step)
    ; RGB565 = RRRRRGGG GGGBBBBB
    _pix_rgb565 proc far
        push  bp
        mov   bp, sp
        push  ds
        push  si
        push  di
        push  es
        lds   si, dword ptr [bp+6]       ; R,G,B triples
        les   di, dword ptr [bp+10]      ; destination words
        mov   cx, [bp+14]                ; pixel count
        mov   bx, [bp+16]                ; bytes between source pixels
        cld   
        jcxz  pr_done
pr_loop:
        mov   dh, [si]                   ; R
        mov   dl, [si+1]                 ; G
        mov   al, [si+2]                 ; B
        and   dh, 0F8h                   ; RRRRR000 = high byte bits 7..3
        mov   ah, dl
        shr   ah, 5                      ; top 3 bits of G -> high byte bits 2..0
        or    dh, ah
        and   dl, 1Ch                    ; G bits 4..2
        shl   dl, 3                      ; -> low byte bits 7..5
        shr   al, 3                      ; BBBBB
        or    al, dl
        mov   ah, dh
        stosw
        add   si, bx
        loop  pr_loop
pr_done:
        pop   es
        pop   di
        pop   si
        pop   ds
        pop   bp
        ret   
    _pix_rgb565 endp

    ; void pix_swap_rb(unsigned char far *buf, unsigned n)
    _pix_swap_rb proc far
        push bp
        mov  bp, sp
        push ds
        push si
        lds  si, dword ptr [bp+6]
        mov  cx, [bp+10]
        jcxz sw_done
sw_loop:
        mov  al, [si]
        mov  ah, [si+2]
        mov  [si], ah
        mov  [si+2], al
        add  si, 3
        loop sw_loop
sw_done:
        pop  si
        pop  ds
        pop  bp
        ret  
    _pix_swap_rb endp

end