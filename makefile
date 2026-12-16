# Borland MAKE. Run it through build.bat.

# the folder with C0L.OBJ and CL.LIB (the same folder as in your -L option)
LIBDIR = D:\TC\LIB

CFLAGS = -ml -Isrc;src\ui;src\repr;src\repr\fx;src\import;src\export

HDRS = src\gfx.h src\dosint.h src\xmem.h src\compat.h \
       src\ui\ui.h src\ui\keys.h src\ui\menus.h src\ui\topbar.h src\ui\popup.h \
       src\ui\selector.h src\ui\inputfld.h src\ui\progress.h \
       src\repr\store.h src\repr\bitmap.h src\repr\indexed.h src\repr\le.h \
       src\repr\fx\fx.h src\import\import.h src\import\bmp.h \
	   src\pix.h src\repr\rgb.h src\import\ppm.h src\export\ppmout.h \
	   src\repr\fx\blur.h src\ui\field.h src\ui\clrpick.h src\repr\shape.h

OBJS = obj\main.obj obj\gfx.obj obj\mem.obj \
       obj\ui.obj obj\keys.obj obj\menus.obj obj\topbar.obj obj\popup.obj \
       obj\selector.obj obj\inputfld.obj obj\progress.obj \
       obj\store.obj obj\bitmap.obj obj\paint.obj obj\indexed.obj \
       obj\bright.obj obj\contrast.obj obj\invert.obj \
       obj\import.obj obj\bmp.obj obj\pix.obj obj\rgb.obj \
	   obj\ppm.obj obj\ppmout.obj obj\blur.obj obj\field.obj obj\clrpick.obj \
	   obj\shape.obj

build\editor.exe: $(OBJS)
    echo $(LIBDIR)\c0l.obj+> link.rsp
    echo obj\main.obj+>> link.rsp
    echo obj\gfx.obj+>> link.rsp
    echo obj\mem.obj+>> link.rsp
    echo obj\ui.obj+>> link.rsp
    echo obj\keys.obj+>> link.rsp
    echo obj\menus.obj+>> link.rsp
    echo obj\topbar.obj+>> link.rsp
    echo obj\popup.obj+>> link.rsp
    echo obj\selector.obj+>> link.rsp
    echo obj\inputfld.obj+>> link.rsp
    echo obj\progress.obj+>> link.rsp
    echo obj\store.obj+>> link.rsp
    echo obj\bitmap.obj+>> link.rsp
    echo obj\indexed.obj+>> link.rsp
    echo obj\bright.obj+>> link.rsp
    echo obj\contrast.obj+>> link.rsp
    echo obj\invert.obj+>> link.rsp
    echo obj\import.obj+>> link.rsp
	echo obj\pix.obj+>> link.rsp
    echo obj\rgb.obj+>> link.rsp
	echo obj\ppm.obj+>> link.rsp
    echo obj\ppmout.obj+>> link.rsp
    echo obj\blur.obj+>> link.rsp
	echo obj\field.obj+>> link.rsp
    echo obj\clrpick.obj+>> link.rsp
	echo obj\paint.obj+>> link.rsp
    echo obj\shape.obj+>> link.rsp
    echo obj\bmp.obj>> link.rsp
    echo build\editor.exe>> link.rsp
    echo nul>> link.rsp
    echo $(LIBDIR)\emu.lib+$(LIBDIR)\mathl.lib+$(LIBDIR)\cl.lib>> link.rsp
    tlink /c /x @link.rsp

# ---- assembler ----
obj\mem.obj: src\mem.asm
    tasm /ml src\mem.asm,obj\mem.obj

# ---- C++ (the compiler writes the .obj into the current folder, so it is moved afterwards) ----
obj\main.obj: src\main.cpp $(HDRS)
    tcc -c $(CFLAGS) src\main.cpp
    copy main.obj obj > nul
    del main.obj

obj\gfx.obj: src\gfx.cpp $(HDRS)
    tcc -c $(CFLAGS) src\gfx.cpp
    copy gfx.obj obj > nul
    del gfx.obj

obj\ui.obj: src\ui\ui.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\ui.cpp
    copy ui.obj obj > nul
    del ui.obj

obj\keys.obj: src\ui\keys.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\keys.cpp
    copy keys.obj obj > nul
    del keys.obj

obj\menus.obj: src\ui\menus.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\menus.cpp
    copy menus.obj obj > nul
    del menus.obj

obj\topbar.obj: src\ui\topbar.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\topbar.cpp
    copy topbar.obj obj > nul
    del topbar.obj

obj\popup.obj: src\ui\popup.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\popup.cpp
    copy popup.obj obj > nul
    del popup.obj

obj\selector.obj: src\ui\selector.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\selector.cpp
    copy selector.obj obj > nul
    del selector.obj

obj\inputfld.obj: src\ui\inputfld.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\inputfld.cpp
    copy inputfld.obj obj > nul
    del inputfld.obj

obj\progress.obj: src\ui\progress.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\progress.cpp
    copy progress.obj obj > nul
    del progress.obj

obj\store.obj: src\repr\store.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\store.cpp
    copy store.obj obj > nul
    del store.obj

obj\bitmap.obj: src\repr\bitmap.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\bitmap.cpp
    copy bitmap.obj obj > nul
    del bitmap.obj

obj\paint.obj: src\repr\paint.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\paint.cpp
    copy paint.obj obj > nul
    del paint.obj

obj\indexed.obj: src\repr\indexed.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\indexed.cpp
    copy indexed.obj obj > nul
    del indexed.obj

obj\bright.obj: src\repr\fx\bright.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\fx\bright.cpp
    copy bright.obj obj > nul
    del bright.obj

obj\contrast.obj: src\repr\fx\contrast.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\fx\contrast.cpp
    copy contrast.obj obj > nul
    del contrast.obj

obj\invert.obj: src\repr\fx\invert.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\fx\invert.cpp
    copy invert.obj obj > nul
    del invert.obj

obj\import.obj: src\import\import.cpp $(HDRS)
    tcc -c $(CFLAGS) src\import\import.cpp
    copy import.obj obj > nul
    del import.obj

obj\pix.obj: src\pix.asm
    tasm /ml src\pix.asm,obj\pix.obj

obj\rgb.obj: src\repr\rgb.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\rgb.cpp
    copy rgb.obj obj > nul
    del rgb.obj

obj\ppm.obj: src\import\ppm.cpp $(HDRS)
    tcc -c $(CFLAGS) src\import\ppm.cpp
    copy ppm.obj obj > nul
    del ppm.obj

obj\ppmout.obj: src\export\ppmout.cpp $(HDRS)
    tcc -c $(CFLAGS) src\export\ppmout.cpp
    copy ppmout.obj obj > nul
    del ppmout.obj

obj\blur.obj: src\repr\fx\blur.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\fx\blur.cpp
    copy blur.obj obj > nul
    del blur.obj

obj\field.obj: src\ui\field.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\field.cpp
    copy field.obj obj > nul
    del field.obj

obj\clrpick.obj: src\ui\clrpick.cpp $(HDRS)
    tcc -c $(CFLAGS) src\ui\clrpick.cpp
    copy clrpick.obj obj > nul
    del clrpick.obj

obj\shape.obj: src\repr\shape.cpp $(HDRS)
    tcc -c $(CFLAGS) src\repr\shape.cpp
    copy shape.obj obj > nul
    del shape.obj

obj\bmp.obj: src\import\bmp.cpp $(HDRS)
    tcc -c $(CFLAGS) src\import\bmp.cpp
    copy bmp.obj obj > nul
    del bmp.obj

clean:
    del obj\*.obj
    del build\editor.exe