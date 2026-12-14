# MUI custom class package (design 2026-11-06-mui-mcc-package.md). I685c: the shipped class sources live here and build once, into
# sel_mcc_static (section 3.2: one object list; the Selecta MUI plugin links it, the .mcc libraries of row I685i reuse the same list).
#   src/map/  pure code, built on every target (host tests reach it): aa tokens/geometry, theme store, tooltip plan, icon table
#   src/*.c   draw helpers and tooltip, Amiga only (they include MUI/Intuition headers)
#   src/class/ the ten shipped Selecta_AA* classes, Amiga only
# File names are unchanged in this row; the UP- rename is row I685d.
cmake_minimum_required(VERSION 3.20)
project(up_mcc C)
set(CMAKE_C_STANDARD 99)
option(SEL_AMIGA "Amiga cross build (needs -DCMAKE_TOOLCHAIN_FILE=cmake/amiga-68020.cmake)" OFF)
set(MCC_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
# Selecta's token/theme model and icon packer, vendored (src/vendor, include/selecta); see README.md.
add_library(up_mcc_vendor STATIC src/vendor/theme.c src/vendor/tokens.c src/vendor/cols.c src/vendor/style.c src/vendor/gui_icon_pack.c)
target_include_directories(up_mcc_vendor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_library(mui INTERFACE)
if(SEL_AMIGA)
  target_link_libraries(mui INTERFACE -lmui)
endif()
set(MCC_MAP_SOURCES src/up_metrics.c src/map/mui_aa.c src/map/mui_aa_paint.c src/map/mui_aasel.c src/map/mui_aascr.c src/map/mui_aatip.c src/map/mui_theme_pure.c src/map/mui_theme.c src/map/mui_icons.c src/map/mui_fontprobe.c src/map/mui_log.c src/map/up_prefs_map.c src/map/up_origin.c src/map/up_store.c)
list(APPEND MCC_MAP_SOURCES src/map/mui_aalistsel.c) # G1: UP-List multi-selection and column hit
list(APPEND MCC_MAP_SOURCES src/map/up_entries.c) # UP-List MUI List entry model (MUIM_List_Insert...)
set(MCC_AMIGA_SOURCES src/mui_aa_draw.c src/mui_aa_icon.c src/mui_aa_clip.c src/mui_aatip.c src/mui_aasbar.c
  src/class/mui_aabtn_class.c src/class/mui_aatext_class.c src/class/mui_aapanel_class.c src/class/mui_aatabs_class.c
  src/class/mui_aabalance_class.c src/class/mui_aaslider_class.c src/class/mui_aacycle_class.c src/class/mui_aalist_class.c
  src/class/mui_aascroller_class.c src/class/mui_aafield_class.c src/class/mui_aacheckmark_class.c src/class/mui_aaradio_class.c src/class/mui_aapopstring_class.c
  src/class/mui_aanumeric_class.c src/class/mui_aascale_class.c
  src/class/mui_aacolorfield_class.c src/class/mui_aapalette_class.c
  src/class/mui_aaimage_class.c src/class/mui_aamenu_class.c
  src/class/mui_aavirtgroup_class.c src/class/mui_aascrollgroup_class.c
  src/class/mui_aatextarea_class.c src/class/mui_aarect_class.c src/class/mui_aafloattext_class.c src/class/mui_aadial_class.c src/class/mui_aadirlist_class.c src/mui_text_lines.c src/mui_text_float.c src/mui_ftxt.c src/mui_aaedit.c)
# I685i: the eleven UP-<Name>.mcc libraries (section 3.2/3.3), one row each: name | class source | description symbol of the file.
# Slider and Progress both come from mui_aaslider_class.c. The class sources of the libraries must be the class sources of
# sel_mcc_static (ctest mcc-classlibs-source; the Amiga part below also checks every library's SOURCES).
set(MCC_CLASS_LIBS
  "Button|src/class/mui_aabtn_class.c|aabtn_class_desc"
  "Text|src/class/mui_aatext_class.c|aatext_class_desc"
  "Panel|src/class/mui_aapanel_class.c|aapanel_class_desc"
  "Tabs|src/class/mui_aatabs_class.c|aatabs_class_desc"
  "Balance|src/class/mui_aabalance_class.c|aabal_class_desc"
  "Slider|src/class/mui_aaslider_class.c|aaslider_class_desc"
  "Progress|src/class/mui_aaslider_class.c|aaprogress_class_desc"
  "Cycle|src/class/mui_aacycle_class.c|aacycle_class_desc"
  "Field|src/class/mui_aafield_class.c|aafield_class_desc"
  "Scroller|src/class/mui_aascroller_class.c|aascroller_class_desc"
  "List|src/class/mui_aalist_class.c|aalist_class_desc"
  "Checkmark|src/class/mui_aacheckmark_class.c|aacheckmark_class_desc"
  "Radio|src/class/mui_aaradio_class.c|aaradio_class_desc"
  "Popstring|src/class/mui_aapopstring_class.c|aapopstring_class_desc"
  "Poplist|src/class/mui_aapopstring_class.c|aapoplist_class_desc"
  "Numericbutton|src/class/mui_aanumeric_class.c|aanumeric_class_desc"
  "Scale|src/class/mui_aascale_class.c|aascale_class_desc"
  "Colorfield|src/class/mui_aacolorfield_class.c|aacolorfield_class_desc"
  "Palette|src/class/mui_aapalette_class.c|aapalette_class_desc"
  "Image|src/class/mui_aaimage_class.c|aaimage_class_desc"
  "Menu|src/class/mui_aamenu_class.c|aamenu_class_desc"
  "Virtgroup|src/class/mui_aavirtgroup_class.c|aavirtgroup_class_desc"
  "Scrollgroup|src/class/mui_aascrollgroup_class.c|aascrollgroup_class_desc"
  "Textarea|src/class/mui_aatextarea_class.c|aatextarea_class_desc"
  "Rectangle|src/class/mui_aarect_class.c|aarect_class_desc"
  "Floattext|src/class/mui_aafloattext_class.c|aafloattext_class_desc"
  "Knob|src/class/mui_aadial_class.c|aaknob_class_desc"
  "Levelmeter|src/class/mui_aadial_class.c|aalevelmeter_class_desc"
  "Popobject|src/class/mui_aapopstring_class.c|aapopobject_class_desc"
  "Popasl|src/class/mui_aapopstring_class.c|aapopasl_class_desc"
  "Popscreen|src/class/mui_aapopstring_class.c|aapopscreen_class_desc")
# MUI gap D: Pendisplay and Poppen share one source (as Slider/Progress), Penadjust also answers MUIC_Coloradjust.
list(APPEND MCC_MAP_SOURCES src/map/up_penspec.c)
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aapendisplay_class.c src/class/mui_aapenadjust_class.c)
list(APPEND MCC_CLASS_LIBS
  "Pendisplay|src/class/mui_aapendisplay_class.c|aapendisplay_class_desc"
  "Poppen|src/class/mui_aapendisplay_class.c|aapoppen_class_desc"
  "Penadjust|src/class/mui_aapenadjust_class.c|aapenadjust_class_desc")
# MUI gap E: UP-Imagedisplay/Popimage/Imageadjust (0x22), UP-Framedisplay/Popframe/Frameadjust (0x23); one .mcc per class, two shared sources.
list(APPEND MCC_MAP_SOURCES src/map/up_specs.c)
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaimagedisplay_class.c src/class/mui_aaimageadjust_class.c)
list(APPEND MCC_CLASS_LIBS "Imagedisplay|src/class/mui_aaimagedisplay_class.c|aaimagedisplay_class_desc"
  "Framedisplay|src/class/mui_aaimagedisplay_class.c|aaframedisplay_class_desc" "Popimage|src/class/mui_aaimagedisplay_class.c|aapopimage_class_desc"
  "Popframe|src/class/mui_aaimagedisplay_class.c|aapopframe_class_desc" "Imageadjust|src/class/mui_aaimageadjust_class.c|aaimageadjust_class_desc"
  "Frameadjust|src/class/mui_aaimageadjust_class.c|aaframeadjust_class_desc"
  "Dirlist|src/class/mui_aadirlist_class.c|aadirlist_class_desc"
  "Volumelist|src/class/mui_aadirlist_class.c|aavolumelist_class_desc"
  "Scrmodelist|src/class/mui_aadirlist_class.c|aascrmodelist_class_desc")
