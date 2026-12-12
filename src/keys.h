#ifndef KEYS_H
#define KEYS_H

typedef void (*Action)(void);
typedef void (*CaptureFn)(int key);

enum { DISP_NONE = 0, DISP_RUN = 1, DISP_BLOCKED = 2, DISP_CAPTURED = 3 };

#define SC_MAX 48

void noop(void);

/* key -> function table.
   - set_action() lets a key point at noop() until a menu is open
   - block_next(n) swallows the next n keys (the key that closes the help pop-up)
   - set_capture() routes every key to one function (file selector, text field) */
class ShortcutTable {
public:
    ShortcutTable();
    int  add(int key, Action fn);          /* adds or replaces */
    int  remove(int key);
    int  set_action(int key, Action fn);   /* only if the key exists */
    void block_next(int n);
    void clear_block();
    void set_capture(CaptureFn fn);
    void clear_capture();
    int  dispatch(int key);
private:
    int find(int key);
    int keys[SC_MAX];
    Action fns[SC_MAX];
    int n, blocked;
    CaptureFn capture;
};

#endif