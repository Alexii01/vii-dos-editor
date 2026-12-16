# Vii - Vim-like image editor

*The DOS image editor nobody needs, but it was fun to create.*

*(I'm posting this for my friends to have fun with)*

This project was vibe-coded for fun to run on DOS (preferably emulated).
The things you can do with this project include:
- Importing/exporting 8-bit and 24-bit BMP files or PPM files
- Rotating/mirroring images or parts of the image.
- Painting simple shapes (lines, ellipses, polygons)
- Applying basic graphic effects (changing brightness/contrast, adding blur, inverting colors)
- Doing all of the above without taking your hands off the keyboard

## Build

You can build this project using Turbo C++ compiler (`TC`) and `TASM` available in `PATH` by running `BUILD.BAT`.

### Running the executable

This project expects that **XMS** is enabled. The editor allows you to import big files, so make sure to add a lot of memory in DOSBox config.

### Converting BMP/PPM images

In `imgprep` folder you can find two python scripts `todos.py` and `fromdos.py`. Their usage is outlined at the top of the files and also in their help menus.