# UP-Menustrip: the window menu bar
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aamenustrip_class.c)
list(APPEND MCC_CLASS_LIBS "Menustrip|src/class/mui_aamenustrip_class.c|aamenustrip_class_desc")
# MUI gap B1: UP-Bitmap, UP-Bodychunk, UP-Dtpic, UP-Pixmap, UP-Rawimage are UP-Image under the MUI names (no own class index)
list(APPEND MCC_CLASS_LIBS "Bitmap|src/class/mui_aaimage_class.c|aabitmap_class_desc"
  "Bodychunk|src/class/mui_aaimage_class.c|aabodychunk_class_desc" "Dtpic|src/class/mui_aaimage_class.c|aadtpic_class_desc"
  "Pixmap|src/class/mui_aaimage_class.c|aapixmap_class_desc" "Rawimage|src/class/mui_aaimage_class.c|aarawimage_class_desc")
# audit gap 5: UP-NBitmap is UP-Image under the NBitmap.mcc name
list(APPEND MCC_CLASS_LIBS "NBitmap|src/class/mui_aaimage_class.c|aanbitmap_class_desc")
# MUI gaps B2 + B4: Scrollbutton, Coloradjust (UP-Penadjust in Coloradjust mode), Lamp, Crawling (a scrolling UP-Virtgroup)
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aascrollbutton_class.c src/class/mui_aalamp_class.c)
list(APPEND MCC_CLASS_LIBS "Scrollbutton|src/class/mui_aascrollbutton_class.c|aascrollbutton_class_desc"
     "Coloradjust|src/class/mui_aapenadjust_class.c|aacoloradjust_class_desc"
     "Lamp|src/class/mui_aalamp_class.c|aalamp_class_desc"
     "Crawling|src/class/mui_aavirtgroup_class.c|aacrawling_class_desc")
# Gap B3: UP-Register (tabs over a page group) and UP-Title (themed MUI5 Title.mui)
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaregister_class.c src/class/mui_aatitle_class.c)
list(APPEND MCC_CLASS_LIBS "Register|src/class/mui_aaregister_class.c|aaregister_class_desc" "Title|src/class/mui_aatitle_class.c|aatitle_class_desc")
# Gap B6: UP-Window and UP-Application, thin MUIC_Window / MUIC_Application subclasses with themed defaults
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aawindow_class.c)
list(APPEND MCC_CLASS_LIBS "Window|src/class/mui_aawindow_class.c|aawindow_class_desc"
     "Application|src/class/mui_aawindow_class.c|aaapplication_class_desc")
