#include "keys.h"

void noop(void) {}

ShortcutTable::ShortcutTable()
{
    n = 0; blocked = 0; capture = 0;
}

int ShortcutTable::find(int key)
{
    int i;
    for (i = 0; i < n; i++)
        if (keys[i] == key) return i;
    return -1;
}

int ShortcutTable::add(int key, Action fn)
{
    int i = find(key);
    if (i >= 0) { fns[i] = fn; return 1; }
    if (n >= SC_MAX) return 0;
    keys[n] = key; fns[n] = fn; n++;
    return 1;
}

int ShortcutTable::remove(int key)
{
    int i = find(key);
    if (i < 0) return 0;
    keys[i] = keys[n - 1];
    fns[i] = fns[n - 1];
    n--;
    return 1;
}

int ShortcutTable::set_action(int key, Action fn)
{
    int i = find(key);
    if (i < 0) return 0;
    fns[i] = fn;
    return 1;
}

void ShortcutTable::block_next(int count) { blocked = count; }
void ShortcutTable::clear_block()         { blocked = 0; }
void ShortcutTable::set_capture(CaptureFn fn) { capture = fn; }
void ShortcutTable::clear_capture()       { capture = 0; }

int ShortcutTable::dispatch(int key)
{
    int i;
    Action fn;
    CaptureFn cap;
    if (capture) {
        cap = capture;              /* the handler may clear the capture itself */
        cap(key);
        return DISP_CAPTURED;
    }
    if (blocked > 0) {
        blocked--;
        return DISP_BLOCKED;
    }
    i = find(key);
    if (i < 0) return DISP_NONE;
    fn = fns[i];
    fn();
    return DISP_RUN;
}