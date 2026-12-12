#ifndef XMEM_H
#define XMEM_H

/* implemented in mem.asm */
extern "C" {
    int      xms_init(void);                 /* 1 = XMS driver found */
    unsigned xms_free_kb(void);              /* largest free block, in KB */
    unsigned xms_alloc(unsigned kb);         /* handle, 0 = failed */
    void     xms_free(unsigned handle);
    /* handle 0 means "the offset is a far pointer (segment:offset as a long)".
       len must be even. Returns 1 on success. */
    int      xms_move(unsigned long len, unsigned src_h, unsigned long src_off,
                      unsigned dst_h, unsigned long dst_off);
}

#endif