# Gap B5 first slice: Flexgroup (flow layout), Iconimage (icon.library), Qrcode (src/map/up_qr.c), Graph (bar graph)
list(APPEND MCC_MAP_SOURCES src/map/up_qr.c src/map/up_flex.c src/map/up_bsedit.c)
# UP-TextArea text core (TextEditor.mcc behaviour, host tested in tests/te_core_test.c)
list(APPEND MCC_MAP_SOURCES src/map/te_core.c)
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaflexgroup_class.c src/class/mui_aaiconimage_class.c src/class/mui_aaqrcode_class.c
     src/class/mui_aagraph_class.c)
list(APPEND MCC_CLASS_LIBS "Flexgroup|src/class/mui_aaflexgroup_class.c|aaflexgroup_class_desc"
     "Iconimage|src/class/mui_aaiconimage_class.c|aaiconimage_class_desc" "Qrcode|src/class/mui_aaqrcode_class.c|aaqrcode_class_desc"
     "Graph|src/class/mui_aagraph_class.c|aagraph_class_desc")
# Gap B5 rest: Listtree and NList (one source), Thebar
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aalisttree_class.c src/class/mui_aathebar_class.c)
list(APPEND MCC_CLASS_LIBS "Listtree|src/class/mui_aalisttree_class.c|aalisttree_class_desc"
     "NList|src/class/mui_aalisttree_class.c|aanlist_class_desc" "NListtree|src/class/mui_aalisttree_class.c|aanltree_class_desc"
     "Thebar|src/class/mui_aathebar_class.c|aathebar_class_desc")
# Gap 5 (audit 2026-12-01): small drop-in MCCs under their UP- names, answering the public ids of the original
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aabusy_class.c)
list(APPEND MCC_CLASS_LIBS "Busy|src/class/mui_aabusy_class.c|aabusy_class_desc")
# Hyperlink subclasses UP-Text by class name (opened at runtime), so its library links no UP-Text dispatcher
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aahyperlink_class.c src/mui_url.c)
list(APPEND MCC_CLASS_LIBS "Hyperlink|src/class/mui_aahyperlink_class.c|aahyperlink_class_desc")
# HotkeyString is UP-Field under another name (alias desc in mui_aafield_class.c)
list(APPEND MCC_CLASS_LIBS "HotkeyString|src/class/mui_aafield_class.c|aahotkeystring_class_desc")
list(APPEND MCC_CLASS_LIBS "Argstring|src/class/mui_aafield_class.c|aaargstring_class_desc")
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aatextinput_class.c src/class/mui_aacalltips_class.c)
list(APPEND MCC_CLASS_LIBS "Textinput|src/class/mui_aatextinput_class.c|aatextinput_class_desc"
     "Textinputscroll|src/class/mui_aatextinput_class.c|aatextinputscroll_class_desc"
     "Calltips|src/class/mui_aacalltips_class.c|aacalltips_class_desc")
# NList family drop-ins: NFloattext and NBalance are UP-Floattext and UP-Balance under other names (alias descs); NListview is a
# Group around a UP-NList opened by name, so it links no NList dispatcher
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aanlistview_class.c)
list(APPEND MCC_CLASS_LIBS "NFloattext|src/class/mui_aafloattext_class.c|aanfloattext_class_desc"
     "NBalance|src/class/mui_aabalance_class.c|aanbal_class_desc" "NListview|src/class/mui_aanlistview_class.c|aanlistview_class_desc")
# Aboutbox is a Window subclass whose children are UP classes opened by name, so it links no UP dispatcher
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaaboutbox_class.c)
list(APPEND MCC_CLASS_LIBS "Aboutbox|src/class/mui_aaaboutbox_class.c|aaaboutbox_class_desc")
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aacalendar_class.c)
list(APPEND MCC_CLASS_LIBS "Calendar|src/class/mui_aacalendar_class.c|aacalendar_class_desc")
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaclock_class.c)
list(APPEND MCC_CLASS_LIBS "Clock|src/class/mui_aaclock_class.c|aaclock_class_desc")
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aacolorring_class.c)
list(APPEND MCC_CLASS_LIBS "Colorring|src/class/mui_aacolorring_class.c|aacolorring_class_desc")
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aaimagebrowser_class.c)
list(APPEND MCC_CLASS_LIBS "Imagebrowser|src/class/mui_aaimagebrowser_class.c|aaimagebrowser_class_desc")
# GAPB2: Popmenu and Menudisplay are UP-Menu under the MUI names, Menubar an in-window bar of UP-Menu titles, Aboutpage the
# UP-Aboutbox content as a group.
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aamenubar_class.c)
list(APPEND MCC_CLASS_LIBS "Popmenu|src/class/mui_aamenu_class.c|aapopmenu_class_desc")
list(APPEND MCC_CLASS_LIBS "Menudisplay|src/class/mui_aamenu_class.c|aamenudisplay_class_desc")
list(APPEND MCC_CLASS_LIBS "Menubar|src/class/mui_aamenubar_class.c|aamenubar_class_desc")
list(APPEND MCC_CLASS_LIBS "Aboutpage|src/class/mui_aaaboutbox_class.c|aaaboutpage_class_desc")
# MUI 5 gap B5: thin classes over the gap E sources and UP-Rectangle (no new source files).
list(APPEND MCC_CLASS_LIBS "Backgroundadjust|src/class/mui_aaimageadjust_class.c|aabackgroundadjust_class_desc"
  "Frimagedisplay|src/class/mui_aaimagedisplay_class.c|aafrimagedisplay_class_desc" "Popfrimage|src/class/mui_aaimagedisplay_class.c|aapopfrimage_class_desc"
  "Imagespace|src/class/mui_aarect_class.c|aaimagespace_class_desc" "Screenspace|src/class/mui_aarect_class.c|aascreenspace_class_desc")
