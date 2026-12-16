#ifndef STORE_H
#define STORE_H

/* Pixel storage in extended memory plus the operations that do not care what a
   pixel means: rectangles, rotation, flips, undo. Pixels are bpp bytes each. */

extern const char *image_error;         /* reason of the last failure */

#define STORE_TILE 64                   /* rotation tile size; callers cut big rotations into bands of this height */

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

/* Turns the bw x bh block at (sx,sy) of src (image width sw) by 90 degrees and writes it
   into dst (a dw x dh image) with the top-left corner of the turned block at (dx,dy).
   What falls outside dst is clipped. */
int  store_rotate_block(unsigned src, int sw, int sx, int sy, int bw, int bh,
                        unsigned dst, int dw, int dh, int dx, int dy, int bpp, int clockwise);

int  store_swap_rows(unsigned handle, int iw, int bpp, int x0, int ya, int yb, int w);
int  store_reverse_row(unsigned handle, int iw, int bpp, int x0, int y, int w);

/* what the last action changed: a backup of a rectangle, or "I was a rotation" */
struct Undo {
    int valid, x, y, w, h;
    int rot;                            /* 0 = rectangle backup, +1 = right turn, -1 = left turn */
    unsigned handle;                    /* XMS block with the backed-up rectangle or the saved tiles */
    int tiled;                          /* 1 = tile backup (strokes and fills) */
    int tcols, iw, ih, bpp;             /* tile backup: tiles per row, image size, bytes per pixel */
    unsigned nslots, used;              /* tile backup: slots available / in use */
    int lost;                           /* more tiles were touched than the backup can hold */
    unsigned far *map;                  /* per tile: 0 = not saved, else slot number + 1 */
};

/* Tile backup for strokes and fills: the pixels about to change are saved, tile by tile, the
   first time a tile is touched. begin: 1 = ok, 0 = no memory (draw without undo). finish: 1 = undoable. */
int  store_tiles_begin(Undo &u, int iw, int ih, int bpp);
void store_tiles_touch(Undo &u, unsigned src, int x0, int y0, int x1, int y1);
void store_tiles_restore(const Undo &u, unsigned dst);
int  store_tiles_finish(Undo &u);

void undo_init(Undo &u);
void undo_clear(Undo &u);
void undo_set_rotation(Undo &u, int clockwise);

/* the backup is made row by row so that callers can show progress; valid is set by the caller */
int  store_backup_alloc(Undo &u, int x0, int y0, int w, int ht, int bpp);
int  store_backup_row(const Undo &u, unsigned src, int iw, int bpp, int row);
void store_restore_rect(const Undo &u, unsigned dst, int iw, int bpp);

#endif