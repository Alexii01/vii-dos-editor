/* interrupts.h - every BIOS/DOS call lives here, written as inline asm.
   Turbo C++ passes asm statements to TASM, so TASM must be on the PATH. */
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#pragma inline

/* ---------- INT 10h : video ---------- */

static int vbe_set_mode(unsigned mode_no)          /* 1 = ok */
{
    unsigned r;
    asm mov ax, 4F02h
    asm mov bx, mode_no
    asm int 10h
    asm mov r, ax
    return r == 0x004F;
}

static int vbe_mode_info(unsigned mode_no, unsigned buf_seg, unsigned buf_off)
{
    unsigned r;
    asm mov ax, buf_seg
    asm mov es, ax
    asm mov di, buf_off
    asm mov cx, mode_no
    asm mov ax, 4F01h
    asm int 10h
    asm mov r, ax
    return r == 0x004F;
}

static void vbe_set_bank(unsigned bank_no)         /* window A */
{
    asm mov ax, 4F05h
    asm xor bx, bx
    asm mov dx, bank_no
    asm int 10h
}

static void vga_text_mode(void)
{
    asm mov ax, 0003h
    asm int 10h
}

/* 256 palette entries, 3 bytes each (R,G,B), values 0..63 */
static void vga_set_palette(unsigned pal_seg, unsigned pal_off)
{
    asm mov ax, pal_seg
    asm mov es, ax
    asm mov dx, pal_off
    asm xor bx, bx
    asm mov cx, 256
    asm mov ax, 1012h
    asm int 10h
}

/* pointer to the ROM 8x16 font; the BIOS returns it in ES:BP, so BP must be saved */
static void vga_get_font16(unsigned *pseg, unsigned *poff)
{
    unsigned s, o;
    asm push bp
    asm mov ax, 1130h
    asm mov bh, 6
    asm int 10h
    asm mov ax, bp
    asm mov cx, es
    asm pop bp
    asm mov o, ax
    asm mov s, cx
    *pseg = s;
    *poff = o;
}

/* ---------- INT 33h : mouse ---------- */

static int mouse_init(void)
{
    unsigned r;
    asm xor ax, ax
    asm int 33h
    asm mov r, ax
    return r != 0;
}

static void mouse_set_range(int maxx, int maxy)
{
    asm mov ax, 7
    asm xor cx, cx
    asm mov dx, maxx
    asm int 33h
    asm mov ax, 8
    asm xor cx, cx
    asm mov dx, maxy
    asm int 33h
}

static void mouse_hide(void)                       /* we draw our own cursor */
{
    asm mov ax, 2
    asm int 33h
}

static void mouse_read(int *px, int *py, int *pbtn)
{
    int rb, rx, ry;
    asm mov ax, 3
    asm int 33h
    asm mov rb, bx
    asm mov rx, cx
    asm mov ry, dx
    *px = rx;
    *py = ry;
    *pbtn = rb;
}

/* ---------- INT 21h : keyboard ---------- */

/* function 06h, DL=FFh: no waiting, ZF=1 when no key is ready */
static int dos_key_raw(void)                       /* -1 = no key, else AL */
{
    unsigned r;
    unsigned char fl;
    asm mov ah, 6
    asm mov dl, 0FFh
    asm int 21h
    asm mov r, ax
    asm lahf
    asm mov fl, ah
    if (fl & 0x40) return -1;
    return r & 0xFF;
}

/* 0 = nothing; ASCII; extended keys come back as 0x100 + scan code (Up = 0x148) */
static int key_get(void)
{
    int c = dos_key_raw();
    int s;
    if (c < 0) return 0;
    if (c == 0) {
        s = dos_key_raw();
        if (s < 0) return 0;
        return 0x100 | s;
    }
    return c;
}

#endif