# Pubscreenlist is a fourth kind of the Dirlist group; the other four are groups of UP classes opened by name
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aapubscreen_class.c)
list(APPEND MCC_CLASS_LIBS "Pubscreenlist|src/class/mui_aadirlist_class.c|aapubscreenlist_class_desc"
     "Pubscreen|src/class/mui_aapubscreen_class.c|aapubscreen_class_desc"
     "Pubscreenadjust|src/class/mui_aapubscreen_class.c|aapubscreenadjust_class_desc"
     "Pubscreenpanel|src/class/mui_aapubscreen_class.c|aapubscreenpanel_class_desc"
     "Screenmodepanel|src/class/mui_aapubscreen_class.c|aascreenmodepanel_class_desc")
# GAPB6: Rootgrp, Winborder and Slave are plain Group subclasses (MUI 5 internal, no documented ids); Audiomixer and
# Audiocontrols are groups of UP-Sliders / UP-Buttons; Applist and Cclist are UP-Volumelist kinds over ports and brokers.
list(APPEND MCC_AMIGA_SOURCES src/class/mui_aarootgrp_class.c src/class/mui_aaaudio_class.c)
list(APPEND MCC_CLASS_LIBS "Rootgrp|src/class/mui_aarootgrp_class.c|aarootgrp_class_desc")
list(APPEND MCC_CLASS_LIBS "Winborder|src/class/mui_aarootgrp_class.c|aawinborder_class_desc")
list(APPEND MCC_CLASS_LIBS "Slave|src/class/mui_aarootgrp_class.c|aaslave_class_desc")
list(APPEND MCC_CLASS_LIBS "Audiomixer|src/class/mui_aaaudio_class.c|aaaudiomixer_class_desc")
list(APPEND MCC_CLASS_LIBS "Audiocontrols|src/class/mui_aaaudio_class.c|aaaudiocontrols_class_desc")
list(APPEND MCC_CLASS_LIBS "Applist|src/class/mui_aadirlist_class.c|aaapplist_class_desc")
list(APPEND MCC_CLASS_LIBS "Cclist|src/class/mui_aadirlist_class.c|aacclist_class_desc")
set(_mcc_lib_sources "")
foreach(row ${MCC_CLASS_LIBS})
  string(REPLACE "|" ";" cols "${row}")
  list(GET cols 1 src)
  list(APPEND _mcc_lib_sources "${src}")
endforeach()
set(_mcc_names "")
foreach(row ${MCC_CLASS_LIBS})
  string(REPLACE "|" ";" cols "${row}")
  list(GET cols 0 n)
  list(APPEND _mcc_names "${n}")
endforeach()
set(MCC_CLASS_NAMES "${_mcc_names}" CACHE INTERNAL "class names of the .mcc libraries (UP-<Name>.mcc)")
set(MCC_CLASS_LIB_SOURCES "${_mcc_lib_sources}" CACHE INTERNAL "class source of each .mcc library")
set(MCC_STATIC_SOURCES "${MCC_AMIGA_SOURCES}" CACHE INTERNAL "sources of sel_mcc_static that only the Amiga build compiles")
set(MCC_SOURCES ${MCC_MAP_SOURCES} lib/support_lib.c)
if(SEL_AMIGA)
  list(APPEND MCC_SOURCES ${MCC_AMIGA_SOURCES})
endif()
# I651/I685e4: button icons (design section 6, D4: the package ships the baked Lucide set). The MUI plugin archive no longer holds them.
# I651: The desktop UI's Lucide set is rasterised at BUILD time by tools/gui_iconbake.c (--mui writes the
# MUI Bodychunk bodies). The tool is compiled with the host compiler (cmake/host_bake_tools.cmake) so the Amiga cross
# build needs no prebuilt path.
include(${PROJECT_SOURCE_DIR}/cmake/host_bake_tools.cmake)
sel_host_iconbake(MCC_ICONBAKE_EXE)
file(GLOB MCC_LUCIDE_SVGS "${PROJECT_SOURCE_DIR}/third_party/lucide/icons/*.svg")
add_custom_command(
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mui_icons_baked.c"
  COMMAND "${MCC_ICONBAKE_EXE}" "${PROJECT_SOURCE_DIR}/include/selecta/gui/gui_icons.h" "${PROJECT_SOURCE_DIR}/third_party/lucide/icons"
    "${CMAKE_CURRENT_BINARY_DIR}/mcc_iconbake_unused.c" 24 --mui "${CMAKE_CURRENT_BINARY_DIR}/mui_icons_baked.c"
  DEPENDS "${MCC_ICONBAKE_EXE}" "${PROJECT_SOURCE_DIR}/include/selecta/gui/gui_icons.h" ${MCC_LUCIDE_SVGS}
  COMMENT "Baking the MUI icon bodies")
