#ifndef STORE_H
#define STORE_H

/* Pixel storage in extended memory plus the operations that do not care what a
   pixel means: rectangles, rotation, undo. Pixels are bpp bytes each. */

extern const char *image_error;         /* reason of the last failure */

unsigned store_alloc(unsigned long bytes);          /* XMS handle, 0 = failed */
void     store_free(unsigned handle);

/* dst needs room for n rounded up to an even number */
int  store_read(unsigned handle, unsigned long off, unsigned char far *dst, unsigned n);
int  store_write(unsigned handle, unsigned long off, const unsigned char far *src, unsigned n);
int  store_fill(unsigned handle, unsigned long off, unsigned char value, unsigned long n);
int  store_copy(unsigned dh, unsigned long doff, unsigned sh, unsigned long soff, unsigned long n);

/* a 256-entry table is applied to every byte of a rectangle (iw = image width in pixels) */
int  store_rect_changes(unsigned handle, int iw, int bpp, int x0, int y0, int w, int ht,
                        const unsigned char far *table);
void store_remap_rect(unsigned handle, int iw, int bpp, int x0, int y0, int w, int ht,
                      const unsigned char far *table);

/* returns a new block holding the rotated image (width and height swapped), 0 = failed */
unsigned store_rotate(unsigned src, int w, int ht, int bpp, int clockwise);

/* what the last action changed: a backup of a rectangle, or "I was a rotation" */
struct Undo {
    int valid, x, y, w, h;
    int rot;                            /* 0 = rectangle backup, +1 = right turn, -1 = left turn */
    unsigned handle;                    /* XMS block with the backed-up rectangle */
};

void undo_init(Undo &u);
void undo_clear(Undo &u);
void undo_set_rotation(Undo &u, int clockwise);
int  store_backup_rect(Undo &u, unsigned src, int iw, int bpp, int x0, int y0, int w, int ht);
void store_restore_rect(const Undo &u, unsigned dst, int iw, int bpp);

#endif