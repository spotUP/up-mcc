# up-mcc

MUI custom class package for the Amiga: one hundred and two `UP-<Name>.mcc` classes (Button, Text, Panel, Tabs, Balance, Slider, Progress, Cycle, Field, Scroller, List, Checkmark, Radio, Popstring, Poplist, Numericbutton, Scale, Colorfield, Palette, Image, Menu, Virtgroup, Scrollgroup, Textarea, Rectangle, Floattext, Knob, Levelmeter, Popobject, Popasl, Popscreen, Pendisplay, Poppen, Penadjust, Imagedisplay, Framedisplay, Popimage, Popframe, Imageadjust, Frameadjust, Dirlist, Volumelist, Scrmodelist, Menustrip, Bitmap, Bodychunk, Dtpic, Pixmap, Rawimage, NBitmap, Scrollbutton, Coloradjust, Lamp, Crawling, Register, Title, Window, Application, Flexgroup, Iconimage, Qrcode, Graph, Listtree, NList, NListtree, Thebar, Busy, Hyperlink, HotkeyString, NFloattext, NBalance, NListview, Aboutbox, Calendar, Clock, Colorring, Imagebrowser, Aboutpage, Popmenu, Menudisplay, Menubar, Textinput, Textinputscroll, Argstring, Calltips, Backgroundadjust, Frimagedisplay, Popfrimage, Imagespace, Screenspace, Pubscreen, Pubscreenadjust, Pubscreenlist, Pubscreenpanel, Screenmodepanel, Rootgrp, Winborder, Slave, Audiomixer, Audiocontrols, Applist, Cclist), the `UP-MCC.mcp` preferences class, the `up-mcc.library` support library, themes and a demo.
The same class sources also build as a static library (`sel_mcc_static`).

## Screenshots

The default page of UP-Demo in the dark theme:

![UP-Demo in the dark theme](docs/screenshots/overview-dark.png)

The same page in the light theme:

![UP-Demo in the light theme](docs/screenshots/overview-light.png)

Listtree, NList and a TheBar toolbar in the dark theme (UP-Demo CASE 19):

![Listtree, NList and TheBar](docs/screenshots/listtree-nlist-thebar.png)

A wrapping Flexgroup with a Qrcode, a Graph, an Iconimage and a read-only Field (UP-Demo CASE 17):

![Flexgroup, Qrcode, Graph, Iconimage and Field](docs/screenshots/flexgroup-qrcode-graph-field.png)

## Build and test (host)

Needs CMake 3.20+, a C99 compiler, Python 3.

    cmake -S . -B build -G Ninja
    cmake --build build
    ctest --test-dir build

The host build compiles `sel_mcc_static` (theme store, tokens, icon table baked from Lucide at build time, support API) and runs
the `mcc-*` and `mui-fontprobe` tests.

## Build (Amiga)

    cmake -S . -B build/amiga -DSEL_AMIGA=ON -DCMAKE_TOOLCHAIN_FILE=cmake/amiga-68020.cmake

For the 68000 and 68010, build a second tree with `-B build/amiga-68000` and `cmake/amiga-68000.cmake`.

A release archive holds both builds, the 68000 one in drawer `000` and the 68020 one in drawer `020`. After target
`up_mcc_dist` in both trees:

    cmake -DMODE=combine -DDEST=build/release/UP-MCC -DTREE_000=build/amiga-68000/dist/UP-MCC \
      -DTREE_020=build/amiga/dist/UP-MCC -P cmake/mcc_dist.cmake
    (cd build/release && lha ao5 UP-MCC.lha UP-MCC)

The combine step stops when the two builds differ in a file name or in a version string.

Needs bebbo amiga-gcc with the MUI 3.8 SDK and `sfdc` (see `cmake/amiga-68020.cmake`). Target `up_mcc_dist` stages `UP-MCC/`.

## Writing a MUI app

Layout rules, class sizes and the rig workflow learnt from UP-Demo: [docs/mui-app-layout.md](docs/mui-app-layout.md).

## Licence

MIT for the package code (`LICENSE`). Third party: Lucide icons, ISC (`third_party/lucide/LICENSE`); Inter font, SIL OFL 1.1
(`third_party/fonts/LICENSE-OFL.txt`).