add_library(sel_mcc_static STATIC ${MCC_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/mui_icons_baked.c")
# src/map: "mui_aa.h" etc. for every consumer; src: "map/mui_theme.h" and "mui_aa_draw.h" spellings the sources already use.
target_include_directories(sel_mcc_static PUBLIC "${MCC_DIR}/include" "${MCC_DIR}/src" "${MCC_DIR}/src/map" "${MCC_DIR}/src/class")
target_link_libraries(sel_mcc_static PUBLIC up_mcc_vendor)
if(SEL_AMIGA)
  # UP-Term's antialias compositor (font.antialias = 1), vendored byte-identical; see src/vendor/aa_ink/UPSTREAM for the pinned commit.
  # VR_HOST_TEST only swaps aa_ink.h's vbcc inline calls for prototypes that aa_ink_glue.c defines for gcc.
  add_library(up_mcc_aa_ink STATIC src/vendor/aa_ink/aa_ink.c src/vendor/aa_ink/aa_ink_glue.c)
  target_compile_definitions(up_mcc_aa_ink PRIVATE VR_HOST_TEST GfxBase=sel_mui_GfxBase)
  target_compile_options(up_mcc_aa_ink PRIVATE -ffunction-sections -fdata-sections)
  target_link_libraries(sel_mcc_static PUBLIC up_mcc_aa_ink)
endif()
target_compile_definitions(sel_mcc_static PRIVATE UP_MCC_STATIC_CTORS) # U1: class sources define UP_New*; clients get the up.h inlines
if(SEL_AMIGA)
  target_compile_options(sel_mcc_static PRIVATE -ffunction-sections -fdata-sections) # I1491a: with --gc-sections in the class libraries
endif()
if(SEL_AMIGA)
  target_link_libraries(sel_mcc_static PUBLIC mui)
endif()

# Include roots of the check: the real target's INCLUDE_DIRECTORIES. Shared with the ctest entry in tests/CMakeLists.txt.
set(MCC_CHECK_ROOTS "$<JOIN:$<TARGET_PROPERTY:sel_mcc_static,INCLUDE_DIRECTORIES>,|>" CACHE INTERNAL "")
# Include check: no package file resolves a quoted include outside plugins/shared/mcc.
add_custom_target(mcc-include-check
  COMMAND "${CMAKE_COMMAND}" "-DMCC_DIR=${MCC_DIR}" "-DSDK_DIR=${PROJECT_SOURCE_DIR}/include/selecta"
    "-DROOTS=${MCC_CHECK_ROOTS}"
    -P "${PROJECT_SOURCE_DIR}/cmake/mcc_check_includes.cmake"
  VERBATIM COMMENT "Include check of the MUI class package")
add_custom_target(check ALL DEPENDS mcc-include-check)

# I685j: file name of the MUI prefs class library; tests/ui/mcc_prefs_test.c checks it against the target below.
set(MCC_PREFS_NAME "UP-MCC.mcp" CACHE STRING "file name of the MUI prefs class library")

# I685k: UP-Demo is built against the release headers only. MCC_DEMO_INCLUDES / MCC_DEMO_LIBS are the whole include and link
# interface of target up_demo (asserted below on the real target); ctest mcc-demo-headers-only checks them and the demo source.
set(MCC_RELEASE_INC "${CMAKE_CURRENT_BINARY_DIR}/release_include" CACHE INTERNAL "staged release headers of the package")
set(MCC_DEMO_INCLUDES "${MCC_RELEASE_INC}" "${CMAKE_CURRENT_BINARY_DIR}/sfd_include" CACHE INTERNAL "include directories of up_demo")
set(MCC_DEMO_LIBS "mui" CACHE INTERNAL "link libraries of up_demo")

enable_testing()
add_subdirectory(tests)
if(NOT SEL_AMIGA)
  return()
endif()

# I685b spike: a real MUI external class library (UP-Spike.mcc) and a program that opens it by name. Added from
# plugins/shared/CMakeLists.txt only inside if(SEL_AMIGA), so host builds never see this directory.
# Skeleton: lib/up_libinit.c (Resident + RTF_AUTOINIT + Open/Close/Expunge/Reserved, libnix libinit.o transcribed) +
# sys-include/stabs.h, no startup code. Not libinit.o itself: its Resident has rt_Version 0, and ramlib refuses
# OpenLibrary(name, n) for a disk library whose Resident version is below n (I685p). MCC_LIB_VERSION is the one version
# source: the Resident (UP_LIB_VERSION in up_libinit.c) and LibVersion in each header file. Post-build check: cmake/mcc_check_romtag.cmake.
set(MCC_LIB_VERSION 5)
# UP-MCC.mcp's own version (UP_RT_VERSION): MUI 3.8, MUI 5 and OpenMUI prefs list a settings class only from version 11 on.
set(MCC_PREFS_VERSION 11)
set(MCC_LIBINIT_SRC lib/up_libinit.c)
set_source_files_properties(${MCC_LIBINIT_SRC} PROPERTIES COMPILE_OPTIONS "-fasm")
# up_mcc_lib_skeleton(tgt [own_version]): UP_LIB_VERSION is the up-mcc.library version the target opens; UP_RT_VERSION its own
# Resident/LibVersion (default MCC_LIB_VERSION).
function(up_mcc_lib_skeleton tgt)
  set(rt ${MCC_LIB_VERSION})
  if(ARGC GREATER 1)
    set(rt ${ARGV1})
  endif()
  target_compile_definitions(${tgt} PRIVATE "UP_LIB_VERSION=${MCC_LIB_VERSION}" "UP_RT_VERSION=${rt}")
  add_custom_command(TARGET ${tgt} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DBINARY=$<TARGET_FILE:${tgt}>" "-DVERSION=${rt}"
      -P "${PROJECT_SOURCE_DIR}/cmake/mcc_check_romtag.cmake"
    VERBATIM COMMENT "${tgt}: Resident version ${rt}")
endfunction()
# up_libinit.c first: the Resident must be in the first hunk, with its -1 returning code ahead of it
add_executable(up_spike_mcc ${MCC_LIBINIT_SRC} lib/libheader.c lib/spike_class.c)
set_target_properties(up_spike_mcc PROPERTIES OUTPUT_NAME "UP-Spike.mcc")
target_include_directories(up_spike_mcc PRIVATE "${AMIGA_GCC_ROOT}/m68k-amigaos/libnix/include")
target_link_options(up_spike_mcc PRIVATE -nostartfiles)
up_mcc_lib_skeleton(up_spike_mcc)

add_executable(mcc_spike demo/spike.c)
set_target_properties(mcc_spike PROPERTIES OUTPUT_NAME "mcc-spike")
target_link_libraries(mcc_spike PRIVATE mui)
# stabs.h emits the function table with asm() at file scope; -std=c99 hides the asm keyword, so the one file that uses it gets -fasm
set_source_files_properties(lib/libheader.c PROPERTIES COMPILE_OPTIONS "-fasm")

# I685h: up-mcc.library, the support library (theme, icons, font list; design section 8.4). Same skeleton as the spike; the
# functions are lib/support_lib.c from sel_mcc_static (also linked by the Selecta plugin), the table is in lib/support_libheader.c.
add_executable(up_mcc_library ${MCC_LIBINIT_SRC} lib/support_libheader.c lib/support_draw.c lib/support_draw_copy.c)
set_target_properties(up_mcc_library PROPERTIES OUTPUT_NAME "up-mcc.library")
target_include_directories(up_mcc_library PRIVATE "${AMIGA_GCC_ROOT}/m68k-amigaos/libnix/include")
target_link_libraries(up_mcc_library PRIVATE sel_mcc_static)
target_compile_definitions(up_mcc_library PRIVATE UP_MCC_STATIC_CTORS) # U1: it compiles the draw copy that includes up.h; takes the class-side declarations, not the client inlines
target_link_options(up_mcc_library PRIVATE -nostartfiles)
up_mcc_lib_skeleton(up_mcc_library)
set_source_files_properties(lib/support_libheader.c PROPERTIES COMPILE_OPTIONS "-fasm")

# The SFD file generates the C headers a client includes (proto/up_mcc.h, inline/up_mcc.h, clib/up_mcc_protos.h, pragmas) at build
# time with sfdc. up_mcc_header_check compiles a client against them.
set(MCC_SFDC "$ENV{HOME}/opt/amiga/bin/sfdc" CACHE FILEPATH "sfdc, the SFD to header generator")
set(MCC_SFD "${CMAKE_CURRENT_SOURCE_DIR}/dist/sfd/up-mcc_lib.sfd")
set(MCC_SFD_INC "${CMAKE_CURRENT_BINARY_DIR}/sfd_include")
set(MCC_SFD_HEADERS "${MCC_SFD_INC}/proto/up_mcc.h" "${MCC_SFD_INC}/inline/up_mcc.h" "${MCC_SFD_INC}/clib/up_mcc_protos.h"
  "${MCC_SFD_INC}/pragmas/up_mcc_pragmas.h")
add_custom_command(
  OUTPUT ${MCC_SFD_HEADERS}
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${MCC_SFD_INC}/proto" "${MCC_SFD_INC}/inline" "${MCC_SFD_INC}/clib" "${MCC_SFD_INC}/pragmas"
  COMMAND "${MCC_SFDC}" -q --target=m68k-amigaos --mode=proto "${MCC_SFD}" -o "${MCC_SFD_INC}/proto/up_mcc.h"
  COMMAND "${MCC_SFDC}" -q --target=m68k-amigaos --mode=macros "${MCC_SFD}" -o "${MCC_SFD_INC}/inline/up_mcc.h"
  COMMAND "${MCC_SFDC}" -q --target=m68k-amigaos --mode=clib "${MCC_SFD}" -o "${MCC_SFD_INC}/clib/up_mcc_protos.h"
  COMMAND "${MCC_SFDC}" -q --target=m68k-amigaos --mode=pragmas "${MCC_SFD}" -o "${MCC_SFD_INC}/pragmas/up_mcc_pragmas.h"
  DEPENDS "${MCC_SFD}" COMMENT "sfdc: headers of up-mcc.library")
# One target owns the generating command; consumers depend on it. Listing the outputs as sources of several targets raced under -j.
add_custom_target(up_mcc_sfd_headers DEPENDS ${MCC_SFD_HEADERS})
add_library(up_mcc_header_check OBJECT demo/support_header_check.c)
add_dependencies(up_mcc_header_check up_mcc_sfd_headers)
target_include_directories(up_mcc_header_check PRIVATE "${MCC_SFD_INC}" "${MCC_DIR}/include")

# I685i: one library per class from lib/classheader.c. up_libinit.c first (Resident), -nostartfiles, the class file with
# -DUP_MCC_LIBRARY so its constructors use the class the library init made, everything else from sel_mcc_static (open up-mcc.library
# instead of linking the static support code is a later row). The check at the end compares each target's SOURCES with the list.
# I685n: what every .mcc/.mcp compiles itself, ahead of the archive, so the linker never pulls the archive's token store and registry
# (src/map/up_store.c) or its draw context list: the client of the store (UP_CLASS_LIBRARY) and the draw code that registers with it.
set(MCC_CLIENT_SOURCES src/map/up_store_client.c lib/classlib_draw_shims.c lib/classlib_shims.c src/mui_aa_clip.c)
function(up_add_class_library name class_source desc)
  set(tgt "up_mcc_${name}")
  add_executable(${tgt} ${MCC_LIBINIT_SRC} lib/classheader.c "${class_source}" ${MCC_CLIENT_SOURCES})
  add_dependencies(${tgt} up_mcc_sfd_headers)
  set_target_properties(${tgt} PROPERTIES OUTPUT_NAME "UP-${name}.mcc")
  target_include_directories(${tgt} PRIVATE "${AMIGA_GCC_ROOT}/m68k-amigaos/libnix/include" "${MCC_SFD_INC}")
  target_compile_definitions(${tgt} PRIVATE "UP_CLASS_NAME=\"${name}\"" "UP_CLASS_DESC=${desc}" UP_MCC_LIBRARY UP_CLASS_LIBRARY)
  target_link_libraries(${tgt} PRIVATE sel_mcc_static)
  target_link_options(${tgt} PRIVATE -nostartfiles -Wl,--gc-sections)
  target_compile_options(${tgt} PRIVATE -ffunction-sections -fdata-sections)
  up_mcc_lib_skeleton(${tgt})
  set_source_files_properties(lib/classheader.c PROPERTIES COMPILE_OPTIONS "-fasm")
  get_target_property(srcs ${tgt} SOURCES)
  if(NOT "${class_source}" IN_LIST MCC_STATIC_SOURCES OR NOT "${class_source}" IN_LIST srcs)
    message(FATAL_ERROR "${tgt}: class source ${class_source} is not the one sel_mcc_static compiles")
  endif()
endfunction()
find_program(MCC_NM NAMES m68k-amigaos-nm HINTS "${AMIGA_GCC_ROOT}/bin" "$ENV{HOME}/opt/amiga/bin" REQUIRED)
# I685n: post-build nm check on every .mcc/.mcp: no token store, no registry (cmake/mcc_check_classlibs.cmake, nm mode).
function(up_check_no_store tgt)
  add_custom_command(TARGET ${tgt} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DNM=${MCC_NM}" "-DBINARY=$<TARGET_FILE:${tgt}>" "-DNM_OUT=$<TARGET_FILE:${tgt}>.nm-store.txt"
      -P "${PROJECT_SOURCE_DIR}/cmake/mcc_check_classlibs.cmake"
    VERBATIM COMMENT "${tgt}: no theme store symbols")
endfunction()
# I1491a: post-build slim gates on every class library (not the prefs library, which writes theme files itself): no theme parser or
# writer, no libnix stdio, no draw implementation, no sibling dispatcher (cmake/mcc_check_slim.cmake). No size limit (owner 2026-11-26).
# UP-Textarea's class code is size-bound, not speed-bound: -Os on it saves ~1.3 KB (14928 -> under 14336 with double/triple-click select).
# gcc honours the last -O, so this overrides the Release -O2.
set_source_files_properties(src/class/mui_aatextarea_class.c PROPERTIES COMPILE_OPTIONS "-Os")
function(up_check_slim tgt desc)
  string(REGEX REPLACE "_class_desc$" "" _own "${desc}")
  add_custom_command(TARGET ${tgt} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DNM=${MCC_NM}" "-DBINARY=$<TARGET_FILE:${tgt}>" "-DOWN=_${_own}_dispatch"
      -P "${PROJECT_SOURCE_DIR}/cmake/mcc_check_slim.cmake"
    VERBATIM COMMENT "${tgt}: slim (banned symbols)")
endfunction()
foreach(row ${MCC_CLASS_LIBS})
  string(REPLACE "|" ";" cols "${row}")
  list(GET cols 0 n)
  list(GET cols 1 s)
  list(GET cols 2 d)
  up_add_class_library(${n} "${s}" ${d})
  up_check_no_store(up_mcc_${n})
  up_check_slim(up_mcc_${n} ${d})
endforeach()
# I685j: UP-MCC.mcp from the same skeleton (UP_PREFS_LIBRARY: MCC_Query(1) returns the class).
add_executable(up_mcc_prefs ${MCC_LIBINIT_SRC} lib/classheader.c prefs/up_prefs.c src/map/up_store_client.c src/mui_aa_draw.c)
add_dependencies(up_mcc_prefs up_mcc_sfd_headers)
set_target_properties(up_mcc_prefs PROPERTIES OUTPUT_NAME "${MCC_PREFS_NAME}")
target_include_directories(up_mcc_prefs PRIVATE "${AMIGA_GCC_ROOT}/m68k-amigaos/libnix/include" "${MCC_SFD_INC}")
target_compile_definitions(up_mcc_prefs PRIVATE "UP_CLASS_NAME=\"MCC\"" UP_CLASS_DESC=up_prefs_class_desc UP_MCC_LIBRARY UP_PREFS_LIBRARY UP_CLASS_LIBRARY)
target_link_libraries(up_mcc_prefs PRIVATE sel_mcc_static)
target_link_options(up_mcc_prefs PRIVATE -nostartfiles)
up_mcc_lib_skeleton(up_mcc_prefs ${MCC_PREFS_VERSION})
up_check_no_store(up_mcc_prefs)
# every row of MCC_CLASS_LIBS, from the same list the up_mcc_<Name> foreach builds: a hand list here drifted and left out
# NBitmap, Register, Title, Busy, Hyperlink, HotkeyString, NFloattext, NBalance, NListview and Aboutbox (row 1335)
add_custom_target(up_mcc_classes DEPENDS up_mcc_prefs)
foreach(n ${_mcc_names})
  add_dependencies(up_mcc_classes up_mcc_${n})
endforeach()

# I685k: UP-Demo (demo/updemo.c). Headers: the release set staged here (include/mcc/*.h plus the one header up.h needs,
# selecta/uimodel/tokens.h, which the release archive carries as Developer/include/selecta/uimodel/tokens.h) and the sfdc headers. No Selecta
# include path and no link against sel_mcc_static.
configure_file("${MCC_DIR}/include/mcc/up.h" "${MCC_RELEASE_INC}/mcc/up.h" COPYONLY)
configure_file("${MCC_DIR}/include/mcc/up_lib.h" "${MCC_RELEASE_INC}/mcc/up_lib.h" COPYONLY)
configure_file("${PROJECT_SOURCE_DIR}/include/selecta/uimodel/tokens.h" "${MCC_RELEASE_INC}/selecta/uimodel/tokens.h" COPYONLY)
add_executable(up_demo demo/updemo.c)
add_dependencies(up_demo up_mcc_sfd_headers)
set_target_properties(up_demo PROPERTIES OUTPUT_NAME "UP-Demo")
target_include_directories(up_demo PRIVATE ${MCC_DEMO_INCLUDES})
target_link_libraries(up_demo PRIVATE ${MCC_DEMO_LIBS})
get_target_property(_demo_inc up_demo INCLUDE_DIRECTORIES)
get_target_property(_demo_libs up_demo LINK_LIBRARIES)
if(NOT "${_demo_inc}" STREQUAL "${MCC_DEMO_INCLUDES}" OR NOT "${_demo_libs}" STREQUAL "${MCC_DEMO_LIBS}")
  message(FATAL_ERROR "up_demo: include/link interface differs from MCC_DEMO_INCLUDES/MCC_DEMO_LIBS (${_demo_inc} | ${_demo_libs})")
endif()
# Gate item 1 symbol check, part of the build: nm on the finished UP-Demo; the count goes to UP-Demo.nm-count.txt.
add_custom_command(TARGET up_demo POST_BUILD
  COMMAND "${CMAKE_COMMAND}" "-DNM=${MCC_NM}" "-DBINARY=$<TARGET_FILE:up_demo>" "-DCOUNT_FILE=$<TARGET_FILE:up_demo>.nm-count.txt"
    -P "${PROJECT_SOURCE_DIR}/cmake/mcc_check_demo_symbols.cmake"
  VERBATIM COMMENT "UP-Demo: no class code symbols")

# I685l: the distribution tree (design section 9). cmake/mcc_dist.cmake stages UP-MCC/ from the build products and the sources, checks
# the layout, and when lha is found packs UP-MCC.lha next to it. No lha: the staged tree stays and the CI step zips it.
set(MCC_DIST_DIR "${CMAKE_CURRENT_BINARY_DIR}/dist")
find_program(MCC_LHA NAMES lha)
add_custom_target(up_mcc_dist
  COMMAND "${CMAKE_COMMAND}" -DMODE=stage "-DDEST=${MCC_DIST_DIR}/UP-MCC" "-DBIN_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSFD_INC=${MCC_SFD_INC}"
    "-DROOT=${PROJECT_SOURCE_DIR}" "-DCLASS_NAMES=${MCC_CLASS_NAMES}" -P "${PROJECT_SOURCE_DIR}/cmake/mcc_dist.cmake"
  COMMAND "${CMAKE_COMMAND}" -E copy "${MCC_DIR}/dist/UP-MCC.readme" "${MCC_DIST_DIR}/UP-MCC.readme"
  VERBATIM COMMENT "Staging UP-MCC (section 9)")
add_dependencies(up_mcc_dist up_mcc_library up_mcc_classes up_demo up_mcc_header_check)
if(MCC_LHA)
  add_custom_command(TARGET up_mcc_dist POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E remove -f "${MCC_DIST_DIR}/UP-MCC.lha"
    COMMAND "${MCC_LHA}" ao5 "${MCC_DIST_DIR}/UP-MCC.lha" UP-MCC
    WORKING_DIRECTORY "${MCC_DIST_DIR}" VERBATIM COMMENT "Packing UP-MCC.lha")
else()
  message(STATUS "up_mcc_dist: lha not found, the staged tree is not packed (CI zips it)")
endif()
