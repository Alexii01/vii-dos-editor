#ifndef INPUT_FIELD_H
#define INPUT_FIELD_H

enum { IN_CONTINUE = 0, IN_ACCEPT = 1, IN_CANCEL = 2 };

/* filter gets the typed character and returns the character to store (0 = reject) */
typedef int (*CharFilter)(int ch);

/* generic one-line text field with a fixed suffix shown after it */
class InputField {
public:
    char buf[16];
    int len, maxlen, visible;
    InputField();
    void show(const char *title_, const char *initial, int maxlen_,
              const char *suffix_, CharFilter filter_);
    void hide();
    int  key(int k);
    void draw();
private:
    const char *title, *suffix;
    CharFilter filter;
};

#endif