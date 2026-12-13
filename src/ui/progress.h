#ifndef PROGRESS_H
#define PROGRESS_H

/* A progress window for slow work (file import and export).
   begin("Loading", total);  loop { work; if (!step(done)) cancel; }  end();
   - the window only appears if the work takes longer than ~0.16 s
   - step() redraws a few times per second, so calling it per row is cheap
   - step() returns 0 when the user pressed Esc: stop and clean up
   - keep total below ~17 million (rows or blocks, not bytes) */
class Progress {
public:
    Progress();
    void begin(const char *title_, unsigned long total_);
    int  step(unsigned long done);
    void end();
private:
    const char *title;
    unsigned long total, start_tick, last_tick;
    int shown, cancelled, frame;
    void draw(unsigned long done);
};

#endif
