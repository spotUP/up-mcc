/* UP- MUI class package: the only place the MUI tag base is written (design 2026-11-06-mui-mcc-package.md section 8.2, decision D1).
 * Every attribute and method number of the package is UP_TAG(class index, offset). Interim base until a registered MUI serial
 * exists; the swap is this one line plus a major version bump. */
#ifndef MCC_UP_H
#define MCC_UP_H

#if defined(__amigaos__) || defined(AMIGA)
#include <exec/types.h>
#include <intuition/classusr.h>
#include <utility/hooks.h>
#include <utility/tagitem.h>
typedef ULONG UP_Data; /* ti_Data */
#else
/* Host (tests, no Amiga headers): the names the macros, the tag lists and the hook tags need, with the Amiga values. */
#include <stddef.h>
#include <stdint.h>
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef char* STRPTR;
typedef void* APTR;
typedef uint16_t UWORD;
typedef int16_t WORD;
typedef uintptr_t UP_Data; /* ti_Data: wide enough for a pointer on the host */
typedef ULONG Object;
typedef ULONG Tag; /* ti_Tag */
#define TAG_DONE 0UL
#define TAG_IGNORE 1UL
#define TAG_MORE 2UL
#define TAG_USER (1UL << 31)
struct TagItem {
    ULONG ti_Tag;
    UP_Data ti_Data;
};
struct Hook { /* the three fields the package reads; the Amiga struct has a MinNode in front */
    void* h_Entry;
    void* h_SubEntry;
    void* h_Data;
};
/* MUI tags the class reads (Amiga values; the real header is not on the host). */
#define MUIA_Background 0x8042545bUL
#define MUIA_ControlChar 0x8042120bUL
#define MUIA_CycleChain 0x80421ce7UL
#define MUIA_FixHeight 0x8042a92bUL
#define MUIA_FixWidth 0x8042a3f1UL
#define MUIA_Frame 0x8042ac64UL
#define MUIA_InputMode 0x8042fb04UL
#define MUIA_Numeric_Max 0x8042d78aUL
#define MUIA_Numeric_Min 0x8042e404UL
#define MUIA_Numeric_Value 0x8042ae3aUL
#define MUIA_Selected 0x8042654bUL
#define MUIA_ShortHelp 0x80423bbcUL
#define MUIA_ShowMe 0x80429ba8UL
#define MUIA_String_MaxLen 0x80424984UL
#define MUIA_String_Secret 0x80428769UL
#define MUIA_Weight 0x80421d1fUL
#define MUIV_Frame_None 0UL
#endif
#define UP_D(x) ((UP_Data)(uintptr_t)(x)) /* a value or pointer as ti_Data */

#define UP_TAGBASE (TAG_USER | 0x53410000UL)
#define UP_TAG(cls, n) (UP_TAGBASE | ((ULONG)(cls) << 8) | (ULONG)(n))

/* Class index byte (design 8.2) */
#define UP_CLS_TEXT 0x00     /* UP-Text */
#define UP_CLS_PROGRESS 0x01 /* UP-Progress / slider value */
#define UP_CLS_CYCLE 0x02
#define UP_CLS_TABS 0x03
#define UP_CLS_SCROLLER 0x04
#define UP_CLS_LIST 0x05
#define UP_CLS_BUTTON 0x06
#define UP_CLS_FIELD 0x07
#define UP_CLS_PANEL 0x08
#define UP_CLS_BALANCE 0x09
#define UP_CLS_CHECKMARK 0x0A
#define UP_CLS_RADIO 0x0B
#define UP_CLS_POPSTRING 0x0C
#define UP_CLS_POPLIST 0x0D
#define UP_CLS_NUMERIC 0x11 /* UP-Numericbutton */
#define UP_CLS_SCALE 0x12   /* UP-Scale */
#define UP_CLS_COLORFIELD 0x13 /* UP-Colorfield */
#define UP_CLS_PALETTE 0x14    /* UP-Palette */
#define UP_CLS_IMAGE 0x15   /* UP-Image */
#define UP_CLS_MENU 0x16    /* UP-Menu */
#define UP_CLS_TEXTAREA 0x17 /* UP-TextArea */
#define UP_CLS_RECTANGLE 0x18 /* UP-Rectangle */
#define UP_CLS_FLOATTEXT 0x19 /* UP-Floattext */
#define UP_CLS_POPOBJECT 0x1C /* UP-Popobject */
#define UP_CLS_POPASL 0x1D    /* UP-Popasl */
#define UP_CLS_POPSCREEN 0x1E /* UP-Popscreen (no own attributes) */
#define UP_CLS_SCROLLGROUP 0x0E
#define UP_CLS_VIRTGROUP 0x10
#define UP_CLS_SHARED 0x0F /* tooltip and shared */
#define UP_CLS_KNOB 0x1A       /* UP-Knob: MUIA_Numeric_* tags and methods, no own tags */
#define UP_CLS_LEVELMETER 0x1B /* UP-Levelmeter: MUIA_Numeric_* plus MUIA_Levelmeter_Label (ISG STRPTR, must outlive the object) */
#define UP_CLS_DIRLIST 0x24     /* UP-Dirlist */
#define UP_CLS_VOLUMELIST 0x25  /* UP-Volumelist (no own attributes) */
#define UP_CLS_SCRMODELIST 0x26 /* UP-Scrmodelist */

/* ---- Attributes (UPA_), methods (UPM_) and enumeration values (UPV_) of every class (design 8.3). The numbers are written here
 * and nowhere else. I/S/G: settable at construction / later / readable. ---- */

/* UP-Text */
#define UPA_Text_Contents UP_TAG(UP_CLS_TEXT, 0x01) /* ISG STRPTR copied into the object; redraws only when it changed */
#define UPA_Text_Widest UP_TAG(UP_CLS_TEXT, 0x02)   /* I STRPTR longest text the line shows (default width); absent = contents */
#define UPA_Text_Tone UP_TAG(UP_CLS_TEXT, 0x03)     /* I UPV_Text_Tone_* */
#define UPA_Text_Align UP_TAG(UP_CLS_TEXT, 0x04)    /* I UPV_Text_Align_* */
#define UPA_Text_Ellipsis UP_TAG(UP_CLS_TEXT, 0x05) /* I BOOL cut with "..." when wider than the box */
#define UPA_Text_Fixed UP_TAG(UP_CLS_TEXT, 0x06)    /* I BOOL never wider than the default width of the widest text */
#define UPA_Text_FillHeight UP_TAG(UP_CLS_TEXT, 0x07) /* I BOOL grow to the height of the row, so the erase covers the whole row */
#define UPA_Text_Timeout UP_TAG(UP_CLS_TEXT, 0x08)  /* IS ULONG ms: a non-empty UPA_Text_Contents set clears itself this long later (0 = stays); a newer text restarts the clock */
enum { UPV_Text_Tone_Normal, UPV_Text_Tone_Muted, UPV_Text_Tone_Title, UPV_Text_Tone_Heading, UPV_Text_Tone_Link }; /* Link: Accent colour (UP-Hyperlink) */
enum { UPV_Text_Align_Left, UPV_Text_Align_Centre, UPV_Text_Align_Right };

/* UP-Progress and the slider value */
#define UPA_Progress_Value UP_TAG(UP_CLS_PROGRESS, 0x01) /* ISG LONG: filled part */
#define UPA_Progress_Max UP_TAG(UP_CLS_PROGRESS, 0x02)   /* ISG LONG: value that fills the bar */
#define UPA_Progress_FillHeight UP_TAG(UP_CLS_PROGRESS, 0x03) /* I BOOL grow to the height of the row, track centred, the erase covers the whole box */
/* UP-Slider tick marks, for example chapters on a seek bar. The array is copied, so it may change after the call. Give both tags in one
 * tag list: one without the other clears the ticks, as does a count of 0 or a NULL array. */
#define UPA_Slider_Marks UP_TAG(UP_CLS_PROGRESS, 0x10)     /* IS const UWORD*: positions in permille of the track (0..1000), in any order */
#define UPA_Slider_MarkCount UP_TAG(UP_CLS_PROGRESS, 0x11) /* IS LONG: entries in UPA_Slider_Marks; those past UP_SLIDER_MARKS_MAX are ignored */
#define UP_SLIDER_MARKS_MAX 64

/* UP-Checkmark: MUIA_Selected (ISG BOOL, notifies) is the checked value, as for MUIC_Checkmark */
#define UPA_Checkmark_Label UP_TAG(UP_CLS_CHECKMARK, 0x01) /* I STRPTR text right of the box; must outlive the object; absent = box only */

/* UP-Radio */
#define UPA_Radio_Entries UP_TAG(UP_CLS_RADIO, 0x01) /* I char**: NULL terminated, must outlive the object */
#define UPA_Radio_Active UP_TAG(UP_CLS_RADIO, 0x02)  /* ISG LONG: index of the chosen entry (notifies) */

/* UP-Virtgroup: a group whose contents (MUIA_Group_Child) are laid out at their own size, larger than the view, and shown through it at an offset */
#define UPA_Virtgroup_Left UP_TAG(UP_CLS_VIRTGROUP, 0x01)   /* ISG LONG: pixels the contents are shifted left; clamped to the contents */
#define UPA_Virtgroup_Top UP_TAG(UP_CLS_VIRTGROUP, 0x02)    /* ISG LONG: pixels the contents are shifted up; clamped to the contents */
#define UPA_Virtgroup_Width UP_TAG(UP_CLS_VIRTGROUP, 0x03)  /* G LONG: width of the contents */
#define UPA_Virtgroup_Height UP_TAG(UP_CLS_VIRTGROUP, 0x04) /* G LONG: height of the contents */

/* UP-Scrollgroup: a virtgroup with an UP-Scroller on the right that shows only while the contents are taller than the view */
#define UPA_Scrollgroup_Top UP_TAG(UP_CLS_SCROLLGROUP, 0x01) /* ISG LONG: pixels the contents are scrolled up */

/* UP-Cycle */
#define UPA_Cycle_Active UP_TAG(UP_CLS_CYCLE, 0x01)  /* ISG LONG: index of the shown entry (notifies) */
#define UPA_Cycle_Entries UP_TAG(UP_CLS_CYCLE, 0x02) /* I char**: NULL terminated, must outlive the object; optional: without it the cycle is empty (draws no text, no popup, Up/Down do nothing) */
#define UPM_Cycle_Closed UP_TAG(UP_CLS_CYCLE, 0x11)      /* method: the popup window closed. Internal */
#define UPM_Cycle_Deactivated UP_TAG(UP_CLS_CYCLE, 0x12) /* method: the popup window lost activation. Internal */
#define UPM_Cycle_PushClose UP_TAG(UP_CLS_CYCLE, 0x13)   /* method: queue the close of the popup window (a pick or Esc in it). Internal */
#define UPM_Cycle_Open UP_TAG(UP_CLS_CYCLE, 0x14)        /* method: open the popup, pushed out of the button release. Internal */

/* UP-Popstring: a UP-Field plus a button that opens a popup window under the object (MUIC_Popstring, simplified). One popup window per
 * object, created at the first open and reused; it closes on a pick, Esc, a click outside or another click on the button. */
#define UPA_Popstring_String UP_TAG(UP_CLS_POPSTRING, 0x01)   /* IG Object*: the string object (default a UP-Field); MUIA_String_Contents set/get are forwarded to it */
#define UPA_Popstring_Button UP_TAG(UP_CLS_POPSTRING, 0x02)   /* I Object*: the button that opens the popup (default a UP-Button with a chevron) */
#define UPA_Popstring_Popup UP_TAG(UP_CLS_POPSTRING, 0x03)    /* ISG Object*: root object of the popup window, owned by the class from then on; it is disposed with the owner window's cleanup (get then gives NULL), set a new one before the next open */
#define UPA_Popstring_OpenHook UP_TAG(UP_CLS_POPSTRING, 0x04) /* IS struct Hook*: called before the popup opens, object = the popup root, message = the string object; returns FALSE to refuse */
#define UPA_Popstring_CloseHook UP_TAG(UP_CLS_POPSTRING, 0x05) /* IS struct Hook*: called once after the popup closed, object = the popup root, message = the string object */
#define UPA_Popstring_Open UP_TAG(UP_CLS_POPSTRING, 0x06)     /* ISG BOOL: the popup is open; set TRUE opens, FALSE closes (notifies) */
#define UPA_Popstring_NoActivate UP_TAG(UP_CLS_POPSTRING, 0x07) /* I BOOL: the popup window opens inactive, so typing stays in the string (autocomplete); default FALSE */
#define UPM_Popstring_Click UP_TAG(UP_CLS_POPSTRING, 0x10)    /* method: the button was pressed (toggle). Internal, used by the button notify */
#define UPM_Popstring_Closed UP_TAG(UP_CLS_POPSTRING, 0x11)   /* method: the popup window closed. Internal */
#define UPM_Popstring_Deactivated UP_TAG(UP_CLS_POPSTRING, 0x12) /* method: the popup window lost activation. Internal */

/* UP-Poplist: a Popstring whose popup is a UP-List; the chosen entry is copied into the string. */
#define UPA_Poplist_Entries UP_TAG(UP_CLS_POPLIST, 0x01) /* I char**: NULL terminated, must outlive the object */
#define UPA_Poplist_Active UP_TAG(UP_CLS_POPLIST, 0x02)  /* ISG LONG: chosen entry, -1 none (default); setting it fills the string; notifies */
/* Poplist also takes UPA_Popstring_String, _Button, _OpenHook, _CloseHook, _Open. */

/* UP-Popobject (MUIC_Popobject): a Popstring with any object as popup. Every UP-Pop* class also takes the MUI 3.8 ids of its own and of
 * MUIC_Popstring (MUIA_Popobject_*, MUIA_Popasl_*, MUIA_Popstring_String/_Button/_OpenHook/_CloseHook) and the methods MUIM_Popstring_Open
 * and MUIM_Popstring_Close (result TRUE runs the ObjStrHook). Hooks take the MUI order: object = the popup object, message = the string. */
#define UPA_Popobject_Object UP_TAG(UP_CLS_POPOBJECT, 0x01)     /* IG Object*: the popup object (as UPA_Popstring_Popup) */
#define UPA_Popobject_StrObjHook UP_TAG(UP_CLS_POPOBJECT, 0x02) /* ISG struct Hook*: before the popup opens (string to object); FALSE refuses the open */
#define UPA_Popobject_ObjStrHook UP_TAG(UP_CLS_POPOBJECT, 0x03) /* ISG struct Hook*: after a successful close, MUIM_Popstring_Close TRUE (object to string) */
#define UPA_Popobject_WindowHook UP_TAG(UP_CLS_POPOBJECT, 0x04) /* ISG struct Hook*: before every open, object = the popup object, message = the popup window */
#define UPA_Popobject_Follow UP_TAG(UP_CLS_POPOBJECT, 0x05)     /* ISG BOOL: stored for MUI compatibility (default TRUE); the popup is placed under the object at every open */
#define UPA_Popobject_Light UP_TAG(UP_CLS_POPOBJECT, 0x06)      /* ISG BOOL: stored for MUI compatibility (default FALSE); the popup window is always borderless */
#define UPA_Popobject_Volatile UP_TAG(UP_CLS_POPOBJECT, 0x07)   /* ISG BOOL: stored for MUI compatibility (default TRUE); a hidden object always closes its popup */

/* UP-Popasl (MUIC_Popasl): the button opens an ASL file, font or screen mode requester; ASL tags in the creation list go to the
 * requester. Without a StopHook the result is written into the string: the path, "name/size", or the display ID as 0x%08lX. */
#define UPA_Popasl_Type UP_TAG(UP_CLS_POPASL, 0x01)      /* IG ULONG: ASL_FileRequest (default), ASL_FontRequest or ASL_ScreenModeRequest */
#define UPA_Popasl_Active UP_TAG(UP_CLS_POPASL, 0x02)    /* G BOOL: the requester is open (notifies) */
#define UPA_Popasl_StartHook UP_TAG(UP_CLS_POPASL, 0x03) /* ISG struct Hook*: object = the Popasl, message = the requester tag list (may be changed); FALSE cancels */
#define UPA_Popasl_StopHook UP_TAG(UP_CLS_POPASL, 0x04)  /* ISG struct Hook*: after a successful request, object = the Popasl, message = the requester; replaces the string fill */

/* UP-Popscreen (MUIC_Popscreen): a Poplist whose entries are the public screen names, read again at every open. */

/* UP-Numericbutton (MUIC_Numericbutton equivalent): a button showing the number; a click opens a small popup slider under it, a
 * horizontal drag over the button changes the value directly (two button widths sweep the range). */
#define UPA_Numeric_Min UP_TAG(UP_CLS_NUMERIC, 0x01)   /* ISG LONG: lowest value (default 0) */
#define UPA_Numeric_Max UP_TAG(UP_CLS_NUMERIC, 0x02)   /* ISG LONG: highest value (default 100) */
#define UPA_Numeric_Value UP_TAG(UP_CLS_NUMERIC, 0x03) /* ISG LONG: current value, clamped to Min..Max (notifies) */
#define UPM_Numeric_Deactivated UP_TAG(UP_CLS_NUMERIC, 0x10) /* method: the popup window lost activation. Internal */
#define UPM_Numeric_Closed UP_TAG(UP_CLS_NUMERIC, 0x11)      /* method: the popup window closed. Internal */

/* UP-Scale (MUIC_Scale equivalent): a horizontal tick ruler with the end and middle values as labels, meant under a UP-Slider. */
#define UPA_Scale_Min UP_TAG(UP_CLS_SCALE, 0x01)   /* ISG LONG: value at the left end (default 0) */
#define UPA_Scale_Max UP_TAG(UP_CLS_SCALE, 0x02)   /* ISG LONG: value at the right end (default 100) */
#define UPA_Scale_Ticks UP_TAG(UP_CLS_SCALE, 0x03) /* ISG LONG: number of ticks, 2..64 (default 11) */

/* UP-Colorfield (MUIC_Coloradjust-like swatch): shows one RGB colour; a click notifies MUIA_Pressed, as a UP-Button does. */
#define UPA_Colorfield_RGB UP_TAG(UP_CLS_COLORFIELD, 0x01) /* ISG ULONG: 0xRRGGBB shown (default 0, black) */

/* UP-Palette: a grid of colour swatches, one active; a click or the cursor keys (while it is the active object) choose it. */
#define UPA_Palette_Entries UP_TAG(UP_CLS_PALETTE, 0x01) /* I ULONG*: array of 0xRRGGBB, copied at construction (at most 256) */
#define UPA_Palette_Count UP_TAG(UP_CLS_PALETTE, 0x02)   /* I LONG: number of entries in UPA_Palette_Entries */
#define UPA_Palette_Active UP_TAG(UP_CLS_PALETTE, 0x03)  /* ISG LONG: index of the chosen swatch (default 0; notifies) */
#define UPA_Palette_Columns UP_TAG(UP_CLS_PALETTE, 0x04) /* I LONG: swatches per row (default 8, at most the entry count) */

/* UP-Image (MUIC_Dtpic-like): a picture from a file (picture.datatype, remapped to the window screen) or from a caller bitmap, on the panel
 * background. Without picture.datatype, a readable file or any bitmap the box stays empty (an outline only). */
#define UPA_Image_File UP_TAG(UP_CLS_IMAGE, 0x01)   /* IS STRPTR: path of the picture, copied (at most 255 characters); set reloads and redraws */
#define UPA_Image_Bitmap UP_TAG(UP_CLS_IMAGE, 0x02) /* IS struct BitMap*: caller bitmap shown instead of a file; NOT copied, must stay valid; wins over the file */
#define UPA_Image_Fit UP_TAG(UP_CLS_IMAGE, 0x03)    /* I BOOL: scale to the box keeping the aspect (the box then stretches); default FALSE = the picture size */
/* MUIC_Bitmap / MUIC_Bodychunk attributes (MUI 3.8 semantics). Remapping (SourceColors or MappingTable) and masks apply to UPA_Image_Bitmap and
 * UPA_Image_Body, not to a file (picture.datatype remaps that itself). A set of any of them rebuilds the picture when shown. */
#define UPA_Image_Width UP_TAG(UP_CLS_IMAGE, 0x04)          /* IS LONG: pixels of the bitmap shown (MUIA_Bitmap_Width); required with a body; default the bitmap width */
#define UPA_Image_Height UP_TAG(UP_CLS_IMAGE, 0x05)         /* IS LONG: rows shown (MUIA_Bitmap_Height); required with a body */
#define UPA_Image_SourceColors UP_TAG(UP_CLS_IMAGE, 0x06)   /* IS ULONG*: 32-bit R,G,B triplets of the source colours; each gets the best screen pen. Must stay valid */
#define UPA_Image_MappingTable UP_TAG(UP_CLS_IMAGE, 0x07)   /* IS UBYTE*: source colour -> screen pen; wins over SourceColors. Must stay valid */
#define UPA_Image_Precision UP_TAG(UP_CLS_IMAGE, 0x08)      /* IS LONG: ObtainBestPen OBP_Precision for SourceColors (default PRECISION_GUI) */
#define UPA_Image_Transparent UP_TAG(UP_CLS_IMAGE, 0x09)    /* IS LONG: source colour drawn transparent (-1 none, default); unscaled only */
#define UPA_Image_UseFriend UP_TAG(UP_CLS_IMAGE, 0x0A)      /* I BOOL: the remapped bitmap is a friend of the screen bitmap (default FALSE) */
#define UPA_Image_RemappedBitmap UP_TAG(UP_CLS_IMAGE, 0x0B) /* G struct BitMap*: the bitmap drawn (remapped copy or the source), valid between Setup and Cleanup */
#define UPA_Image_Body UP_TAG(UP_CLS_IMAGE, 0x0C)           /* IS UBYTE*: ILBM BODY data (MUIA_Bodychunk_Body), unpacked into an own bitmap at Setup. Must stay valid */
#define UPA_Image_Compression UP_TAG(UP_CLS_IMAGE, 0x0D)    /* IS LONG: 0 none, 1 ByteRun1 (cmpByteRun1) */
#define UPA_Image_Depth UP_TAG(UP_CLS_IMAGE, 0x0E)          /* IS LONG: planes in the body, 1..8 */
#define UPA_Image_Masking UP_TAG(UP_CLS_IMAGE, 0x0F)        /* IS LONG: 0 none, 1 a mask plane follows each row's planes (mskHasMask, used as the mask), 2 UPA_Image_Transparent */
/* MUI gap B1: UP-Bitmap, UP-Bodychunk, UP-Dtpic, UP-Pixmap and UP-Rawimage are UP-Image under the MUI class names (one source, one .mcc
 * each, no own class index). Every one of them takes the UPA_Image_ tags above and the MUI ids: MUIA_Bitmap_* and MUIA_Bodychunk_* (MUI 3.8
 * mui.h) on the same fields, MUIA_Dtpic_Name as UPA_Image_File, and the OpenMUI Pixmap/Rawimage ids below (MUIA_Pixmap_Width/Height are
 * UPA_Image_Width/Height). The MUI 3.8 mui.h names none of the ids below; the values are OpenMUI's. */
#ifndef MUIA_Dtpic_Name
#define MUIA_Dtpic_Name 0x80423d72UL /* IS STRPTR: picture file loaded through picture.datatype (= UPA_Image_File) */
#endif
#ifndef MUIA_Pixmap_Data
#define MUIA_Pixmap_Data 0x80429ea0UL           /* IS APTR: pixel data (Format, maybe Compression); NOT copied, must stay valid */
#define MUIA_Pixmap_Format 0x8042ab14UL         /* IS LONG: MUIV_Pixmap_Format_CLUT8 / _RGB24 / _ARGB32 (bytes A,R,G,B) */
#define MUIA_Pixmap_Width 0x8042ccb8UL          /* IS LONG: pixels per row */
#define MUIA_Pixmap_Height 0x804288beUL         /* IS LONG: rows */
#define MUIA_Pixmap_CLUT 0x8042042aUL           /* IS ULONG*: 256 0x00RRGGBB entries for CLUT8; must stay valid */
#define MUIA_Pixmap_Alpha 0x80421fefUL          /* IS LONG: accepted and ignored (an ARGB32 alpha of 0x80 or more is opaque, less is transparent) */
#define MUIA_Pixmap_Compression 0x8042ce74UL    /* IS LONG: MUIV_Pixmap_Compression_None / _RLE; BZip2 and Z leave the box empty */
#define MUIA_Pixmap_CompressedSize 0x8042e7e4UL /* IS ULONG: bytes of compressed Data */
#define MUIV_Pixmap_Format_CLUT8 0
#define MUIV_Pixmap_Format_RGB24 1
#define MUIV_Pixmap_Format_ARGB32 2
#define MUIV_Pixmap_Compression_None 0
#define MUIV_Pixmap_Compression_RLE 1
#define MUIV_Pixmap_Compression_BZip2 2
#define MUIV_Pixmap_Compression_Z 3
#endif
#ifndef MUIA_Rawimage_Data
#define MUIA_Rawimage_Data 0xfed10014UL /* IS struct MUI_RawimageData*: ARGB or RGB pixels with their size; NOT copied, must stay valid */
struct MUI_RawimageData {
    ULONG ri_Width, ri_Height;
    ULONG ri_Format; /* 0 ARGB, 1 RGB, or MAKE_ID('R','L','E',f) / ('B','Z','2',f) / ('Z',0,0,f) / ('L','Z','M',f) with f 0 ARGB, 1 RGB */
    ULONG ri_Size;   /* bytes of compressed ri_Data */
    ULONG ri_Data[1];
};
#endif
/* UP-NBitmap: UP-Image under the NBitmap.mcc name (public ids of NBitmap_mcc.h). Normal is a file name (Type File) or pixel data
 * (CLUT8 / RGB24 / ARGB32, drawn as UP-Pixmap); Label, Button, Ghosted, Selected, MaxWidth, MaxHeight and Alpha are accepted and ignored. */
#ifndef MUIA_NBitmap_Type
#define MUIA_NBitmap_Type 0xa94f0000UL      /* I LONG: MUIV_NBitmap_Type_* */
#define MUIA_NBitmap_Label 0xa94f0001UL     /* I STRPTR: ignored */
#define MUIA_NBitmap_Button 0xa94f0002UL    /* I BOOL: ignored */
#define MUIA_NBitmap_Normal 0xa94f0003UL    /* I APTR: file name or pixel data; NOT copied for data, must stay valid */
#define MUIA_NBitmap_Ghosted 0xa94f0004UL   /* I APTR: ignored */
#define MUIA_NBitmap_Selected 0xa94f0005UL  /* I APTR: ignored */
#define MUIA_NBitmap_Width 0xa94f0006UL     /* I LONG: pixels per row of the data */
#define MUIA_NBitmap_Height 0xa94f0007UL    /* I LONG: rows of the data */
#define MUIA_NBitmap_MaxWidth 0xa94f0008UL  /* I LONG: ignored */
#define MUIA_NBitmap_MaxHeight 0xa94f0009UL /* I LONG: ignored */
#define MUIA_NBitmap_CLUT 0xa94f000aUL      /* I ULONG*: 256 0x00RRGGBB entries for CLUT8 */
#define MUIA_NBitmap_Alpha 0xa94f000bUL     /* I LONG: ignored */
#define MUIV_NBitmap_Type_File 0
#define MUIV_NBitmap_Type_DTObject 1
#define MUIV_NBitmap_Type_CLUT8 2
#define MUIV_NBitmap_Type_RGB24 3
#define MUIV_NBitmap_Type_ARGB32 4
#endif
#define MUIC_UP_NBitmap "UP-NBitmap.mcc"

/* NList family drop-ins (public ids of NListview_mcc.h, NFloattext_mcc.h, NBalance_mcc.h, github.com/amiga-mui/nlist).
 * UP-NListview: a Group around a UP-NList (MUIA_NListview_NList, or one made from the NListview's own tags). NList methods, NList
 * attributes and MUIM_Notify on NList attributes sent to it go to the list. Vert/Horiz_ScrollBar are accepted and ignored (the list
 * keeps its one vertical scroller); VSB_Width and HSB_Height read 0.
 * UP-NFloattext: UP-Floattext under the NFloattext.mcc name; Text/SkipChars/TabSize/Justify are the Floattext twins, Align
 * ALIGN_JUSTIFY (0x0400) justifies (centre/right draw left), GetEntry gives the pos'th wrapped line.
 * UP-NBalance: UP-Balance under the NBalance.mcc name; MUIA_NBalance_Pointer is accepted and reads Off. */
#ifndef MUIA_NListview_NList
#define MUIA_NListview_NList 0x9d510020UL           /* I.G Object*: the list; a UP-NList is made when none is given */
#define MUIA_NListview_Vert_ScrollBar 0x9d510021UL  /* ISG LONG MUIV_NListview_VSB_*: ignored */
#define MUIA_NListview_Horiz_ScrollBar 0x9d510022UL /* ISG LONG MUIV_NListview_HSB_*: ignored */
#define MUIA_NListview_VSB_Width 0x9d510023UL       /* ..G LONG: 0 */
#define MUIA_NListview_HSB_Height 0x9d510024UL      /* ..G LONG: 0 */
#define MUIV_NListview_VSB_Default 5
#define MUIV_NListview_HSB_Default 5
#endif
#ifndef MUIA_NFloattext_Text
#define MUIA_NFloattext_Text 0x9d5100a1UL      /* ISG STRPTR: as MUIA_Floattext_Text */
#define MUIA_NFloattext_SkipChars 0x9d5100a2UL /* ISG char*: as MUIA_Floattext_SkipChars */
#define MUIA_NFloattext_TabSize 0x9d5100a3UL   /* ISG ULONG: as MUIA_Floattext_TabSize */
#define MUIA_NFloattext_Justify 0x9d5100a4UL   /* ISG BOOL: as MUIA_Floattext_Justify */
#define MUIA_NFloattext_Align 0x9d5100a5UL     /* ISG LONG: ALIGN_JUSTIFY justifies, the rest left */
#define MUIM_NFloattext_GetEntry 0x9d5100afUL
struct MUIP_NFloattext_GetEntry {
    ULONG MethodID;
    LONG pos;
    APTR* entry;
};
#endif
#ifndef MUIA_NBalance_Pointer
#define MUIA_NBalance_Pointer 0xa95f0000UL /* IS. LONG MUIV_NBalance_Pointer_*: ignored, reads Off */
#define MUIV_NBalance_Pointer_Off 0
#define MUIV_NBalance_Pointer_Standard 1
#endif
#define MUIC_UP_NListview "UP-NListview.mcc"
#define MUIC_UP_NFloattext "UP-NFloattext.mcc"
#define MUIC_UP_NBalance "UP-NBalance.mcc"

/* UP-Menu (MUIC_Menustrip-like, one menu): a UP-Button caption that opens a dark popup list of items under it. Several UP-Menu objects side by
 * side in a horizontal group make a menu strip. One popup window, created at the first open and reused (as UP-Poplist). */
#define UPA_Menu_Title UP_TAG(UP_CLS_MENU, 0x01)  /* I STRPTR: caption of the menu button; must outlive the object */
#define UPA_Menu_Items UP_TAG(UP_CLS_MENU, 0x02)  /* I char**: NULL terminated item texts, "-" is a separator row; must outlive the object */
#define UPA_Menu_Chosen UP_TAG(UP_CLS_MENU, 0x03) /* ISG LONG: index of the item last chosen, -1 before any (notifies on every pick, also the same item again) */
#define UPA_Menu_Open UP_TAG(UP_CLS_MENU, 0x04)   /* ISG BOOL: the popup is open; set TRUE opens, FALSE closes, UPV_Menu_Open_Keys opens it active */
#define UPV_Menu_Open_Keys 2                      /* UPA_Menu_Open value: open with the popup active, for the cursor keys (UP-Menustrip keyboard) */
/* MUIC_Menuitem / MUIC_Menu attributes: a richer item array instead of UPA_Menu_Items, at most UP_MENU_MAXITEMS items (item i = bit i of
 * the masks below). Checked items show "*" left of the title, shortcuts show right of it. Menuitem_Trigger is UPA_Menu_Chosen. */
#define UPA_Menu_Entries UP_TAG(UP_CLS_MENU, 0x05)  /* I UP_MenuItem*: array ended by a NULL title; wins over UPA_Menu_Items; must outlive the object */
#define UPA_Menu_Enabled UP_TAG(UP_CLS_MENU, 0x06)  /* ISG BOOL: the whole menu can open (MUIA_Menu_Enabled; same as MUIA_Disabled inverted), default TRUE */
#define UPA_Menu_Checked UP_TAG(UP_CLS_MENU, 0x07)  /* ISG ULONG: bit i = item i checked (MUIA_Menuitem_Checked); a pick updates it per Checkit/Toggle/Exclude (notifies) */
#define UPA_Menu_Disabled UP_TAG(UP_CLS_MENU, 0x08) /* ISG ULONG: bit i = item i cannot be picked (MUIA_Menuitem_Enabled inverted) */
#define UP_MENU_MAXITEMS 32
#define UPV_MenuItem_Checkit 0x01       /* the item has a check state (MUIA_Menuitem_Checkit) */
#define UPV_MenuItem_Toggle 0x02        /* a pick of a checked item unchecks it (MUIA_Menuitem_Toggle) */
#define UPV_MenuItem_Checked 0x04       /* checked at creation */
#define UPV_MenuItem_Disabled 0x08      /* disabled at creation */
#define UPV_MenuItem_CommandString 0x10 /* the shortcut is shown as written and is no key (MUIA_Menuitem_CommandString) */
typedef struct UP_MenuItem {
    const char* title;    /* "-" is a separator; NULL ends the array */
    const char* shortcut; /* NULL none; one character = Amiga + that key picks the item while the window is active (shown "Amiga+X") */
    ULONG flags;          /* UPV_MenuItem_* */
    ULONG exclude;        /* bit j = item j is unchecked when this one gets checked (MUIA_Menuitem_Exclude) */
} UP_MenuItem;
#define UPM_Menu_Click UP_TAG(UP_CLS_MENU, 0x10)  /* method: the title button was pressed. Internal */
#define UPM_Menu_Closed UP_TAG(UP_CLS_MENU, 0x11) /* method: the popup window closed. Internal */
#define UPM_Menu_Deactivated UP_TAG(UP_CLS_MENU, 0x12) /* method: the popup window lost activation. Internal */
#define UPM_Menu_Track UP_TAG(UP_CLS_MENU, 0x13) /* method (struct IntuiMessage* of another window): a mouse move hovers the item under the pointer, a button event picks it. Internal (UP-Menustrip drag) */
#define UPM_Menu_PushClose UP_TAG(UP_CLS_MENU, 0x14) /* method: queue the close of the popup window (a pick or Esc in it). Internal */
#define UPA_Menu_Step UP_TAG(UP_CLS_MENU, 0x09)   /* ..G LONG: -1 Left, +1 Right pressed in the open popup (notifies every time); UP-Menustrip moves to the next menu */
#define UPM_Menu_Cancel UP_TAG(UP_CLS_MENU, 0x15) /* method: Esc in the open popup: records the cancel (UPA_Menu_Cancelled) and queues the popup close. Internal */
#define UPM_Menu_Bar UP_TAG(UP_CLS_MENU, 0x16) /* method (LONG height): the menu sits in the UP-Menustrip screen bar: a slim flat title of that height, lit while open, the popup below the bar; also clears UPA_Menu_Cancelled. Only while the menu is not set up. Internal */
#define UPA_Menu_Cancelled UP_TAG(UP_CLS_MENU, 0x0A) /* ..GN BOOL: Esc closed the popup since its last open (notifies TRUE every time); UP-Menustrip reads it and closes the bar */
/* MUIM_Family_AddHead / AddTail / Insert / Remove on a UPA_Menu_Entries menu act on its items (MUIC_Menu with MUIC_Menuitem children):
 * the argument is a UP_MenuItem* (copied; its strings must outlive the object), Insert's predecessor too (NULL = head); an item is found by
 * its title pointer. Checked and Disabled bits move with the items; exclude masks are positions and do not. */

/* UP-TextArea: the TextEditor.mcc replacement (multi-line editor on the te_core document): styles, pens, flow, separators, undo/redo, search, macros, bookmarks, keybindings, ARexx commands, import/export hooks, spell commands, and every MUIA/MUIM TextEditor id below. Own UP-Scroller bar on the right unless MUIA_TextEditor_Slider names one. Click or the cycle chain focuses it. */
#define UPA_TextArea_Text UP_TAG(UP_CLS_TEXTAREA, 0x01)        /* ISG STRPTR: the text, copied in on set; get returns the object's own NUL terminated buffer (valid until the next edit). Notifies on every change: notify with MUIV_EveryTime, the pointer stays the same */
#define UPA_TextArea_MaxLen UP_TAG(UP_CLS_TEXTAREA, 0x02)      /* IG LONG: capacity in bytes, default 0 = no limit (the buffer grows); longer text is cut */
#define UPA_TextArea_Placeholder UP_TAG(UP_CLS_TEXTAREA, 0x03) /* I STRPTR hint while empty and not active; must outlive the object */
#define UPA_TextArea_Error UP_TAG(UP_CLS_TEXTAREA, 0x04) /* SG BOOL: outline in the ERROR colour (a validation error names this field); a user edit clears it */
/* UP-Textarea and MUIA_Font: a MUIA_Font given at OM_NEW (an open struct TextFont *, e.g. topaz 8 for NFO art) draws the text in that bitmap font instead of the TTF. */
#define UPA_TextArea_LookupCmd UP_TAG(UP_CLS_TEXTAREA, 0x05) /* ISG STRPTR: TypeAndSpell runs it per word: TextEditor template (first %s = word) or "<cmd> <word>"; rc != 0 or ENV:Found "0" = unknown, DisplayBeep. Copied */
#define UPA_TextArea_SuggestCmd UP_TAG(UP_CLS_TEXTAREA, 0x06) /* ISG STRPTR: SuggestWord runs it: template (first %s = word, cmd writes T:Matches) or "<cmd> <word> >T:Matches"; each press puts the next T:Matches line in place of the word. Copied */
#define UPM_TextArea_Redraw UP_TAG(UP_CLS_TEXTAREA, 0x10)      /* method: the window's active object changed, repaint. Internal */
/* TextEditor.mcc ids (TextEditor_mcc.h of github.com/amiga-mui/texteditor, verbatim): UP-TextArea answers every attribute and method
 * below (te_core.c holds the text maths). ImportHook / ExportHook take a built-in or a struct Hook * (line-node messages, te_core.h).
 * Copy and Paste carry styles and colours in FTXT STYL/COLS chunks as TextEditor.mcc does; HorizontalSlider adds a NoWrap scroll bar. */
#ifndef MUIA_TextEditor_Contents
#define TextEditor_Dummy   (0xad000000UL)

#define MUIA_TextEditor_Contents              (TextEditor_Dummy + 0x02)
#define MUIA_TextEditor_CursorX               (TextEditor_Dummy + 0x04)
#define MUIA_TextEditor_CursorY               (TextEditor_Dummy + 0x05)
#define MUIA_TextEditor_DoubleClickHook       (TextEditor_Dummy + 0x06)
#define MUIA_TextEditor_TypeAndSpell          (TextEditor_Dummy + 0x07)
#define MUIA_TextEditor_ExportHook            (TextEditor_Dummy + 0x08)
#define MUIA_TextEditor_ExportWrap            (TextEditor_Dummy + 0x09)
#define MUIA_TextEditor_FixedFont             (TextEditor_Dummy + 0x0a)
#define MUIA_TextEditor_Flow                  (TextEditor_Dummy + 0x0b)
#define MUIA_TextEditor_HasChanged            (TextEditor_Dummy + 0x0c)
#define MUIA_TextEditor_Prop_DeltaFactor      (TextEditor_Dummy + 0x0d)
#define MUIA_TextEditor_ImportHook            (TextEditor_Dummy + 0x0e)
#define MUIA_TextEditor_InsertMode            (TextEditor_Dummy + 0x0f)
#define MUIA_TextEditor_ImportWrap            (TextEditor_Dummy + 0x10)
#define MUIA_TextEditor_KeyBindings           (TextEditor_Dummy + 0x11)
#define MUIA_TextEditor_UndoAvailable         (TextEditor_Dummy + 0x12)
#define MUIA_TextEditor_RedoAvailable         (TextEditor_Dummy + 0x13)
#define MUIA_TextEditor_AreaMarked            (TextEditor_Dummy + 0x14)
#define MUIA_TextEditor_Prop_Entries          (TextEditor_Dummy + 0x15)
#define MUIA_TextEditor_Prop_Visible          (TextEditor_Dummy + 0x16)
#define MUIA_TextEditor_Quiet                 (TextEditor_Dummy + 0x17)
#define MUIA_TextEditor_NumLock               (TextEditor_Dummy + 0x18)
#define MUIA_TextEditor_ReadOnly              (TextEditor_Dummy + 0x19)
#define MUIA_TextEditor_Slider                (TextEditor_Dummy + 0x1a)
#define MUIA_TextEditor_InVirtualGroup        (TextEditor_Dummy + 0x1b)
#define MUIA_TextEditor_StyleBold             (TextEditor_Dummy + 0x1c)
#define MUIA_TextEditor_StyleItalic           (TextEditor_Dummy + 0x1d)
#define MUIA_TextEditor_StyleUnderline        (TextEditor_Dummy + 0x1e)
#define MUIA_TextEditor_Prop_First            (TextEditor_Dummy + 0x20)
#define MUIA_TextEditor_WrapBorder            (TextEditor_Dummy + 0x21)
#define MUIA_TextEditor_Separator             (TextEditor_Dummy + 0x2c)
#define MUIA_TextEditor_Pen                   (TextEditor_Dummy + 0x2e)
#define MUIA_TextEditor_ColorMap              (TextEditor_Dummy + 0x2f)
#define MUIA_TextEditor_MultiColorQuoting     (TextEditor_Dummy + 0x31)
#define MUIA_TextEditor_Rows                  (TextEditor_Dummy + 0x32)
#define MUIA_TextEditor_Columns               (TextEditor_Dummy + 0x33)
#define MUIA_TextEditor_AutoClip              (TextEditor_Dummy + 0x34)
#define MUIA_TextEditor_CursorPosition        (TextEditor_Dummy + 0x35)
#define MUIA_TextEditor_KeyUpFocus            (TextEditor_Dummy + 0x36)
#define MUIA_TextEditor_UndoLevels            (TextEditor_Dummy + 0x38)
#define MUIA_TextEditor_WrapMode              (TextEditor_Dummy + 0x39)
#define MUIA_TextEditor_ActiveObjectOnClick   (TextEditor_Dummy + 0x3a)
#define MUIA_TextEditor_PasteStyles           (TextEditor_Dummy + 0x3b)
#define MUIA_TextEditor_PasteColors           (TextEditor_Dummy + 0x3c)
#define MUIA_TextEditor_ConvertTabs           (TextEditor_Dummy + 0x3d)
#define MUIA_TextEditor_WrapWords             (TextEditor_Dummy + 0x3e)
#define MUIA_TextEditor_TabSize               (TextEditor_Dummy + 0x3f)
#define MUIA_TextEditor_Keywords              (TextEditor_Dummy + 0x40)
#define MUIA_TextEditor_MatchedKeyword        (TextEditor_Dummy + 0x41)
#define MUIA_TextEditor_CursorIndex           (TextEditor_Dummy + 0x42)
#define MUIA_TextEditor_RGBMode               (TextEditor_Dummy + 0x45)
#define MUIA_TextEditor_HorizontalSlider      (TextEditor_Dummy + 0x46)
#define MUIA_TextEditor_GlobalFlow            (TextEditor_Dummy + 0x4a)
#define MUIA_TextEditor_ContentsChanged       (TextEditor_Dummy + 0x4b)
#define MUIA_TextEditor_MetaDataChanged       (TextEditor_Dummy + 0x4c)
#define MUIA_TextEditor_InactiveContents      (TextEditor_Dummy + 0x4d)
#define MUIA_TextEditor_FreeHoriz             (TextEditor_Dummy + 0x4f)
#define MUIA_TextEditor_FreeVert              (TextEditor_Dummy + 0x50)

#define MUIM_TextEditor_HandleError           (TextEditor_Dummy + 0x1f)
#define MUIM_TextEditor_AddKeyBindings        (TextEditor_Dummy + 0x22)
#define MUIM_TextEditor_ARexxCmd              (TextEditor_Dummy + 0x23)
#define MUIM_TextEditor_ClearText             (TextEditor_Dummy + 0x24)
#define MUIM_TextEditor_ExportText            (TextEditor_Dummy + 0x25)
#define MUIM_TextEditor_InsertText            (TextEditor_Dummy + 0x26)
#define MUIM_TextEditor_MacroBegin            (TextEditor_Dummy + 0x27)
#define MUIM_TextEditor_MacroEnd              (TextEditor_Dummy + 0x28)
#define MUIM_TextEditor_MacroExecute          (TextEditor_Dummy + 0x29)
#define MUIM_TextEditor_Replace               (TextEditor_Dummy + 0x2a)
#define MUIM_TextEditor_Search                (TextEditor_Dummy + 0x2b)
#define MUIM_TextEditor_MarkText              (TextEditor_Dummy + 0x2c)
#define MUIM_TextEditor_QueryKeyAction        (TextEditor_Dummy + 0x2d)
#define MUIM_TextEditor_SetBlock              (TextEditor_Dummy + 0x2e)
#define MUIM_TextEditor_BlockInfo             (TextEditor_Dummy + 0x30)
#define MUIM_TextEditor_ExportBlock           (TextEditor_Dummy + 0x37)
#define MUIM_TextEditor_CursorXYToIndex       (TextEditor_Dummy + 0x43)
#define MUIM_TextEditor_IndexToCursorXY       (TextEditor_Dummy + 0x44)
#define MUIM_TextEditor_Redraw                (TextEditor_Dummy + 0x45)
#define MUIM_TextEditor_TestPos               (TextEditor_Dummy + 0x4e)

struct MUIP_TextEditor_ARexxCmd          { ULONG MethodID; STRPTR command; };
struct MUIP_TextEditor_BlockInfo         { ULONG MethodID; LONG *startx; LONG *starty; LONG *stopx; LONG *stopy; };
struct MUIP_TextEditor_ClearText         { ULONG MethodID; };
struct MUIP_TextEditor_ExportBlock       { ULONG MethodID; ULONG flags; LONG startx; LONG starty; LONG stopx; LONG stopy; };
struct MUIP_TextEditor_ExportText        { ULONG MethodID; };
struct MUIP_TextEditor_HandleError       { ULONG MethodID; ULONG errorcode; }; /* See below for error codes */
struct MUIP_TextEditor_InsertText        { ULONG MethodID; STRPTR text; LONG pos; }; /* See below for positions */
struct MUIP_TextEditor_Replace           { ULONG MethodID; STRPTR NewString; ULONG Flags; };
struct MUIP_TextEditor_Search            { ULONG MethodID; STRPTR SearchString; ULONG Flags; };
struct MUIP_TextEditor_MarkText          { ULONG MethodID; LONG start_crsr_x; LONG start_crsr_y; LONG stop_crsr_x; LONG stop_crsr_y; };
struct MUIP_TextEditor_QueryKeyAction    { ULONG MethodID; ULONG keyAction; };
struct MUIP_TextEditor_SetBlock          { ULONG MethodID; LONG startx; LONG starty; LONG stopx; LONG stopy; ULONG operation; ULONG value; };
struct MUIP_TextEditor_CursorXYToIndex   { ULONG MethodID; LONG x; LONG y; LONG *index; };
struct MUIP_TextEditor_IndexToCursorXY   { ULONG MethodID; LONG index; LONG *x; LONG *y; };
struct MUIP_TextEditor_Redraw            { ULONG MethodID; LONG flags; };
struct MUIP_TextEditor_TestPos           { ULONG MethodID; LONG mx; LONG my; LONG *index; LONG *cursorx; LONG *cursory; };

#define MUIV_TextEditor_ExportHook_Plain       0x00000000UL
#define MUIV_TextEditor_ExportHook_EMail       0x00000001UL
#define MUIV_TextEditor_ExportHook_NoStyle     0x00000002UL

#define MUIV_TextEditor_Flow_Left              0x00000000UL
#define MUIV_TextEditor_Flow_Center            0x00000001UL
#define MUIV_TextEditor_Flow_Right             0x00000002UL
#define MUIV_TextEditor_Flow_Justified         0x00000003UL

#define MUIV_TextEditor_ImportHook_Plain       0x00000000UL
#define MUIV_TextEditor_ImportHook_EMail       0x00000002UL
#define MUIV_TextEditor_ImportHook_MIME        0x00000003UL
#define MUIV_TextEditor_ImportHook_MIMEQuoted  0x00000004UL

#define MUIV_TextEditor_InsertText_Cursor      0x00000000UL
#define MUIV_TextEditor_InsertText_Top         0x00000001UL
#define MUIV_TextEditor_InsertText_Bottom      0x00000002UL

/* Values for MUIA_TextEditor_WrapMode */
#define MUIV_TextEditor_WrapMode_NoWrap        0x00000000UL
#define MUIV_TextEditor_WrapMode_SoftWrap      0x00000001UL
#define MUIV_TextEditor_WrapMode_HardWrap      0x00000002UL

/* Values for MUIA_TextEditor_TabSize */
#define MUIV_TextEditor_TabSize_Default        0

/* Values for MUIM_TextEditor_MarkText */
#define MUIV_TextEditor_MarkText_All           (-1)
#define MUIV_TextEditor_MarkText_None          (-1)

/* Values for MUIM_TextEditor_SetBlock */
#define MUIV_TextEditor_SetBlock_Min           (-1)
#define MUIV_TextEditor_SetBlock_Max           (-2)

/* Flags for MUIM_TextEditor_Search */
#define MUIF_TextEditor_Search_FromTop         (1 << 0)
#define MUIF_TextEditor_Search_Next            (1 << 1)
#define MUIF_TextEditor_Search_CaseSensitive   (1 << 2)
#define MUIF_TextEditor_Search_DOSPattern      (1 << 3)
#define MUIF_TextEditor_Search_Backwards       (1 << 4)

/* Flags for MUIM_TextEditor_ExportBlock */
#define MUIF_TextEditor_ExportBlock_FullLines  (1 << 0)
#define MUIF_TextEditor_ExportBlock_TakeBlock  (1 << 1)

/* Flags for MUIM_TextEditor_SetBlock */
#define MUIF_TextEditor_SetBlock_Color           (1 << 0)
#define MUIF_TextEditor_SetBlock_StyleBold       (1 << 1)
#define MUIF_TextEditor_SetBlock_StyleItalic     (1 << 2)
#define MUIF_TextEditor_SetBlock_StyleUnderline  (1 << 3)
#define MUIF_TextEditor_SetBlock_Flow            (1 << 4)

/* Error codes given as argument to MUIM_TextEditor_HandleError */
#define Error_ClipboardIsEmpty         0x01
#define Error_ClipboardIsNotFTXT       0x02
#define Error_MacroBufferIsFull        0x03
#define Error_MemoryAllocationFailed   0x04
#define Error_NoAreaMarked             0x05
#define Error_NoMacroDefined           0x06
#define Error_NothingToRedo            0x07
#define Error_NothingToUndo            0x08
#define Error_NotEnoughUndoMem         0x09 /* This will cause all the stored undos to be freed */
#define Error_StringNotFound           0x0a
#define Error_NoBookmarkInstalled      0x0b
#define Error_BookmarkHasBeenLost      0x0c

struct ClickMessage
{
  STRPTR  LineContents;  /* This field is ReadOnly!!! */
  ULONG   ClickPosition;
  ULONG   Qualifier;     /* V15.26+, a possible qualifier that was pressed during the double click */
};

/* Definitions for Separator type */
#define LNSB_Top             0 /* Mutual exclude: */
#define LNSB_Middle          1 /* Placement of    */
#define LNSB_Bottom          2 /*  the separator  */
#define LNSB_StrikeThru      3 /* Let separator go thru the textfont */
#define LNSB_Thick           4 /* Extra thick separator */

#define LNSF_None            0
#define LNSF_Top             (1<<LNSB_Top)
#define LNSF_Middle          (1<<LNSB_Middle)
#define LNSF_Bottom          (1<<LNSB_Bottom)
#define LNSF_StrikeThru      (1<<LNSB_StrikeThru)
#define LNSF_Thick           (1<<LNSB_Thick)

/* Keyaction definitions */
#define MUIV_TextEditor_KeyAction_Up              0x00
#define MUIV_TextEditor_KeyAction_Down            0x01
#define MUIV_TextEditor_KeyAction_Left            0x02
#define MUIV_TextEditor_KeyAction_Right           0x03
#define MUIV_TextEditor_KeyAction_PageUp          0x04
#define MUIV_TextEditor_KeyAction_PageDown        0x05
#define MUIV_TextEditor_KeyAction_StartOfLine     0x06
#define MUIV_TextEditor_KeyAction_EndOfLine       0x07
#define MUIV_TextEditor_KeyAction_Top             0x08
#define MUIV_TextEditor_KeyAction_Bottom          0x09
#define MUIV_TextEditor_KeyAction_PrevWord        0x0a
#define MUIV_TextEditor_KeyAction_NextWord        0x0b
#define MUIV_TextEditor_KeyAction_PrevLine        0x0c
#define MUIV_TextEditor_KeyAction_NextLine        0x0d
#define MUIV_TextEditor_KeyAction_PrevSentence    0x0e
#define MUIV_TextEditor_KeyAction_NextSentence    0x0f
#define MUIV_TextEditor_KeyAction_SuggestWord     0x10
#define MUIV_TextEditor_KeyAction_Backspace       0x11
#define MUIV_TextEditor_KeyAction_Delete          0x12
#define MUIV_TextEditor_KeyAction_Return          0x13
#define MUIV_TextEditor_KeyAction_Tab             0x14
#define MUIV_TextEditor_KeyAction_Cut             0x15
#define MUIV_TextEditor_KeyAction_Copy            0x16
#define MUIV_TextEditor_KeyAction_Paste           0x17
#define MUIV_TextEditor_KeyAction_Undo            0x18
#define MUIV_TextEditor_KeyAction_Redo            0x19
#define MUIV_TextEditor_KeyAction_DelBOL          0x1a
#define MUIV_TextEditor_KeyAction_DelEOL          0x1b
#define MUIV_TextEditor_KeyAction_DelBOW          0x1c
#define MUIV_TextEditor_KeyAction_DelEOW          0x1d
#define MUIV_TextEditor_KeyAction_NextGadget      0x1e
#define MUIV_TextEditor_KeyAction_GotoBookmark1   0x1f
#define MUIV_TextEditor_KeyAction_GotoBookmark2   0x20
#define MUIV_TextEditor_KeyAction_GotoBookmark3   0x21
#define MUIV_TextEditor_KeyAction_SetBookmark1    0x22
#define MUIV_TextEditor_KeyAction_SetBookmark2    0x23
#define MUIV_TextEditor_KeyAction_SetBookmark3    0x24
#define MUIV_TextEditor_KeyAction_DelLine         0x25
#define MUIV_TextEditor_KeyAction_SelectAll       0x26
#define MUIV_TextEditor_KeyAction_SelectNone      0x27

/* result structure for MUIM_TextEditor_QueryKeyAction */
struct MUIP_TextEditor_Keybinding
{
  const UWORD code;       // the RAWKEY code      read only
  const ULONG qualifier;  // the Qualifier flags  read only
  const UWORD action;     // the keyaction        read only
};
#endif

/* UP-Rectangle: MUIC_Rectangle (spacer, divider bar, bar title). It takes the MUI tags MUIA_Rectangle_HBar, _VBar and _BarTitle (I, readable with get); no UPA_ tags of its own. */

/* UP-Floattext: MUIC_Floattext (read-only word-wrapped text, wheel and scroller scrolling). It takes the MUI tags MUIA_Floattext_Text (ISG, copied), _Justify (ISG), _SkipChars and _TabSize (IS, applied when the text is next set). */
#define UPA_Floattext_First UP_TAG(UP_CLS_FLOATTEXT, 0x01)    /* ISG LONG: top visible line, clamped to the text (notifies) */
#define UPA_Floattext_Scroller UP_TAG(UP_CLS_FLOATTEXT, 0x02) /* I Object*: the UP-Scroller kept in step (UP_NewFloattext sets it itself; a by-name builder passes it) */

/* UP-Dirlist, UP-Volumelist, UP-Scrmodelist (MUIC_Dirlist, MUIC_Volumelist, MUIC_Scrmodelist): a group around a UP-List and its scroller.
 * All three answer the MUI 3.8 list ids MUIA_List_Active (ISG, notifies), MUIA_List_Entries (G), MUIA_Listview_DoubleClick (G, notifies on
 * a double click or Return) and MUIM_List_GetEntry. An entry is a struct FileInfoBlock* (Dirlist), the "Name:" STRPTR of a volume or
 * assign (Volumelist), or a struct UP_Scrmode* (Scrmodelist). UP-Dirlist takes the MUI 3.8 MUIA_Dirlist_* ids and MUIM_Dirlist_ReRead;
 * a set of any of them reads the directory again, synchronously (Status goes Reading, then Valid). */
#define UPA_Scrmodelist_ModeID UP_TAG(UP_CLS_SCRMODELIST, 0x01) /* ISG ULONG: display ID of the active mode; set picks its row (INVALID_ID = none) */
typedef struct UP_Scrmode {
    ULONG id;
    char name[32];
} UP_Scrmode;

/* UP-Tabs */
#define UPA_Tabs_Active UP_TAG(UP_CLS_TABS, 0x01)   /* ISG LONG: index of the active tab (notifies) */
#define UPA_Tabs_Captions UP_TAG(UP_CLS_TABS, 0x02) /* I char**: NULL terminated, at most MUI_AATABS_MAX, must outlive the object */

/* UP-Scroller */
#define UPA_Scroller_First UP_TAG(UP_CLS_SCROLLER, 0x01)   /* ISG LONG: first visible entry (notifies) */
#define UPA_Scroller_Visible UP_TAG(UP_CLS_SCROLLER, 0x02) /* ISG LONG: entries that fit the owner */
#define UPA_Scroller_Entries UP_TAG(UP_CLS_SCROLLER, 0x03) /* ISG LONG: entries in the owner */

/* UP-List */
#define UPA_List_Count UP_TAG(UP_CLS_LIST, 0x01)  /* ISG LONG: rows (notifies) */
#define UPA_List_Active UP_TAG(UP_CLS_LIST, 0x02) /* ISG LONG: selected row, -1 none (notifies) */
#define UPA_List_First UP_TAG(UP_CLS_LIST, 0x03)  /* ISG LONG: first visible row (notifies) */
#define UPA_List_Picked UP_TAG(UP_CLS_LIST, 0x04) /* G LONG: row chosen by click or Return (notifies every time) */
#define UPA_List_Columns UP_TAG(UP_CLS_LIST, 0x05) /* IS struct UP_ListColumns*, copied: the shown columns, may change while live */
#define UPA_List_Playing UP_TAG(UP_CLS_LIST, 0x06) /* IS LONG: row whose first column is drawn in ACCENT, -1 none */
#define UPA_List_RowHook UP_TAG(UP_CLS_LIST, 0x07) /* I struct Hook*: single column text; msg struct UP_ListCell (col 0), returns const char* */
#define UPA_List_CellHook UP_TAG(UP_CLS_LIST, 0x08) /* I struct Hook*: multi column text; row -1 asks the column title; same msg */
#define UPA_List_MaxRows UP_TAG(UP_CLS_LIST, 0x09)  /* I LONG: default height in rows (absent or 0 = 8) */
#define UPA_List_Title UP_TAG(UP_CLS_LIST, 0x0A)    /* I BOOL: a title row above the rows (the cell hook is asked for row -1) */
#define UPA_List_DoublePick UP_TAG(UP_CLS_LIST, 0x0B) /* I BOOL: UPA_List_Picked only on a double click or Return */
#define UPA_List_NoSelect UP_TAG(UP_CLS_LIST, 0x0C) /* I BOOL: no hover, no selection, wheel only */
#define UPA_List_KeysUnfocused UP_TAG(UP_CLS_LIST, 0x0D) /* I BOOL: Up/Down/Return act while no object is active (popup list; MUI draws a white frame round an active object) */
#define UPA_List_Raised UP_TAG(UP_CLS_LIST, 0x0F)    /* I BOOL: resting rows use the Raised token, for a list in a Raised popup panel (I1349) */
#define UPA_List_Scroller UP_TAG(UP_CLS_LIST, 0x10)  /* I Object*: the UP-Scroller the list keeps in step (UP_NewList sets it itself; a by-name builder passes it) */
#define UPA_List_Cancelled UP_TAG(UP_CLS_LIST, 0x0E) /* S BOOL: set TRUE by Esc when UPA_List_KeysUnfocused is on (popup list; notify to close the popup) */
/* UPM_List_GetRow (I713): the read-back method for tools that drive the window from outside. The caller fills row and text/cap;
 * the method returns TRUE when the row exists and sets: text = the cell texts joined by two spaces (truncated to cap), x/y/w/h =
 * the row's box in window coordinates (all 0 when scrolled out of view or not shown), selected = 1 on the active row. */
#define UPM_List_GetRow UP_TAG(UP_CLS_LIST, 0x10)
/* MUI 3.8 MUIC_Listview counterparts (G1). 0x10 is taken twice already (UPA_List_Scroller, UPM_List_GetRow: ledger row 490); new numbers start at 0x11. */
#define UPA_List_MultiSelect UP_TAG(UP_CLS_LIST, 0x11)  /* IG LONG UPV_List_MultiSelect_* (MUIA_Listview_MultiSelect); Default acts as Shifted */
#define UPA_List_DoubleClick UP_TAG(UP_CLS_LIST, 0x12)  /* G BOOL: set TRUE on every double click or Return (MUIA_Listview_DoubleClick; notifies every time) */
#define UPA_List_ClickColumn UP_TAG(UP_CLS_LIST, 0x13)  /* G LONG: column of the last click; Return gives UPA_List_DefClickColumn */
#define UPA_List_DefClickColumn UP_TAG(UP_CLS_LIST, 0x14) /* ISG LONG: ClickColumn of a Return pick (default 0) */
#define UPA_List_DragType UP_TAG(UP_CLS_LIST, 0x15)     /* ISG LONG UPV_List_DragType_*: Immediate drags the pressed row (MUIM_DoDrag) */
#define UPA_List_Input UP_TAG(UP_CLS_LIST, 0x16)        /* ISG BOOL: rows can be hovered and selected (default TRUE); FALSE = UPA_List_NoSelect */
#define UPM_List_Select UP_TAG(UP_CLS_LIST, 0x17)       /* method UP_ListSelect (MUIM_List_Select): pos row or UPV_List_Select_Active/All; seltype Off/On/Toggle/Ask; *state (may be NULL) = the row's state, for All the selected count. Multi-select lists only (else state 0) */
#define UPM_List_NextSelected UP_TAG(UP_CLS_LIST, 0x18) /* method UP_ListNextSelected (MUIM_List_NextSelected): *pos from UPV_List_NextSelected_Start to the next selected row, -1 at the end; with none selected the active row once */
#define UPA_List_PlainColumns UP_TAG(UP_CLS_LIST, 0x1E) /* I BOOL: every column of a row draws in the normal text pen; default is the muted pen for columns after the first */
#define UPA_List_DropY UP_TAG(UP_CLS_LIST, 0x1D)        /* G LONG: window y of an own-row drop on a row-hook list with MUIA_List_DragSortable; notifies every drop (UP-Listtree DragDropSort) */
#define UPA_List_TitleClick UP_TAG(UP_CLS_LIST, 0x1C)   /* G LONG: column of the last title row click; notifies on every click (NList TitleClick) */
#define UPA_List_Disabled UP_TAG(UP_CLS_LIST, 0x19)     /* ISG ULONG: bit i = row i (0..31) drawn in TEXT_DISABLED, no hover, a click or Return picks nothing (UP-Menu passes UPA_Menu_Disabled) */
#define UPA_List_RowActs UP_TAG(UP_CLS_LIST, 0x1A)     /* IS const char* const*: NULL-terminated Lucide icon names (at most UP_LIST_ROW_ACTS), drawn as an action strip at the right end of the hover row (I1542); the array is NOT copied */
#define UPA_List_RowAct UP_TAG(UP_CLS_LIST, 0x1B)      /* G LONG: index of the row action icon clicked; the row is made active first (notifies every time) */
#define UP_LIST_ROW_ACTS 6
#define UPV_List_MultiSelect_None 0
#define UPV_List_MultiSelect_Default 1
#define UPV_List_MultiSelect_Shifted 2 /* Shift+click toggles a row, a plain click selects that row alone */
#define UPV_List_MultiSelect_Always 3  /* every click toggles a row */
#define UPV_List_DragType_None 0
#define UPV_List_DragType_Immediate 1
#define UPV_List_Select_Off 0
#define UPV_List_Select_On 1
#define UPV_List_Select_Toggle 2
#define UPV_List_Select_Ask 3
#define UPV_List_Select_Active (-1)
#define UPV_List_Select_All (-2)
#define UPV_List_NextSelected_Start (-1)
#define UPV_List_NextSelected_End (-1)
#define UP_LIST_COLS 5
typedef struct UP_ListColumns { /* weight > 0 shares the free width by weight, weight 0 is as wide as sample[k] (NULL = empty) */
    int n;
    int weight[UP_LIST_COLS];
    const char* sample[UP_LIST_COLS];
} UP_ListColumns;
typedef struct UP_ListCell { /* the message of both list hooks; the hook's h_Data is the owner's context */
    LONG row, col;
} UP_ListCell;
typedef struct UP_ListGetRow {
    ULONG MethodID; /* UPM_List_GetRow */
    LONG row;
    char* text;
    LONG cap;
    LONG x, y, w, h;
    LONG selected;
} UP_ListGetRow;
typedef struct UP_ListSelect { /* same layout as struct MUIP_List_Select */
    ULONG MethodID; /* UPM_List_Select */
    LONG pos, seltype;
    LONG* state;
} UP_ListSelect;
typedef struct UP_ListNextSelected { /* same layout as struct MUIP_List_NextSelected */
    ULONG MethodID; /* UPM_List_NextSelected */
    LONG* pos;
} UP_ListNextSelected;

/* UP-Button */
#define UPA_Button_Caption UP_TAG(UP_CLS_BUTTON, 0x01)     /* ISG STRPTR shown text; a set relayouts the parent (a fit button grows) and updates the tooltip; copied, up to 47 bytes */
#define UPA_Button_Widest UP_TAG(UP_CLS_BUTTON, 0x02)      /* I STRPTR longest caption (sets the minimum width); absent = fit the caption */
#define UPA_Button_Icon UP_TAG(UP_CLS_BUTTON, 0x03)        /* I STRPTR Lucide icon name of the baked set ("play", "skip-forward"); NULL, absent or unknown = none */
#define UPA_Button_AltIcon UP_TAG(UP_CLS_BUTTON, 0x04)     /* I STRPTR icon name swapped in by mui_aabtn_set_alt; NULL, absent or unknown = none */
#define UPA_Button_IconOnly UP_TAG(UP_CLS_BUTTON, 0x05)    /* I BOOL no caption drawn */
#define UPA_Button_Role UP_TAG(UP_CLS_BUTTON, 0x06)        /* I UPV_Button_Role_* */
#define UPA_Button_FixedWidth UP_TAG(UP_CLS_BUTTON, 0x07)  /* I LONG exact width in px, 0 = from the contents */
#define UPA_Button_FixedHeight UP_TAG(UP_CLS_BUTTON, 0x08) /* I LONG exact height in px, 0 = from the contents */
#define UPA_Button_Align UP_TAG(UP_CLS_BUTTON, 0x09)       /* I UPV_Button_Align_* */
#define UPA_Button_IconData UP_TAG(UP_CLS_BUTTON, 0x0A)    /* I struct UP_IconData*: caller icon for a glyph not in the set; used when UPA_Button_Icon names none. The struct and its mask are NOT copied: they must stay valid until the object is disposed */
#define UPA_Button_Alt UP_TAG(UP_CLS_BUTTON, 0x0C)         /* IS BOOL: show UPA_Button_AltIcon instead of UPA_Button_Icon (play/pause); redraws and relayouts when live */
#define UPA_Button_On UP_TAG(UP_CLS_BUTTON, 0x0B)          /* IS BOOL: lit state (a tab strip lights its active tab); redraws when live */
#define UPA_Button_Flat UP_TAG(UP_CLS_BUTTON, 0x0D)        /* I BOOL: no face in the normal state (the parent shows through); hover and press show it. A square fixed size draws a circle */
typedef struct UP_IconData { /* an alpha mask, w x h bytes row by row (0 clear .. 255 full); drawn like a baked icon, scaled to the icon box */
    const unsigned char* alpha;
    LONG w, h;
} UP_IconData;
enum { UPV_Button_Role_Normal, UPV_Button_Role_Accent, UPV_Button_Role_Ghost, UPV_Button_Role_Toggle, UPV_Button_Role_Tab };
enum { UPV_Button_Align_Left, UPV_Button_Align_Centre, UPV_Button_Align_Right };

/* UP-Field */
#define UPM_Field_Redraw UP_TAG(UP_CLS_FIELD, 0x01)     /* method: the window's active object changed, repaint the outline */
#define UPA_Field_Tokens UP_TAG(UP_CLS_FIELD, 0x02)     /* I const uint32_t*: theme token array */
#define UPA_Field_String UP_TAG(UP_CLS_FIELD, 0x03)     /* G Object*: the field itself (it answers MUIA_String_Contents, _Acknowledge, _Accept, _MaxLen); kept for older callers */
#define UPA_Field_Placeholder UP_TAG(UP_CLS_FIELD, 0x04) /* I STRPTR hint while empty and not active; must outlive the field */
#define UPA_Field_MaxWidth UP_TAG(UP_CLS_FIELD, 0x05)   /* I LONG cap of the field's MaxWidth in px, 0 = unbounded */
#define UPA_Field_EscClose UP_TAG(UP_CLS_FIELD, 0x06)   /* I S BOOL: Esc in the active field sets MUIA_Window_CloseRequest on its window (I1360). FALSE does not keep the window open: Esc is the Window Close key of MUI by default, and MUI acts on it before the field */
#define UPA_Field_Error UP_TAG(UP_CLS_FIELD, 0x07)     /* SG BOOL: outline in the ERROR colour (a validation error names this field); a user edit clears it */
#define UPM_Field_Edited UP_TAG(UP_CLS_FIELD, 0x08)    /* method: clears UPA_Field_Error and repaints (an edit does the same itself). Internal */
#define UPA_Field_Key UP_TAG(UP_CLS_FIELD, 0x09)        /* G LONG: raw code of the last Up (0x4C), Down (0x4D), Esc (0x45) or Tab (0x42) pressed in the active field; notifies on every press; Up, Down and Shift+Tab then reach the window, Tab cycles to the next object */
/* Gap B5: the BetterString.mcc options UP-Field answers (ids checked against BetterString_mcc.h of github.com/amiga-mui/betterstring). Columns (I: default width in characters), NoInput (ISG: read only, the caret still moves),
 * SelectSize (SG: selection length from the caret, negative to the left), Insert (text, MUIV_BetterString_Insert_* position) and
 * ClearSelected, StayActive (ISG: Return never advances, a click outside gives the activation back), KeyUpFocus and KeyDownFocus
 * (ISG Object*: Up or Down activates it), InactiveContents (ISG STRPTR, not copied: muted text while empty and inactive),
 * NoShortcuts (ISG: the Amiga-key clipboard and select-all keys go to the window) and SelectOnActive (ISG: activation selects all).
 * Also NoNotify (ISG: edits and sets stay silent; the last change is announced when it goes back to FALSE), FileNameStart
 * (buffer, pos: start of the path part, MUIR_BetterString_FileNameStart_Volume while still in a volume name; override it
 * for other path syntaxes) and DoAction (all 17 MUIV_BetterString_DoAction_* actions, TRUE when one did something), with
 * the BetterString Amiga-key shortcuts: z Undo, Z Redo, q Revert, g/G toggle case of character/word, i/d increase/decrease
 * the number, # hex to decimal, $ decimal to hex, Tab/Shift+Tab next/previous file name completion. Undo keeps one step. */
#ifndef MUIA_BetterString_SelectSize
#define MUIA_BetterString_SelectSize 0xad001001UL
#define MUIM_BetterString_Insert 0xad001002UL
#define MUIM_BetterString_ClearSelected 0xad001004UL
#define MUIA_BetterString_Columns 0xad001005UL
#define MUIA_BetterString_NoInput 0xad001007UL
#endif
#ifndef MUIA_BetterString_StayActive
#define MUIA_BetterString_StayActive 0xad001003UL
#define MUIA_BetterString_KeyUpFocus 0xad001008UL
#define MUIA_BetterString_KeyDownFocus 0xad001009UL
#define MUIA_BetterString_InactiveContents 0xad00100aUL
#define MUIA_BetterString_NoShortcuts 0xad00100cUL
#define MUIA_BetterString_SelectOnActive 0xad00100dUL
#endif
#ifndef MUIA_BetterString_NoNotify
#define MUIA_BetterString_NoNotify 0xad00100eUL
#define MUIM_BetterString_FileNameStart 0xad001006UL
#define MUIM_BetterString_DoAction 0xad00100bUL
#define MUIR_BetterString_FileNameStart_Volume (-1)
#define MUIV_BetterString_DoAction_Cut 1
#define MUIV_BetterString_DoAction_Copy 2
#define MUIV_BetterString_DoAction_Paste 3
#define MUIV_BetterString_DoAction_SelectAll 4
#define MUIV_BetterString_DoAction_SelectNone 5
#define MUIV_BetterString_DoAction_Undo 6
#define MUIV_BetterString_DoAction_Redo 7
#define MUIV_BetterString_DoAction_Revert 8
#define MUIV_BetterString_DoAction_ToggleCase 9
#define MUIV_BetterString_DoAction_ToggleCaseWord 10
#define MUIV_BetterString_DoAction_IncreaseNum 11
#define MUIV_BetterString_DoAction_DecreaseNum 12
#define MUIV_BetterString_DoAction_HexToDec 13
#define MUIV_BetterString_DoAction_DecToHex 14
#define MUIV_BetterString_DoAction_NextFileComp 15
#define MUIV_BetterString_DoAction_PrevFileComp 16
#define MUIV_BetterString_DoAction_Delete 17
#endif
#ifndef MUIV_BetterString_Insert_StartOfString
#define MUIV_BetterString_Insert_StartOfString 0x00000000UL
#define MUIV_BetterString_Insert_EndOfString 0xfffffffeUL
#define MUIV_BetterString_Insert_BufferPos 0xffffffffUL
#endif
/* the string length limit is MUIA_String_MaxLen */

/* UP-Panel */
#define UPA_Panel_Tokens UP_TAG(UP_CLS_PANEL, 0x01)      /* I const uint32_t*: theme token array */
#define UPA_Panel_Role UP_TAG(UP_CLS_PANEL, 0x02)        /* I UPV_Panel_Role_* */
#define UPA_Panel_FixedWidth UP_TAG(UP_CLS_PANEL, 0x03)  /* I LONG > 0: fixed width and height, no inner padding */
#define UPA_Panel_FixedHeight UP_TAG(UP_CLS_PANEL, 0x04) /* I LONG > 0 with FixedWidth: the fixed height when it differs */
#define UPA_Panel_Self UP_TAG(UP_CLS_PANEL, 0x05)        /* G Object*: the panel itself. A MUI Group passes an unknown OM_GET on to its \
                                                            children, so a Role answer counts only when Self names the asked object */
#define UPA_Panel_Popup UP_TAG(UP_CLS_PANEL, 0x06)       /* I BOOL: root of a borderless popup window: square corners, no card padding (I1349) */
#define UPA_Panel_FlatTopLeft UP_TAG(UP_CLS_PANEL, 0x07) /* I BOOL: square top left corner, so the card sits flush against the first tab */
#define UPA_Panel_SizeGrip UP_TAG(UP_CLS_PANEL, 0x08)    /* I BOOL: on the root of a borderless window: a size grip in the bottom right corner that resizes the window */
#define UPA_Panel_Button UP_TAG(UP_CLS_PANEL, 0x09)      /* I BOOL: a button with children: UP-Button's padding and corners, an edge line that is the accent colour while MUIA_Selected */
enum { UPV_Panel_Role_Panel, UPV_Panel_Role_Surface, UPV_Panel_Role_Raised, UPV_Panel_Role_Popup, UPV_Panel_Role_Count }; /* Popup: lighter than Raised, so a dropdown stands out from the card */
/* I1371: MUIA_UserData value of a plain MUI Group inside a panel that keeps the spacing it was created with (a tool row of buttons). */
#define UPV_Panel_KeepSpacing 0x55505331UL

/* Shared: tooltip (private to the package) */
#define UPM_Theme_Face UP_TAG(UP_CLS_SHARED, 0x34) /* method: the theme changed, renew the MUIA_Background the class set. Internal, sent to an open object, its window and its application */
#define UPM_Shared_Fire UP_TAG(UP_CLS_SHARED, 0x31) /* private method the timer node sends to the owner */
#define UPA_Shared_Side UP_TAG(UP_CLS_SHARED, 0x32) /* I/S: preferred side, MUI_AA_TIP_* */
/* UPA_Shared_Origin
 *   G  struct Library*  The base of the UP-<Name>.mcc library the object's class was loaded from. Every class answers it; the
 *                       answer is non-NULL for an object made by name from MUI:Libs/mui and NULL (not answered, storage left 0)
 *                       in the static Selecta build. Proof that a program uses the shipped library and not linked-in class code
 *                       (gate item 1, section 10). Not settable, not notified. */
#define UPA_Shared_Origin UP_TAG(UP_CLS_SHARED, 0x33)

/* ---- Class names (U1): the by-name MUI_NewObject() / MUI_NewObjectA() spelling of each class library in MUI:Libs/mui. ---- */
#define MUIC_UP_Button "UP-Button.mcc"
#define MUIC_UP_Text "UP-Text.mcc"
#define MUIC_UP_Slider "UP-Slider.mcc"
#define MUIC_UP_Progress "UP-Progress.mcc"
#define MUIC_UP_Cycle "UP-Cycle.mcc"
#define MUIC_UP_Tabs "UP-Tabs.mcc"
#define MUIC_UP_Scroller "UP-Scroller.mcc"
#define MUIC_UP_List "UP-List.mcc"
#define MUIC_UP_Field "UP-Field.mcc"
#define MUIC_UP_Panel "UP-Panel.mcc"
#define MUIC_UP_Balance "UP-Balance.mcc"
#define MUIC_UP_Rectangle "UP-Rectangle.mcc"
#define MUIC_UP_Floattext "UP-Floattext.mcc"
#define MUIC_UP_Knob "UP-Knob.mcc"
#define MUIC_UP_Levelmeter "UP-Levelmeter.mcc"
#define MUIC_UP_Checkmark "UP-Checkmark.mcc"
#define MUIC_UP_Colorfield "UP-Colorfield.mcc"
#define MUIC_UP_Dirlist "UP-Dirlist.mcc"
#define MUIC_UP_Image "UP-Image.mcc"
#define MUIC_UP_Menu "UP-Menu.mcc"
#define MUIC_UP_Numericbutton "UP-Numericbutton.mcc"
#define MUIC_UP_Palette "UP-Palette.mcc"
#define MUIC_UP_Popasl "UP-Popasl.mcc"
#define MUIC_UP_Poplist "UP-Poplist.mcc"
#define MUIC_UP_Popobject "UP-Popobject.mcc"
#define MUIC_UP_Popscreen "UP-Popscreen.mcc"
#define MUIC_UP_Popstring "UP-Popstring.mcc"
#define MUIC_UP_Radio "UP-Radio.mcc"
#define MUIC_UP_Scale "UP-Scale.mcc"
#define MUIC_UP_Scrmodelist "UP-Scrmodelist.mcc"
#define MUIC_UP_Scrollgroup "UP-Scrollgroup.mcc"
#define MUIC_UP_Textarea "UP-Textarea.mcc"
#define MUIC_UP_Virtgroup "UP-Virtgroup.mcc"
#define MUIC_UP_Volumelist "UP-Volumelist.mcc"

/* ---- Constructors: the tag list is the whole interface. Defaults a caller does not give (no frame, cycle chain) are the class's. ----
 * A client gets inlines over MUI_NewObjectA: the class library loads from MUI:Libs/mui, no class code is linked in. The class build
 * itself (UP_MCC_LIBRARY, or UP_MCC_STATIC_CTORS for the static archive) keeps the real constructors. */
#if defined(__amigaos__) || defined(AMIGA)
#if defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS)
Object* UP_NewButton(const struct TagItem* tags);
Object* UP_NewText(const struct TagItem* tags);
Object* UP_NewSlider(const struct TagItem* tags);
Object* UP_NewProgress(const struct TagItem* tags);
Object* UP_NewCycle(const struct TagItem* tags);
Object* UP_NewTabs(const struct TagItem* tags);
Object* UP_NewScroller(const struct TagItem* tags);
Object* UP_NewField(const struct TagItem* tags);
Object* UP_NewPopstring(const struct TagItem* tags);
Object* UP_NewPoplist(const struct TagItem* tags);
Object* UP_NewPopobject(const struct TagItem* tags);
Object* UP_NewPopasl(const struct TagItem* tags);
Object* UP_NewPopscreen(const struct TagItem* tags);
Object* UP_NewNumericbutton(const struct TagItem* tags);
Object* UP_NewScale(const struct TagItem* tags);
Object* UP_NewColorfield(const struct TagItem* tags);
Object* UP_NewPalette(const struct TagItem* tags);
Object* UP_NewImage(const struct TagItem* tags);
Object* UP_NewBitmap(const struct TagItem* tags);
Object* UP_NewBodychunk(const struct TagItem* tags);
Object* UP_NewDtpic(const struct TagItem* tags);
Object* UP_NewPixmap(const struct TagItem* tags);
Object* UP_NewRawimage(const struct TagItem* tags);
Object* UP_NewNBitmap(const struct TagItem* tags);
Object* UP_NewMenu(const struct TagItem* tags);
Object* UP_NewTextArea(const struct TagItem* tags);
Object* UP_NewPanel(const struct TagItem* tags);
Object* UP_NewBalance(const struct TagItem* tags);
Object* UP_NewCheckmark(const struct TagItem* tags);
Object* UP_NewRadio(const struct TagItem* tags);
Object* UP_NewVirtgroup(const struct TagItem* tags);   /* MUIA_Group_Child / MUIA_Group_Horiz describe the contents */
Object* UP_NewScrollgroup(const struct TagItem* tags); /* MUIA_Group_Child / MUIA_Group_Horiz describe the contents */
Object* UP_NewKnob(const struct TagItem* tags);       /* MUIC_Knob: Numeric subclass, drag or cursor keys */
Object* UP_NewLevelmeter(const struct TagItem* tags); /* MUIC_Levelmeter: Numeric subclass, MUIA_Levelmeter_Label */
Object* UP_NewList(const struct TagItem* tags, Object** list_out); /* returns the list+scroller group; *list_out the list */
Object* UP_NewRectangle(const struct TagItem* tags);
Object* UP_NewFloattext(const struct TagItem* tags, Object** ft_out); /* returns the text+scroller group; *ft_out the text */
Object* UP_NewDirlist(const struct TagItem* tags);
Object* UP_NewVolumelist(const struct TagItem* tags);
Object* UP_NewScrmodelist(const struct TagItem* tags);
#else
#include <libraries/mui.h>
#include <proto/muimaster.h>
#include <clib/alib_protos.h> /* DoMethod for UP_NewList, declared before any other header can imply it */
#define UP_CLIENT_CTOR(fn, cls) static inline Object* fn(const struct TagItem* tags) { return MUI_NewObjectA((char*)(cls), (struct TagItem*)tags); }
UP_CLIENT_CTOR(UP_NewButton, MUIC_UP_Button)
UP_CLIENT_CTOR(UP_NewText, MUIC_UP_Text)
UP_CLIENT_CTOR(UP_NewSlider, MUIC_UP_Slider)
UP_CLIENT_CTOR(UP_NewProgress, MUIC_UP_Progress)
UP_CLIENT_CTOR(UP_NewCycle, MUIC_UP_Cycle)
UP_CLIENT_CTOR(UP_NewTabs, MUIC_UP_Tabs)
UP_CLIENT_CTOR(UP_NewScroller, MUIC_UP_Scroller)
UP_CLIENT_CTOR(UP_NewField, MUIC_UP_Field)
UP_CLIENT_CTOR(UP_NewPanel, MUIC_UP_Panel)
UP_CLIENT_CTOR(UP_NewBalance, MUIC_UP_Balance)
UP_CLIENT_CTOR(UP_NewRectangle, MUIC_UP_Rectangle)
UP_CLIENT_CTOR(UP_NewKnob, MUIC_UP_Knob)
UP_CLIENT_CTOR(UP_NewLevelmeter, MUIC_UP_Levelmeter)
#undef UP_CLIENT_CTOR
/* The list is a UP-List and a UP-Scroller in a horizontal group; the scroller follows the list through UPA_List_First. Returns the group; *list_out the list. */
static inline Object* UP_NewList(const struct TagItem* tags, Object** list_out) {
    struct TagItem sc[] = {{MUIA_Frame, (UP_Data)MUIV_Frame_None}, {TAG_DONE, 0}};
    Object* scroller = MUI_NewObjectA((char*)MUIC_UP_Scroller, sc);
    struct TagItem lt[] = {{UPA_List_Scroller, UP_D(scroller)}, {TAG_MORE, UP_D(tags)}};
    Object* list = MUI_NewObjectA((char*)MUIC_UP_List, lt);
    Object* group = MUI_NewObject((char*)MUIC_Group, MUIA_Group_Horiz, TRUE, MUIA_Group_Spacing, 0, MUIA_Group_HorizSpacing, 0, Child, (ULONG)list, Child,
                                  (ULONG)scroller, TAG_DONE);
    if (list == NULL || scroller == NULL || group == NULL) {
        if (group != NULL) {
            MUI_DisposeObject(group);
        } else {
            if (list != NULL) MUI_DisposeObject(list);
            if (scroller != NULL) MUI_DisposeObject(scroller);
        }
        return NULL;
    }
    DoMethod(scroller, MUIM_Notify, UPA_Scroller_First, MUIV_EveryTime, list, 3, MUIM_Set, UPA_List_First, MUIV_TriggerValue);
    if (list_out != NULL) *list_out = list;
    return group;
}
#endif
#endif

/* ---- MUI gap D: UP-Pendisplay (MUIC_Pendisplay), UP-Poppen (MUIC_Poppen), UP-Penadjust (MUIC_Penadjust and MUIC_Coloradjust). ----
 * They answer the MUI 3.8 attributes and methods of the classes they replace (MUIA_Pendisplay_*, MUIM_Pendisplay_*, MUIA_Penadjust_PSIMode,
 * MUIA_Coloradjust_*), so the tag values are those of <libraries/mui.h>; only the extras below are UP tags. UP-Poppen is a UP-Pendisplay
 * that opens a UP-Penadjust in a popup on a click. UP-Penadjust also answers MUIA_Pendisplay_Spec (ISG, notifies). */
#define UP_CLS_PENDISPLAY 0x1F /* UP-Pendisplay */
#define UP_CLS_POPPEN 0x20     /* UP-Poppen */
#define UP_CLS_PENADJUST 0x21  /* UP-Penadjust (+ Coloradjust mode) */
#define UPM_Poppen_Click UP_TAG(UP_CLS_POPPEN, 0x10)       /* method: the swatch was pressed (toggle). Internal */
#define UPM_Poppen_Closed UP_TAG(UP_CLS_POPPEN, 0x11)      /* method: the popup window closed. Internal */
#define UPM_Poppen_Deactivated UP_TAG(UP_CLS_POPPEN, 0x12) /* method: the popup window lost activation. Internal */
#define UPA_Penadjust_Coloradjust UP_TAG(UP_CLS_PENADJUST, 0x01) /* I BOOL: RGB sliders only, no pen kind choice (MUIC_Coloradjust); default FALSE */
#define UPM_Penadjust_Changed UP_TAG(UP_CLS_PENADJUST, 0x10)     /* method: a child gadget changed. Internal */
#define MUIC_UP_Pendisplay "UP-Pendisplay.mcc"
#define MUIC_UP_Poppen "UP-Poppen.mcc"
#define MUIC_UP_Penadjust "UP-Penadjust.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewPendisplay(const struct TagItem* tags);
Object* UP_NewPoppen(const struct TagItem* tags);
Object* UP_NewPenadjust(const struct TagItem* tags);
#endif

/* ---- UP-Menustrip (MUIC_Menustrip and MUIA_Window_Menustrip): a themed window menu bar. ----
 * An invisible object the application puts anywhere in the window that gets the menus (MUI's Window class takes only its own Menustrip
 * class as MUIA_Window_Menustrip). Children are UP-Menu objects: MUIA_Family_Child in the creation tag list, MUIM_Family_AddHead /
 * AddTail / Insert / Remove later (ids of <libraries/mui.h>). The items stay the UP_MenuItem arrays of the menus (UPA_Menu_Entries).
 * The right mouse button over the window opens the bar, so does a tap of the Right Amiga key (then the cursor keys, Return and Esc);
 * Amiga+key shortcuts work while the window is active.
 * Class indices are one byte of the tag (UP_TAG): 0x00..0x27 and 0x3B..0x3E are taken, the rest up to 0xFF is free. */
#define UP_CLS_MENUSTRIP 0x27 /* UP-Menustrip */
#define UPA_Menustrip_Enabled UP_TAG(UP_CLS_MENUSTRIP, 0x01) /* ISG BOOL: the bar opens and the shortcuts work (MUIA_Menustrip_Enabled), default TRUE */
#define UPA_Menustrip_Trigger UP_TAG(UP_CLS_MENUSTRIP, 0x02) /* ..G ULONG: the last pick, (menu index << 8) | item index; notifies on every pick (MUIA_Menuitem_Trigger) */
#define UP_MENUSTRIP_MAXMENUS 16 /* AddHead and Insert keep their position up to this many menus */
#define UPM_Menustrip_Picked UP_TAG(UP_CLS_MENUSTRIP, 0x10) /* method: a menu chose an item (menu object, item index). Internal */
#define UPM_Menustrip_Check UP_TAG(UP_CLS_MENUSTRIP, 0x11)  /* method: the bar lost activation or a menu popup closed. Internal */
#define UPM_Menustrip_Step UP_TAG(UP_CLS_MENUSTRIP, 0x12)   /* method: Left/Right in a menu popup (menu object, -1 or +1). Internal */
#define MUIC_UP_Menustrip "UP-Menustrip.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewMenustrip(const struct TagItem* tags);
#endif

/* MUI gaps B2 + B4 (2026-11-30): UP-Scrollbutton (MUIC_Scrollbutton), UP-Coloradjust (MUIC_Coloradjust by name: UP-Penadjust with
 * UPA_Penadjust_Coloradjust), UP-Lamp (MUI5 Lamp.mcc, MUIA_Lamp_* ids), UP-Crawling (MUIC_Crawling: a Virtgroup that scrolls its
 * contents up one pixel per 100 ms and wraps). */
#define UP_CLS_SCROLLBUTTON 0x3B
#define UP_CLS_COLORADJUST 0x3C
#define UP_CLS_LAMP 0x3D
#define UP_CLS_CRAWLING 0x3E
#define UPA_Scrollbutton_Direction UP_TAG(UP_CLS_SCROLLBUTTON, 0x01) /* I.G ULONG: UPV_Scrollbutton_Up/Down/Left/Right, default Up */
#define UPA_Scrollbutton_Pressed UP_TAG(UP_CLS_SCROLLBUTTON, 0x02)   /* ..G ULONG: counts up on a press and on each repeat while held; notify on it */
#define UPV_Scrollbutton_Up 0
#define UPV_Scrollbutton_Down 1
#define UPV_Scrollbutton_Left 2
#define UPV_Scrollbutton_Right 3
#ifndef MUIA_Lamp_Type
#define MUIA_Lamp_Type 0x85b90001      /* ISG ULONG: MUIV_Lamp_Type_Tiny..Huge, 5..9 px at an 8 px font */
#define MUIA_Lamp_Color 0x85b90002     /* ISG: a MUIV_Lamp_Color_* preset, or ULONG* to three 32 bit guns */
#define MUIA_Lamp_ColorType 0x85b90003 /* ..G ULONG: MUIV_Lamp_ColorType_* */
#define MUIA_Lamp_Red 0x85b90004       /* ISG ULONG: 32 bit gun */
#define MUIA_Lamp_Green 0x85b90005
#define MUIA_Lamp_Blue 0x85b90006
#define MUIA_Lamp_PenSpec 0x85b90007   /* ISG STRPTR: a pen spec text; only the RGB kind sets the colour */
#define MUIM_Lamp_SetRGB 0x85b90008    /* (red, green, blue) as 32 bit guns */
#define MUIV_Lamp_Type_Tiny 0
#define MUIV_Lamp_Type_Small 1
#define MUIV_Lamp_Type_Medium 2
#define MUIV_Lamp_Type_Big 3
#define MUIV_Lamp_Type_Huge 4
#define MUIV_Lamp_ColorType_UserDefined 0
#define MUIV_Lamp_ColorType_Color 1
#define MUIV_Lamp_ColorType_PenSpec 2
#define MUIV_Lamp_Color_Off 0
#define MUIV_Lamp_Color_Ok 1
#define MUIV_Lamp_Color_Warning 2
#define MUIV_Lamp_Color_Error 3
#define MUIV_Lamp_Color_FatalError 4
#define MUIV_Lamp_Color_Processing 5
#define MUIV_Lamp_Color_Searching 6
#define MUIV_Lamp_Color_ConnectingUp 7
#define MUIV_Lamp_Color_ConnectingDown 8
#define MUIV_Lamp_Color_LoadingData 9
#define MUIV_Lamp_Color_SendingData 10
#define MUIV_Lamp_Color_SavingData 11
#endif
#define MUIC_UP_Scrollbutton "UP-Scrollbutton.mcc"
#define MUIC_UP_Coloradjust "UP-Coloradjust.mcc"
#define MUIC_UP_Lamp "UP-Lamp.mcc"
#define MUIC_UP_Crawling "UP-Crawling.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewScrollbutton(const struct TagItem* tags);
Object* UP_NewColoradjust(const struct TagItem* tags);
Object* UP_NewLamp(const struct TagItem* tags);
Object* UP_NewCrawling(const struct TagItem* tags);
#endif

/* ---- Gap B3: UP-Register (MUIC_Register) and UP-Title (MUIC_Title). Both take the MUI attribute ids, no UPA_ tag of their own. ----
 * UP-Register: a UP-Tabs strip over a UP-Panel that holds a page group. MUIA_Register_Titles (I, NULL-terminated char*[], at most
 * MUI_AATABS_MAX), MUIA_Register_Frame (I, BOOL: Panel role face, else Surface), MUIA_Group_ActivePage (ISG, notifies, MUIV_ values
 * accepted), MUIA_Group_Child / OM_ADDMEMBER: one page each, in title order. MUIA_Register_Columns is not supported.
 * UP-Title: a subclass of MUI's own Title.mui (OpenMUI, MUI 5) with themed tab chips; creation fails where Title.mui is missing (MUI 3.8).
 * All MUIA_Title_ attributes are Title.mui's. Class indices 0x31 and 0x33 (0x32 kept free for this batch). */
#define UP_CLS_REGISTER 0x31 /* UP-Register */
#define UP_CLS_TITLE 0x33    /* UP-Title */
#ifndef MUIC_Title
#define MUIC_Title "Title.mui"
#endif
#ifndef MUIA_Title_Clickable
#define MUIA_Title_Clickable 0x80425959UL /* I.. BOOL (Title.mui) */
#define MUIA_Title_Closable 0x80420402UL  /* I.. BOOL (Title.mui) */
#define MUIA_Title_Newable 0x80424145UL   /* I.. BOOL (Title.mui) */
#define MUIA_Title_Sortable 0x804211f1UL  /* I.. BOOL (Title.mui) */
#define MUIA_Title_Position 0x804273a3UL  /* I.. ULONG (Title.mui) */
#endif
#ifndef MUIM_Group_MoveMember
#define MUIM_Group_MoveMember 0x8042ff4eUL /* MUI 4+: (Object*, LONG position) */
#endif
#define MUIC_UP_Register "UP-Register.mcc"
#define MUIC_UP_Title "UP-Title.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewRegister(const struct TagItem* tags);
Object* UP_NewTitle(const struct TagItem* tags);
#endif

/* ---- Gap B6: UP-Window (MUIC_Window) and UP-Application (MUIC_Application), thin subclasses that only add theme defaults: the
 * window root object gets the theme window background (MUI_TH_WINDOW). Every MUIA_Window_ / MUIA_Application_ attribute is MUI's.
 * UPA_Window_Themed / UPA_Application_Themed (IS, BOOL, default TRUE) turn it off. Class indices 0x40 and 0x41. ---- */
#define UP_CLS_WINDOW 0x40
#define UP_CLS_APPLICATION 0x41
#define UPA_Window_Themed UP_TAG(UP_CLS_WINDOW, 0x01)           /* ISG BOOL */
#define UPA_Application_Themed UP_TAG(UP_CLS_APPLICATION, 0x01) /* ISG BOOL */
#define MUIC_UP_Window "UP-Window.mcc"
#define MUIC_UP_Application "UP-Application.mcc"

/* ---- Gap B5 first slice: UP-Flexgroup (0x42, MUIC_Group, flow layout), UP-Iconimage (0x43, a Workbench icon), UP-Qrcode (0x44,
 * byte mode, level L, versions 1..5) and UP-Graph (0x45, a bar chart). ---- */
#define UP_CLS_FLEXGROUP 0x42
#define UP_CLS_ICONIMAGE 0x43
#define UP_CLS_QRCODE 0x44
#define UP_CLS_GRAPH 0x45
#define UPA_Flexgroup_Spacing UP_TAG(UP_CLS_FLEXGROUP, 0x01)     /* ISG ULONG px between children and rows, default 4 */
#define UPM_Flexgroup_Relayout UP_TAG(UP_CLS_FLEXGROUP, 0x02) /* private: queued by a layout whose wrapped height changed */
#define UPA_Iconimage_File UP_TAG(UP_CLS_ICONIMAGE, 0x01)        /* IS. char*: icon path without ".info" (GetDiskObject) */
#define UPA_Iconimage_DiskObject UP_TAG(UP_CLS_ICONIMAGE, 0x02)  /* ISG struct DiskObject*: owned by the application */
#define UPA_Qrcode_Text UP_TAG(UP_CLS_QRCODE, 0x01)              /* ISG char*: copied, versions 1..40, at most 2953 bytes (level L) */
#define UPA_Qrcode_ECC UP_TAG(UP_CLS_QRCODE, 0x02)               /* ISG LONG: error correction 0 L, 1 M, 2 Q, 3 H (default L) */
#define UPA_Graph_Values UP_TAG(UP_CLS_GRAPH, 0x01)              /* ISG LONG*: Count values, owned by the application */
#define UPA_Graph_Count UP_TAG(UP_CLS_GRAPH, 0x02)               /* ISG ULONG */
#define UPA_Graph_Min UP_TAG(UP_CLS_GRAPH, 0x03)                 /* ISG LONG: scale bottom; Min and Max both 0 scale to the values */
#define UPA_Graph_Max UP_TAG(UP_CLS_GRAPH, 0x04)                 /* ISG LONG: scale top */
#define MUIC_UP_Flexgroup "UP-Flexgroup.mcc"
#define MUIC_UP_Iconimage "UP-Iconimage.mcc"
#define MUIC_UP_Qrcode "UP-Qrcode.mcc"
#define MUIC_UP_Graph "UP-Graph.mcc"

/* ---- Gap B5 rest: UP-Listtree (0x46) and UP-NList (0x47) answer the third-party Listtree.mcc / NList.mcc ids; UP-Thebar (0x48) answers
 * TheBar.mcc. Ids and message layouts were checked against: NList_mcc.h (github.com/amiga-mui/nlist master, (C) 2001-2021 NList Open
 * Source Team), TheBar_mcc.h (github.com/amiga-mui/thebar master, THEBAR_VERSION 21) and Listtree_mcc.h (AROS Zune, no version). They
 * are kept only when the system header has not defined them. Items marked "unverified" are not in those headers and follow the
 * Listtree autodoc from memory. ---- */
#define UP_CLS_LISTTREE 0x46
#define UP_CLS_NLIST 0x47
#define UP_CLS_THEBAR 0x48
#define MUIC_UP_Listtree "UP-Listtree.mcc"
#define MUIC_UP_NList "UP-NList.mcc"
#define MUIC_UP_NListtree "UP-NListtree.mcc"
#define MUIC_UP_Thebar "UP-Thebar.mcc"
#ifndef MUIA_Listtree_Active
#define MUIA_Listtree_Active 0x80020020 /* ISG struct MUIS_Listtree_TreeNode*: active node, NULL none (notifies) */
#define MUIA_Listtree_Quiet 0x8002000a  /* .S. BOOL: no redraw while TRUE */
#define MUIM_Listtree_GetEntry 0x8002002b
#define MUIM_Listtree_Remove 0x80020012
#define MUIM_Listtree_Insert 0x80020011
#define MUIM_Listtree_Open 0x8002001e
#define MUIM_Listtree_Close 0x8002001f
#define MUIM_Listtree_GetNr 0x8002000e
#define TNF_OPEN (1 << 0)
#define TNF_LIST (1 << 1)
#define MUIV_Listtree_Insert_ListNode_Root 0
#define MUIV_Listtree_Insert_ListNode_Active (-2)
#define MUIV_Listtree_Insert_PrevNode_Head 0
#define MUIV_Listtree_Insert_PrevNode_Tail (-1)
#define MUIV_Listtree_Insert_Flags_Active (1 << 13)
#define MUIV_Listtree_GetEntry_ListNode_Root 0
#define MUIV_Listtree_GetEntry_ListNode_Active (-2)
#define MUIV_Listtree_GetEntry_Position_Head 0
#define MUIV_Listtree_GetEntry_Position_Tail (-1)
#define MUIV_Listtree_GetEntry_Position_Active (-2)
#endif
#ifndef MUIM_Listtree_TestPos
#define MUIA_Listtree_DragDropSort 0x80020031 /* ISG BOOL: dragging a node onto another moves it above, below or into it */
#define MUIM_Listtree_TestPos 0x8002004b
#define MUIM_Listtree_SetDropMark 0x8002004c
#define MUIV_Listtree_SetDropMark_Entry_None (-1)
#define MUIV_Listtree_SetDropMark_Values_None 0
#define MUIV_Listtree_SetDropMark_Values_Above 1
#define MUIV_Listtree_SetDropMark_Values_Below 2
#define MUIV_Listtree_SetDropMark_Values_Onto 3
#define MUIV_Listtree_SetDropMark_Values_Sorted 4
#define MUIV_Listtree_TestPos_Result_Flags_None 0
#define MUIV_Listtree_TestPos_Result_Flags_Above 1
#define MUIV_Listtree_TestPos_Result_Flags_Below 2
#define MUIV_Listtree_TestPos_Result_Flags_Onto 3
#define MUIV_Listtree_TestPos_Result_Flags_Sorted 4
struct MUIP_Listtree_SetDropMark { ULONG MethodID; LONG Entry; ULONG Values; };
struct MUIP_Listtree_TestPos { ULONG MethodID; LONG X; LONG Y; APTR Result; };
struct MUIS_Listtree_TestPos_Result { APTR tpr_TreeNode; UWORD tpr_Flags; LONG tpr_ListEntry; UWORD tpr_ListFlags; };
#define MUIV_Listtree_GetEntry_Position_Next (-3)
#define MUIV_Listtree_GetEntry_Position_Previous (-4)
#define MUIV_Listtree_GetEntry_Position_Parent (-5)
#define MUIV_Listtree_Remove_TreeNode_Active (-2)
#define MUIV_Listtree_Remove_TreeNode_All (-3)
#define MUIV_Listtree_Open_TreeNode_Active (-2)
#define MUIV_Listtree_Open_TreeNode_All (-3)
#define MUIV_Listtree_Close_TreeNode_Active (-2)
#define MUIV_Listtree_Close_TreeNode_All (-3)
struct MUIS_Listtree_TreeNode {
    LONG tn_Private1, tn_Private2;
    STRPTR tn_Name;
    UWORD tn_Flags;
    APTR tn_User;
};
struct MUIP_Listtree_Insert {
    ULONG MethodID;
    STRPTR Name;
    APTR User, ListNode, PrevNode;
    ULONG Flags;
};
struct MUIP_Listtree_GetEntry {
    ULONG MethodID;
    APTR Node;
    LONG Position;
    ULONG Flags;
};
struct MUIP_Listtree_Remove { /* also the Open and Close message */
    ULONG MethodID;
    APTR ListNode, TreeNode;
    ULONG Flags;
};
struct MUIP_Listtree_GetNr {
    ULONG MethodID;
    APTR TreeNode;
    ULONG Flags;
};
#endif
#ifndef MUIA_Listtree_SortHook
#define MUIA_Listtree_DoubleClick 0x8002000d    /* ISGN LONG: MUIV_Listtree_DoubleClick_*; notifies the mode on a double click (id: AROS Listtree_mcc.h) */
#define MUIA_Listtree_SortHook 0x80020010       /* ISG struct Hook* (hook, node1, node2) or MUIV_Listtree_SortHook_* */
#define MUIA_Listtree_Format 0x80020014         /* I.. STRPTR: only the column count (commas + 1, at most 5) is used */
#define MUIA_Listtree_Title 0x80020015          /* I.. TRUE = ask the display hook with node NULL, else the STRPTR of column 0 */
#define MUIA_Listtree_ConstructHook 0x80020016  /* I.. struct Hook* (hook, pool NULL, user) returns the user data, or _String */
#define MUIA_Listtree_DestructHook 0x80020017   /* I.. struct Hook* (hook, pool NULL, user), or _String */
#define MUIA_Listtree_DisplayHook 0x80020018    /* I.. struct Hook* (hook, char** array (array[-1] = row), tree node or NULL) */
#define MUIM_Listtree_Rename 0x8002000c
#define MUIM_Listtree_Sort 0x80020029           /* as MUI SDK Listtree_mcc.h (m68k-amigaos/include/mui) */
#define MUIM_Listtree_FindName 0x8002003c
#define MUIV_Listtree_ConstructHook_String (-1) /* = MUIV_NListtree_*Hook_String (nlist NListtree_mcc.h) */
#define MUIV_Listtree_DestructHook_String (-1)  /* = MUIV_NListtree_*Hook_String (nlist NListtree_mcc.h) */
#define MUIV_Listtree_SortHook_Head 0           /* = MUIV_NListtree_CompareHook_* (nlist NListtree_mcc.h, Listtree-compatible) */
#define MUIV_Listtree_SortHook_Tail (-1)
#define MUIV_Listtree_SortHook_LeavesTop (-2)
#define MUIV_Listtree_SortHook_LeavesMixed (-3)
#define MUIV_Listtree_SortHook_LeavesBottom (-4)
#define MUIV_Listtree_DoubleClick_Off (-1)      /* = MUIV_NListtree_DoubleClick_* (nlist NListtree_mcc.h, Listtree-compatible) */
#define MUIV_Listtree_DoubleClick_All (-2)      /* notify on every node, a list opens or closes */
#define MUIV_Listtree_DoubleClick_Tree (-3)     /* notify on lists only */
#define MUIV_Listtree_DoubleClick_NoTrigger (-4) /* notify on every node, lists do not open or close */
#define MUIV_Listtree_DoubleClick_Default MUIV_Listtree_DoubleClick_All /* UP name for the start value */
#define MUIV_Listtree_FindName_ListNode_Root 0
#define MUIV_Listtree_FindName_ListNode_Active (-2)
#define MUIV_Listtree_FindName_Flags_Visible (1 << 14)
#define MUIV_Listtree_FindName_Flags_SameLevel (1 << 15)
#define MUIV_Listtree_Rename_TreeNode_Active (-2)
#define MUIV_Listtree_Rename_Flags_User (1 << 8)
#define MUIV_Listtree_Rename_Flags_NoRefresh (1 << 9)
#ifndef MUIV_Listtree_Insert_PrevNode_Sorted
#define MUIV_Listtree_Insert_PrevNode_Sorted (-4)
#endif
struct MUIP_Listtree_Rename {
    ULONG MethodID;
    APTR TreeNode;
    STRPTR NewName;
    ULONG Flags;
};
struct MUIP_Listtree_FindName {
    ULONG MethodID;
    APTR ListNode;
    STRPTR Name;
    ULONG Flags;
};
struct MUIP_Listtree_Sort { /* layout as MUIP_NListtree_Sort (nlist NListtree_mcc.h) */
    ULONG MethodID;
    APTR ListNode;
    ULONG Flags;
};
#endif
#ifndef MUIA_NList_Active
#define MUIA_NList_DoubleClick 0x9d510047  /* ..GN LONG: row of the last double click or Return (notifies every time) */
#define MUIA_NList_Input 0x9d510049        /* I.. BOOL: rows can be selected (default TRUE) */
#define MUIA_NList_MultiSelect 0x9d51004a  /* I.. LONG: same values as MUIA_Listview_MultiSelect */
#define MUIA_NList_TitleClick 0x9d51009B   /* ISGN LONG: column of the last title click */
#define MUIA_NList_DragSortable 0x9d510054 /* ISG BOOL: drag a row to move it */

/* NList SDK ids and messages UP-NList takes beyond the MUI List twins (values from NList_mcc.h, github.com/amiga-mui/nlist) */
#define MUIA_NList_ActiveObjectOnClick 0x9d5100C3UL
#define MUIA_NList_AdjustHeight 0x9d51004dUL
#define MUIA_NList_AdjustWidth 0x9d51004eUL
#define MUIA_NList_AutoClip 0x9d5100C0UL
#define MUIA_NList_AutoCopyToClip 0x9d51006AUL
#define MUIA_NList_AutoVisible 0x9d51004fUL
#define MUIA_NList_ButtonClick 0x9d5100F8UL
#define MUIA_NList_Columns 0x9d5100F6UL
#define MUIA_NList_CopyColumnToClipHook 0x9d510068UL
#define MUIA_NList_CopyEntryToClipHook 0x9d510064UL
#define MUIA_NList_CursorBackground 0x9d510041UL
#define MUIA_NList_CursorPen 0x9d51003cUL
#define MUIA_NList_DefaultObjectOnClick 0x9d510044UL
#define MUIA_NList_DisplayRecall 0x9d51006DUL
#define MUIA_NList_DragColOnly 0x9d51009AUL
#define MUIA_NList_DragSortInsert 0x9d5100F2UL
#define MUIA_NList_DragType 0x9d510048UL
#define MUIA_NList_DropType 0x9d51009CUL
#define MUIA_NList_EntryClick 0x9d510099UL
#define MUIA_NList_EntryValueDependent 0x9d51006FUL
#define MUIA_NList_Exports 0x9d5100F5UL
#define MUIA_NList_ForcePen 0x9d51009DUL
#define MUIA_NList_Horiz_DeltaFactor 0x9d510032UL
#define MUIA_NList_Horiz_Entries 0x9d510035UL
#define MUIA_NList_Horiz_First 0x9d510033UL
#define MUIA_NList_Horiz_Visible 0x9d510034UL
#define MUIA_NList_IgnoreSpecialChars 0x9d510070UL
#define MUIA_NList_Imports 0x9d5100F4UL
#define MUIA_NList_InactiveBackground 0x9d5100C2UL
#define MUIA_NList_InactivePen 0x9d5100C1UL
#define MUIA_NList_KeepActive 0x9d510065UL
#define MUIA_NList_KeyDownFocus 0x9d5100C5UL
#define MUIA_NList_KeyLeftFocus 0x9d5100C6UL
#define MUIA_NList_KeyRightFocus 0x9d5100C7UL
#define MUIA_NList_KeyUpFocus 0x9d5100C4UL
#define MUIA_NList_LineHeight 0x9d5100F7UL
#define MUIA_NList_ListAltBackground 0x9d5100C8UL
#define MUIA_NList_ListBackground 0x9d51003eUL
#define MUIA_NList_ListCompatibility 0x9d510069UL
#define MUIA_NList_ListPen 0x9d51003aUL
#define MUIA_NList_MinColSortable 0x9d5100F3UL
#define MUIA_NList_MinLineHeight 0x9d51005aUL
#define MUIA_NList_MultiClick 0x9d510043UL
#define MUIA_NList_MultiClickAlone 0x9d5100F0UL
#define MUIA_NList_MultiTestHook 0x9d51005bUL
#define MUIA_NList_PoolPuddleSize 0x9d51005dUL
#define MUIA_NList_PoolThreshSize 0x9d51005eUL
#define MUIA_NList_PrivateData 0x9d51006EUL
#define MUIA_NList_Prop_DeltaFactor 0x9d510031UL
#define MUIA_NList_SelectBackground 0x9d510040UL
#define MUIA_NList_SelectChange 0x9d51004bUL
#define MUIA_NList_SelectPen 0x9d51003bUL
#define MUIA_NList_ShowDropMarks 0x9d510060UL
#define MUIA_NList_SkipChars 0x9d51006CUL
#define MUIA_NList_SortType 0x9d5100FFUL
#define MUIA_NList_StackCheck 0x9d510097UL
#define MUIA_NList_TabSize 0x9d51006BUL
#define MUIA_NList_TitleBackground 0x9d51003fUL
#define MUIA_NList_TitleMark 0x9d5100F1UL
#define MUIA_NList_TitlePen 0x9d510039UL
#define MUIA_NList_TitleSeparator 0x9d51009FUL
#define MUIA_NList_TypeSelect 0x9d510030UL
#define MUIA_NList_UnselCurBackground 0x9d510042UL
#define MUIA_NList_UnselCurPen 0x9d51003dUL
#define MUIA_NList_VertDeltaFactor MUIA_NList_Prop_DeltaFactor
#define MUIA_NList_WordSelectChars 0x9d510098UL
#define MUIA_NList_ClickColumn 0x9d510045UL
#define MUIA_NList_DefClickColumn 0x9d510046UL
#define MUIA_NList_Prop_Entries 0x9d510038UL
#define MUIA_NList_Prop_First 0x9d510036UL
#define MUIA_NList_Prop_Visible 0x9d510037UL
#define MUIA_NList_MakeActive 0x9d510066UL
#define MUIA_NList_SourceString 0x9d510067UL
#define MUIA_NList_SourceInsert 0x9d51009EUL
#define MUIV_NList_DragType_None 0
#define MUIV_NList_EntryValue (MUIV_TriggerValue+0x100)
#define MUIV_NList_EntryPosValue (MUIV_TriggerValue+0x102)
#define MUIV_NList_GetEntryInfo_Line -2
#define MUI_NLPR_ABOVE (1<<0)
#define MUI_NLPR_BELOW (1<<1)
#define MUIV_NList_CopyToClip_Active -1
#define MUIV_NList_CopyToClip_Selected -2
#define MUIV_NList_CopyToClip_Entry -5
#define MUIV_NList_CopyToClip_String -7
#define MUIV_NList_DoMethod_Active -1
#define MUIV_NList_DoMethod_Selected -2
#define MUIV_NList_DoMethod_Entry -1
#define MUIV_NList_DoMethod_Self -2
#define MUIV_NList_DoMethod_App -3
#define MUIM_NList_InsertWrap 0x9d510082UL
#define MUIM_NList_TestPos 0x9d51007eUL
#define MUIM_NList_GetEntryInfo 0x9d510084UL
#define MUIM_NList_GetSelectInfo 0x9d510086UL
#define MUIM_NList_RedrawEntry 0x9d51008aUL
#define MUIM_NList_CopyToClip 0x9d51007fUL
#define MUIM_NList_CopyTo 0x9d510087UL
#define MUIM_NList_ColToColumn 0x9d51008fUL
#define MUIM_NList_ColumnToCol 0x9d510091UL
#define MUIM_NList_ColWidth 0x9d51008cUL
#define MUIM_NList_SetColumnCol 0x9d510094UL
#define MUIM_NList_DoMethod 0x9d51008bUL
#define MUIM_NList_Compare 0x9d5100A3UL
#define MUIM_NList_Construct 0x9d5100A1UL
#define MUIM_NList_Destruct 0x9d5100A2UL
#define MUIM_NList_Display 0x9d5100A4UL
#define MUIM_NList_CreateImage 0x9d510071UL
#define MUIM_NList_DeleteImage 0x9d510072UL
#define MUIM_NList_UseImage 0x9d510080UL
#define MUIM_NList_ContextMenuBuild 0x9d51008dUL
#define MUIM_NList_DropDraw 0x9d510089UL
#define MUIM_NList_DropEntryDrawErase 0x9d51008eUL
#define MUIM_NList_DropType 0x9d510088UL
#define MUIM_NList_GoActive 0x9d5100A5UL
#define MUIM_NList_GoInactive 0x9d5100A6UL
#define MUIM_NList_QueryBeginning 0x9d510085UL
#define MUIM_NList_SelectChange 0x9d5100A0UL
struct MUI_NList_TestPos_Result
{
 LONG entry; 
 WORD column; 
 UWORD flags; 
 WORD xoffset; 
 WORD yoffset; 
 WORD preparse; 
 WORD char_number; 
 WORD char_xoffset; 
};
struct MUIP_NList_TestPos { ULONG MethodID; LONG x; LONG y; struct MUI_NList_TestPos_Result *res; };
struct MUI_NList_GetEntryInfo
{
 LONG pos; 
 LONG line; 
 LONG entry_pos; 
 APTR entry; 
 LONG wrapcol; 
 LONG charpos; 
 LONG charlen; 
};
struct MUIP_NList_GetEntryInfo { ULONG MethodID; struct MUI_NList_GetEntryInfo *res; };
struct MUI_NList_GetSelectInfo
{
 LONG start; 
 LONG end; 
 LONG num; 
 LONG start_column; 
 LONG end_column; 
 LONG start_pos; 
 LONG end_pos; 
 LONG vstart; 
 LONG vend; 
 LONG vnum; 
};
struct MUIP_NList_GetSelectInfo { ULONG MethodID; struct MUI_NList_GetSelectInfo *res; };
struct MUIP_NList_RedrawEntry { ULONG MethodID; APTR entry; };
struct MUIP_NList_CopyToClip { ULONG MethodID; LONG pos; ULONG clipnum; APTR *entries; struct Hook *hook; };
struct MUIP_NList_CopyTo { ULONG MethodID; LONG pos; char *filename; APTR *result; APTR *entries; };
struct MUIP_NList_InsertWrap { ULONG MethodID; APTR *entries; LONG count; LONG pos; LONG wrapcol; LONG align; ULONG flags; };
struct MUIP_NList_DoMethod { ULONG MethodID; LONG pos; APTR DestObj; ULONG FollowParams; };
struct MUIP_NList_ColToColumn { ULONG MethodID; LONG col; };
struct MUIP_NList_ColumnToCol { ULONG MethodID; LONG column; };

#define MUIA_NList_DropMark 0x9d510055     /* ..G LONG: row a sortable drag would land on, -1 none */
#define MUIA_NList_Active 0x9d51004c       /* ISGN LONG: active row, MUIV_NList_Active_Off none */
#define MUIA_NList_ConstructHook 0x9d510051 /* I.. only MUIV_NList_ConstructHook_String (copy the strings) is supported */
#define MUIA_NList_DisplayHook 0x9d510053  /* I.. struct Hook*: object char** array (array[-1] = row), message the entry */
#define MUIA_NList_Entries 0x9d510056      /* ..G LONG */
#define MUIA_NList_First 0x9d510057        /* ..G LONG: first shown row */
#define MUIA_NList_Format 0x9d510058       /* I.. STRPTR: only the column count (commas + 1, at most 5) is used */
#define MUIA_NList_Quiet 0x9d51005f        /* .S. BOOL */
#define MUIA_NList_SourceArray 0x9d510061  /* I.. APTR*: NULL-terminated entries */
#define MUIA_NList_Title 0x9d510062        /* I.. TRUE = ask the display hook with entry NULL, else the STRPTR of column 0 */
#define MUIM_NList_Clear 0x9d510070
#define MUIM_NList_Exchange 0x9d510073 /* layout unverified: pos1, pos2 as MUIM_List_Exchange */
#define MUIM_NList_GetEntry 0x9d510074
#define MUIM_NList_Insert 0x9d510075
#define MUIM_NList_InsertSingle 0x9d510076
#define MUIM_NList_Jump 0x9d510077 /* layout unverified: pos */
#define MUIM_NList_NextSelected 0x9d510079 /* layout unverified: as MUIM_List_NextSelected */
#define MUIM_NList_Redraw 0x9d51007a
#define MUIM_NList_Remove 0x9d51007b
#define MUIM_NList_Select 0x9d51007c /* layout unverified: as MUIM_List_Select */
#define MUIV_NList_Insert_Top 0
#define MUIV_NList_Insert_Active (-1)
#define MUIV_NList_Insert_Sorted (-2)
#define MUIV_NList_Insert_Bottom (-3)
#define MUIV_NList_Remove_First 0
#define MUIV_NList_Remove_Active (-1)
#define MUIV_NList_Remove_Last (-2)
#define MUIV_NList_GetEntry_Active (-1)
#define MUIV_NList_Active_Off (-1)
#define MUIV_NList_ConstructHook_String (-1)
struct MUIP_NList_Insert {
    ULONG MethodID;
    APTR* entries;
    LONG count, pos;
    ULONG flags;
};
struct MUIP_NList_InsertSingle {
    ULONG MethodID;
    APTR entry;
    LONG pos;
};
struct MUIP_NList_Remove {
    ULONG MethodID;
    LONG pos;
};
struct MUIP_NList_GetEntry {
    ULONG MethodID;
    LONG pos;
    APTR* entry;
};
#endif
#ifndef MUIA_NList_DestructHook
/* NList ids UP-NList passes to its MUI List model (MUI List semantics; NList extras such as wrapping are ignored). */
#define MUIA_NList_DestructHook 0x9d510052 /* IS struct Hook*: as MUIA_List_DestructHook */
#define MUIA_NList_Pool 0x9d51005c /* IG APTR: as MUIA_List_Pool */
#define MUIA_NList_InsertPosition 0x9d510059 /* G LONG: index of the last insert */
#define MUIA_NList_Visible 0x9d510063 /* G LONG: visible rows, -1 while hidden */
#define MUIM_NList_Move 0x9d510078 /* as MUIM_List_Move */
#define MUIM_NList_ReplaceSingle 0x9d510081
#define MUIM_NList_InsertSingleWrap 0x9d510083 /* wrapcol and align are ignored */
#define MUIM_NList_GetPos 0x9d510096
#define MUIM_NList_SetActive 0x9d5100A7 /* MUIV_NList_SetActive_Jump_Center is ignored */
#define MUIV_NList_GetPos_Start (-1)
#define MUIV_NList_GetPos_End (-1)
#define MUIV_NList_SetActive_Entry (1 << 0)
#define MUIV_NList_SetActive_Jump_Center (1 << 1)
struct MUIP_NList_Move {
    ULONG MethodID;
    LONG from, to;
};
struct MUIP_NList_ReplaceSingle {
    ULONG MethodID;
    APTR entry;
    LONG pos, wrapcol, align;
};
struct MUIP_NList_InsertSingleWrap {
    ULONG MethodID;
    APTR entry;
    LONG pos, wrapcol, align;
};
struct MUIP_NList_GetPos {
    ULONG MethodID;
    APTR entry;
    LONG* pos;
};
struct MUIP_NList_SetActive {
    ULONG MethodID;
    LONG pos;
    ULONG flags;
};
#endif
#ifndef MUIA_NList_CompareHook
#define MUIA_NList_CompareHook 0x9d510050 /* ISG struct Hook* (hook, entry1, entry2): < 0 puts entry1 first; without it strings use Stricmp */
#define MUIM_NList_Sort 0x9d51007d
struct MUIP_NList_Sort {
    ULONG MethodID;
};
struct MUIP_NList_Exchange {
    ULONG MethodID;
    LONG pos1, pos2;
};
struct MUIP_NList_Jump {
    ULONG MethodID;
    LONG pos;
};
#endif
#ifndef MUIA_NListtree_Active
/* NListtree.mcc ids UP-NListtree answers (NListtree_mcc.h, OpenMUI/Zune nlist include/mui). Message layouts, TNF_* flags and MUIV
 * values are those of the Listtree ids above, which UP-NListtree runs them as. Hooks are called as NListtree does:
 * CallHookPkt(hook, object, message) with the message's HookID the attribute id. */
#define MUIA_NListtree_Active 0xfec81201UL        /* ISGN struct MUIS_Listtree_TreeNode*: active node, NULL none */
#define MUIA_NListtree_ActiveList 0xfec81202UL    /* ..G list node of the active node, 0 root */
#define MUIA_NListtree_ConstructHook 0xfec81204UL /* I.. struct Hook* or MUIV_NListtree_ConstructHook_String */
#define MUIA_NListtree_DestructHook 0xfec81205UL  /* I.. struct Hook* or MUIV_NListtree_DestructHook_String */
#define MUIA_NListtree_DisplayHook 0xfec81206UL   /* I.. struct Hook*: message struct MUIP_NListtree_DisplayMessage */
#define MUIA_NListtree_DoubleClick 0xfec81207UL   /* ISGN MUIV_NListtree_DoubleClick_*; notifies the node double clicked */
#define MUIA_NListtree_Format 0xfec8120bUL        /* I.. STRPTR: only the column count (commas + 1, at most 5) is used */
#define MUIA_NListtree_Quiet 0xfec8120dUL         /* .S. BOOL */
#define MUIA_NListtree_CompareHook 0xfec8120eUL   /* IS struct Hook* or MUIV_NListtree_CompareHook_* (= MUIV_Listtree_SortHook_*) */
#define MUIA_NListtree_Title 0xfec8120fUL         /* I.. BOOL: ask the display hook with TreeNode NULL */
#define MUIM_NListtree_Open 0xfec81101UL
#define MUIM_NListtree_Close 0xfec81102UL
#define MUIM_NListtree_Insert 0xfec81103UL
#define MUIM_NListtree_Remove 0xfec81104UL
#define MUIM_NListtree_Rename 0xfec81107UL
#define MUIM_NListtree_FindName 0xfec81108UL
#define MUIM_NListtree_GetEntry 0xfec81109UL
#define MUIM_NListtree_GetNr 0xfec8110aUL
#define MUIM_NListtree_Sort 0xfec8110bUL
#define MUIM_NListtree_Clear 0xfec8111bUL         /* ListNode and Flags are ignored: every node goes */
#define MUIV_NListtree_ConstructHook_String (-1)
#define MUIV_NListtree_DestructHook_String (-1)
#define MUIV_NListtree_ActiveList_Off 0
struct MUIP_NListtree_ConstructMessage {
    ULONG HookID;
    STRPTR Name;
    APTR UserData, MemPool;
    ULONG Flags;
};
struct MUIP_NListtree_DestructMessage {
    ULONG HookID;
    STRPTR Name;
    APTR UserData, MemPool;
    ULONG Flags;
};
struct MUIP_NListtree_CompareMessage {
    ULONG HookID;
    struct MUIS_Listtree_TreeNode *TreeNode1, *TreeNode2;
    LONG SortType;
};
struct MUIP_NListtree_DisplayMessage {
    ULONG HookID;
    struct MUIS_Listtree_TreeNode* TreeNode;
    LONG EntryPos;
    STRPTR *Array, *Preparse;
};
struct MUIP_NListtree_Clear {
    ULONG MethodID;
    APTR ListNode;
    ULONG Flags;
};
/* The rest of NListtree_mcc.h. Hooks named here are called with the message structs below, object = the NListtree object. */
#define MUIA_NListtree_CloseHook 0xfec81203UL        /* IS. struct Hook*: struct MUIP_NListtree_CloseMessage, after a node closes */
#define MUIA_NListtree_DragDropSort 0xfec81208UL     /* IS. BOOL: dragging a node onto another moves it (as MUIA_Listtree_DragDropSort) */
#define MUIA_NListtree_DupNodeName 0xfec81209UL      /* IS. BOOL: stored only, names are always copied */
#define MUIA_NListtree_EmptyNodes 0xfec8120aUL       /* IS. BOOL: stored only */
#define MUIA_NListtree_OpenHook 0xfec8120cUL         /* IS. struct Hook*: struct MUIP_NListtree_OpenMessage, after a node opens */
#define MUIA_NListtree_TreeColumn 0xfec81210UL       /* ISG ULONG: the column showing the tree indent and sign */
#define MUIA_NListtree_AutoVisible 0xfec81211UL      /* ISG MUIV_NListtree_AutoVisible_*: stored only */
#define MUIA_NListtree_FindNameHook 0xfec81212UL     /* IS. struct Hook* (0 on match) or MUIV_NListtree_FindNameHook_* */
#define MUIA_NListtree_MultiSelect 0xfec81213UL      /* I.. MUIV_NListtree_MultiSelect_*: selection is TNF_SELECTED */
#define MUIA_NListtree_MultiTestHook 0xfec81214UL    /* IS. struct Hook*: struct MUIP_NListtree_MultiTestMessage, TRUE allows */
#define MUIA_NListtree_CopyToClipHook 0xfec81217UL   /* IS. struct Hook* (returns STRPTR) or MUIV_NListtree_CopyToClipHook_Default */
#define MUIA_NListtree_DropType 0xfec81218UL         /* ..G MUIV_NListtree_DropType_*: always None */
#define MUIA_NListtree_DropTarget 0xfec81219UL       /* ..G always 0 */
#define MUIA_NListtree_DropTargetPos 0xfec8121aUL    /* ..G always 0 */
#define MUIA_NListtree_FindUserDataHook 0xfec8121bUL /* IS. struct Hook* (0 on match) or MUIV_NListtree_FindUserDataHook_* */
#define MUIA_NListtree_ShowTree 0xfec8121cUL         /* ISG BOOL or MUIV_NListtree_ShowTree_Toggle: indent and sign shown */
#define MUIA_NListtree_SelectChange 0xfec8121dUL     /* ISGN BOOL: set TRUE (notify) when MUIM_NListtree_Select changes a node */
#define MUIM_NListtree_Exchange 0xfec81105UL         /* nodes with subtrees swap; neither may hold the other */
#define MUIM_NListtree_Move 0xfec81106UL             /* KeepStructure rebuilds the parent path, by name, in NewListNode */
#define MUIM_NListtree_TestPos 0xfec8110cUL          /* Result: the row under X/Y (window coordinates) and Above/Below/Onto */
#define MUIM_NListtree_Redraw 0xfec8110dUL
#define MUIM_NListtree_NextSelected 0xfec81110UL
#define MUIM_NListtree_MultiTest 0xfec81111UL        /* calls MUIA_NListtree_MultiTestHook (TRUE without one) */
#define MUIM_NListtree_Select 0xfec81112UL           /* turning on asks MultiTestHook unless Flag_Force */
#define MUIM_NListtree_Copy 0xfec81113UL             /* the subtree, user data through the ConstructHook; KeepStructure as Move */
#define MUIM_NListtree_InsertStruct 0xfec81114UL     /* Flags (1<<11) AllowDuplicates for the leaf */
#define MUIM_NListtree_Active 0xfec81115UL           /* subclass notify method: returns 0 */
#define MUIM_NListtree_DoubleClick 0xfec81116UL      /* subclass notify method: returns 0 */
#define MUIM_NListtree_PrevSelected 0xfec81118UL
#define MUIM_NListtree_CopyToClip 0xfec81119UL       /* CopyToClipHook text, else node name; Unit is ignored: clipboard unit 0 */
#define MUIM_NListtree_FindUserData 0xfec8111aUL
#define MUIM_NListtree_DropType 0xfec8111eUL         /* *Type = None */
#define MUIM_NListtree_DropDraw 0xfec8111fUL         /* draws nothing */
#define MUIM_NListtree_Construct 0xfec81120UL
#define MUIM_NListtree_Destruct 0xfec81121UL
#define MUIM_NListtree_Display 0xfec81122UL
#define MUIM_NListtree_Compare 0xfec81123UL
#define MUIV_NListtree_Active_Off 0
#define MUIV_NListtree_Active_Parent (-2)
#define MUIV_NListtree_Active_First (-3)
#define MUIV_NListtree_Active_FirstVisible (-4)
#define MUIV_NListtree_Active_LastVisible (-5)
#define MUIV_NListtree_AutoVisible_Off 0
#define MUIV_NListtree_AutoVisible_Normal 1
#define MUIV_NListtree_AutoVisible_FirstOpen 2
#define MUIV_NListtree_AutoVisible_Expand 3
#define MUIV_NListtree_CopyToClipHook_Default 0
#define MUIV_NListtree_DropType_None 0
#define MUIV_NListtree_DropType_Above 1
#define MUIV_NListtree_DropType_Below 2
#define MUIV_NListtree_DropType_Onto 3
#define MUIV_NListtree_DropType_Sorted 4
#define MUIV_NListtree_FindNameHook_CaseSensitive 0
#define MUIV_NListtree_FindNameHook_CaseInsensitive (-1)
#define MUIV_NListtree_FindNameHook_Part (-2)
#define MUIV_NListtree_FindNameHook_PartCaseInsensitive (-3)
#define MUIV_NListtree_FindNameHook_PointerCompare (-4)
#define MUIV_NListtree_FindUserDataHook_CaseSensitive 0
#define MUIV_NListtree_FindUserDataHook_CaseInsensitive (-1)
#define MUIV_NListtree_FindUserDataHook_Part (-2)
#define MUIV_NListtree_FindUserDataHook_PartCaseInsensitive (-3)
#define MUIV_NListtree_FindUserDataHook_PointerCompare (-4)
#define MUIV_NListtree_MultiSelect_None 0
#define MUIV_NListtree_MultiSelect_Default 1
#define MUIV_NListtree_MultiSelect_Shifted 2
#define MUIV_NListtree_MultiSelect_Always 3
#define MUIV_NListtree_ShowTree_Toggle (-1)
#define MUIV_NListtree_Exchange_TreeNode1_Head 0
#define MUIV_NListtree_Exchange_TreeNode1_Tail (-1)
#define MUIV_NListtree_Exchange_TreeNode1_Active (-2)
#define MUIV_NListtree_Exchange_TreeNode2_Head 0
#define MUIV_NListtree_Exchange_TreeNode2_Tail (-1)
#define MUIV_NListtree_Exchange_TreeNode2_Active (-2)
#define MUIV_NListtree_Exchange_TreeNode2_Up (-5)
#define MUIV_NListtree_Exchange_TreeNode2_Down (-6)
#define MUIV_NListtree_FindName_Flag_SameLevel (1 << 15)
#define MUIV_NListtree_FindName_Flag_Visible (1 << 14)
#define MUIV_NListtree_FindName_Flag_Activate (1 << 13)
#define MUIV_NListtree_FindName_Flag_Selected (1 << 11)
#define MUIV_NListtree_FindName_Flag_StartNode (1 << 10)
#define MUIV_NListtree_FindName_Flag_Reverse (1 << 9)
#define MUIV_NListtree_FindUserData_Flag_SameLevel (1 << 15)
#define MUIV_NListtree_FindUserData_Flag_Visible (1 << 14)
#define MUIV_NListtree_FindUserData_Flag_Activate (1 << 13)
#define MUIV_NListtree_FindUserData_Flag_Selected (1 << 11)
#define MUIV_NListtree_FindUserData_Flag_StartNode (1 << 10)
#define MUIV_NListtree_FindUserData_Flag_Reverse (1 << 9)
#define MUIV_NListtree_Move_OldTreeNode_Head 0
#define MUIV_NListtree_Move_OldTreeNode_Tail (-1)
#define MUIV_NListtree_Move_OldTreeNode_Active (-2)
#define MUIV_NListtree_Move_NewTreeNode_Head 0
#define MUIV_NListtree_Move_NewTreeNode_Tail (-1)
#define MUIV_NListtree_Move_NewTreeNode_Sorted (-4)
#define MUIV_NListtree_Move_Flag_KeepStructure (1 << 13)
#define MUIV_NListtree_Copy_SourceTreeNode_Head 0
#define MUIV_NListtree_Copy_SourceTreeNode_Tail (-1)
#define MUIV_NListtree_Copy_SourceTreeNode_Active (-2)
#define MUIV_NListtree_Copy_DestTreeNode_Head 0
#define MUIV_NListtree_Copy_DestTreeNode_Tail (-1)
#define MUIV_NListtree_Copy_DestTreeNode_Sorted (-4)
#define MUIV_NListtree_Copy_Flag_KeepStructure (1 << 13)
#define MUIV_NListtree_TestPos_Result_None 0
#define MUIV_NListtree_TestPos_Result_Above 1
#define MUIV_NListtree_TestPos_Result_Below 2
#define MUIV_NListtree_TestPos_Result_Onto 3
#define MUIV_NListtree_TestPos_Result_Sorted 4
#define MUIV_NListtree_Redraw_Active (-1)
#define MUIV_NListtree_Redraw_All (-2)
#define MUIV_NListtree_Redraw_Flag_Nr (1 << 15)
#define MUIV_NListtree_Select_Active (-1)
#define MUIV_NListtree_Select_All (-2)
#define MUIV_NListtree_Select_Visible (-3)
#define MUIV_NListtree_Select_Off 0
#define MUIV_NListtree_Select_On 1
#define MUIV_NListtree_Select_Toggle 2
#define MUIV_NListtree_Select_Ask 3
#define MUIV_NListtree_Select_Flag_Force (1 << 15)
#define MUIV_NListtree_NextSelected_Start (-1)
#define MUIV_NListtree_NextSelected_End (-1)
#define MUIV_NListtree_PrevSelected_Start (-1)
#define MUIV_NListtree_PrevSelected_End (-1)
#define MUIV_NListtree_CopyToClip_Active (-1)
#define TNF_FROZEN (1 << 2)
#define TNF_NOSIGN (1 << 3)
#define TNF_SELECTED (1 << 4)
struct MUI_NListtree_TestPos_Result {
    struct MUIS_Listtree_TreeNode* tpr_TreeNode;
    UWORD tpr_Type;
    LONG tpr_ListEntry;
    UWORD tpr_ListFlags;
    WORD tpr_Column;
};
struct MUIP_NListtree_OpenMessage { ULONG HookID; struct MUIS_Listtree_TreeNode* TreeNode; };
struct MUIP_NListtree_CloseMessage { ULONG HookID; struct MUIS_Listtree_TreeNode* TreeNode; };
struct MUIP_NListtree_MultiTestMessage { ULONG HookID; struct MUIS_Listtree_TreeNode* TreeNode; LONG SelType, SelFlags, CurrType; };
struct MUIP_NListtree_CopyToClipMessage { ULONG HookID; struct MUIS_Listtree_TreeNode* TreeNode; LONG Pos, Unit; };
struct MUIP_NListtree_FindNameMessage { ULONG HookID; STRPTR Name, NodeName; APTR UserData; ULONG Flags; };
struct MUIP_NListtree_FindUserDataMessage { ULONG HookID; APTR User, UserData; STRPTR NodeName; ULONG Flags; };
struct MUIP_NListtree_Move { ULONG MethodID; struct MUIS_Listtree_TreeNode *OldListNode, *OldTreeNode, *NewListNode, *NewTreeNode; ULONG Flags; };
struct MUIP_NListtree_Exchange { ULONG MethodID; struct MUIS_Listtree_TreeNode *ListNode1, *TreeNode1, *ListNode2, *TreeNode2; ULONG Flags; };
struct MUIP_NListtree_Copy { ULONG MethodID; struct MUIS_Listtree_TreeNode *SourceListNode, *SourceTreeNode, *DestListNode, *DestTreeNode; ULONG Flags; };
struct MUIP_NListtree_FindUserData { ULONG MethodID; struct MUIS_Listtree_TreeNode* ListNode; APTR User; ULONG Flags; };
struct MUIP_NListtree_TestPos { ULONG MethodID; LONG X, Y; APTR Result; };
struct MUIP_NListtree_Redraw { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; ULONG Flags; };
struct MUIP_NListtree_Select { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; LONG SelType, SelFlags; LONG* State; };
struct MUIP_NListtree_NextSelected { ULONG MethodID; struct MUIS_Listtree_TreeNode** TreeNode; };
struct MUIP_NListtree_PrevSelected { ULONG MethodID; struct MUIS_Listtree_TreeNode** TreeNode; };
struct MUIP_NListtree_MultiTest { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; LONG SelType, SelFlags, CurrType; };
struct MUIP_NListtree_InsertStruct { ULONG MethodID; STRPTR Name; APTR User; STRPTR Delimiter; ULONG Flags; };
struct MUIP_NListtree_Active { ULONG MethodID; LONG Pos; struct MUIS_Listtree_TreeNode* ActiveNode; };
struct MUIP_NListtree_DoubleClick { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; LONG Entry, Column; };
struct MUIP_NListtree_CopyToClip { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; LONG Pos, Unit; };
struct MUIP_NListtree_DropType { ULONG MethodID; LONG *Pos, *Type, MinX, MaxX, MinY, MaxY, MouseX, MouseY; };
struct MUIP_NListtree_DropDraw { ULONG MethodID; LONG Pos, Type, MinX, MaxX, MinY, MaxY; };
struct MUIP_NListtree_Construct { ULONG MethodID; STRPTR Name; APTR UserData, MemPool; ULONG Flags; };
struct MUIP_NListtree_Destruct { ULONG MethodID; STRPTR Name; APTR UserData, MemPool; ULONG Flags; };
struct MUIP_NListtree_Display { ULONG MethodID; struct MUIS_Listtree_TreeNode* TreeNode; LONG EntryPos; STRPTR *Array, *Preparse; };
struct MUIP_NListtree_Compare { ULONG MethodID; struct MUIS_Listtree_TreeNode *TreeNode1, *TreeNode2; LONG SortType; };
#endif
#ifndef MUIM_NList_PrevSelected
#define MUIM_NList_PrevSelected 0x9d510093 /* NList_mcc.h (amiga-mui nlist master) */
#define MUIV_NList_PrevSelected_Start (-1)
#define MUIV_NList_PrevSelected_End (-1)
struct MUIP_NList_PrevSelected {
    ULONG MethodID;
    LONG* pos;
};
#endif
#ifndef MUIA_TheBar_Images
#define MUIM_TheBar_Sort 0xF76B0236       /* LONG obj[]: button IDs in the new order, ending in -1 */
#define MUIA_TheBar_Images 0xF76B0238     /* I.. struct MUIS_TheBar_Brush**: one brush per image index */
#define MUIA_TheBar_Pics 0xF76B0239       /* I.. STRPTR*: one file name per image index (loaded by UP-Dtpic), NULL-ended */
#define MUIA_TheBar_PicsDrawer 0xF76B023A /* I.. STRPTR: drawer joined in front of each Pics name */
#define MUIA_TheBar_Strip 0xF76B0241      /* I.. STRPTR: picture file (datatypes, ARGB), cells cut by StripRows/Cols/HSpace/VSpace */
#define MUIA_TheBar_StripBrush 0xF76B0242 /* I.. struct MUIS_TheBar_Brush*: cells cut by StripRows/Cols/HSpace/VSpace */
#define MUIA_TheBar_LabelPos 0xF76B0245   /* ISG MUIV_TheBar_LabelPos_*: a set moves the labels live */
#define MUIA_TheBar_DragBar 0xF76B0247    /* ISG BOOL: a grip bar in front of the buttons, added or removed live */
#define MUIA_TheBar_StripRows 0xF76B025B
#define MUIA_TheBar_StripCols 0xF76B025C
#define MUIA_TheBar_StripHSpace 0xF76B025D
#define MUIA_TheBar_StripVSpace 0xF76B025E
#define MUIA_TheBar_SelImages 0xF76B0253     /* I.. struct MUIS_TheBar_Brush**: selected-state images, as Images */
#define MUIA_TheBar_DisImages 0xF76B0254     /* I.. disabled-state images, as Images */
#define MUIA_TheBar_SelPics 0xF76B0255       /* I.. STRPTR*: selected-state files, as Pics */
#define MUIA_TheBar_DisPics 0xF76B0256       /* I.. STRPTR*: disabled-state files, as Pics */
#define MUIA_TheBar_SelStrip 0xF76B0257      /* I.. STRPTR: selected-state strip file, as Strip */
#define MUIA_TheBar_DisStrip 0xF76B0258      /* I.. STRPTR: disabled-state strip file, as Strip */
#define MUIA_TheBar_SelStripBrush 0xF76B0259 /* I.. struct MUIS_TheBar_Brush*: selected-state strip, as StripBrush */
#define MUIA_TheBar_DisStripBrush 0xF76B025A /* I.. struct MUIS_TheBar_Brush*: disabled-state strip, as StripBrush */
#define MUIV_TheBar_LabelPos_Bottom 0
#define MUIV_TheBar_LabelPos_Top 1
#define MUIV_TheBar_LabelPos_Right 2
#define MUIV_TheBar_LabelPos_Left 3
#define BRFLG_ARGB (1 << 0)
#define BRFLG_AlphaMask (1 << 1)
#define BRFLG_ColorRGB8 (1 << 2)
#define BRFLG_EmptyAlpha (1 << 16)
struct MUIS_TheBar_Brush {
    APTR data;
    UWORD dataWidth, dataHeight, dataTotalWidth;
    UWORD left, top, width, height;
    ULONG* colors;
    ULONG numColors;
    ULONG trColor;
    ULONG compressedSize; /* 0 = not compressed, else ByteRun1 */
    ULONG flags;
    ULONG reserved[4];
};
struct MUIP_TheBar_Sort {
    ULONG MethodID;
    LONG obj[1];
};
#endif
/* TheBar.mcc ids (TheBar_mcc.h, TBTAGBASE 0xF76B022C): UP-Thebar answers these */
#ifndef MUIA_TheBar_Buttons
#define MUIM_TheBar_AddButton 0xF76B022F /* struct MUIP_TheBar_AddButton */
#define MUIM_TheBar_GetObject 0xF76B0231 /* struct MUIP_TheBar_GetObject: the button Object* of ID */
#define MUIM_TheBar_DoOnButton 0xF76B0232 /* struct MUIP_TheBar_DoOnButton: method and args sent to the button of ID */
#define MUIM_TheBar_SetAttr 0xF76B0233 /* struct MUIP_TheBar_SetAttr: MUIV_TheBar_Attr_* */
#define MUIM_TheBar_GetAttr 0xF76B0234 /* struct MUIP_TheBar_GetAttr */
#define MUIM_TheBar_Clear 0xF76B0235 /* removes every button */
#define MUIM_TheBar_Remove 0xF76B0237 /* struct MUIP_TheBar_Remove */
#define MUIM_TheBar_Notify 0xF76B0239 /* struct MUIP_TheBar_Notify: MUIM_Notify on the button of ID */
#define MUIM_TheBar_NoNotifySetAttr 0xF76B023B
#define MUIA_TheBar_Buttons 0xF76B0237 /* I struct MUIS_TheBar_Button*, img MUIV_TheBar_End ends it; obj is filled */
#define MUIA_TheBar_ViewMode 0xF76B023B /* ISG: MUIV_TheBar_ViewMode_*; Text = label only, Gfx = image only, TextGfx = both */
#define MUIV_TheBar_Attr_Hide 0xF76B022C
#define MUIV_TheBar_Attr_Sleep 0xF76B022D
#define MUIV_TheBar_Attr_Disabled 0xF76B022E
#define MUIV_TheBar_Attr_Selected 0xF76B022F
#define MUIV_TheBar_ViewMode_TextGfx 0
#define MUIV_TheBar_ViewMode_Gfx 1
#define MUIV_TheBar_ViewMode_Text 2
#define MUIV_TheBar_ButtonFlag_NoClick (1 << 0)
#define MUIV_TheBar_ButtonFlag_Immediate (1 << 1)
#define MUIV_TheBar_ButtonFlag_Toggle (1 << 2)
#define MUIV_TheBar_ButtonFlag_Disabled (1 << 3)
#define MUIV_TheBar_ButtonFlag_Selected (1 << 4)
#define MUIV_TheBar_ButtonFlag_Sleep (1 << 5)
#define MUIV_TheBar_ButtonFlag_Hide (1 << 6)
#define MUIV_TheBar_End ((ULONG)-1)
#define MUIV_TheBar_BarSpacer ((ULONG)-2)
#define MUIV_TheBar_ButtonSpacer ((ULONG)-3)
#define MUIV_TheBar_ImageSpacer ((ULONG)-4)
struct MUIS_TheBar_Button {
    ULONG img, ID;
    const char* text;
    const char* help;
    ULONG flags, exclude;
    struct IClass* _class;
    Object* obj;
};
struct MUIP_TheBar_AddButton { ULONG MethodID; struct MUIS_TheBar_Button* button; };
struct MUIP_TheBar_GetObject { ULONG MethodID; ULONG ID; };
struct MUIP_TheBar_DoOnButton { ULONG MethodID; ULONG ID; ULONG method; /* args */ };
struct MUIP_TheBar_SetAttr { ULONG MethodID; ULONG ID; Tag attr; ULONG value; };
struct MUIP_TheBar_GetAttr { ULONG MethodID; ULONG ID; Tag attr; ULONG* storage; };
struct MUIP_TheBar_Remove { ULONG MethodID; ULONG ID; };
struct MUIP_TheBar_Notify { ULONG MethodID; ULONG ID; Tag attr; ULONG value; Object* dest; ULONG followParams; /* args */ };
/* The rest of TheBar_mcc.h (v21): UP-Thebar acts on Rebuild, AddSpacer, KillNotify, TextOnly, Appearance, Frame, Columns, Rows,
 * HorizSpacing, VertSpacing and RemoveSpacers; every other attribute is kept and returned (mui_aathebar_class.c tb_kept). */
#define MUIA_TheBar_Active 0xF76B024A
#define MUIA_TheBar_Appearance 0xF76B0277
#define MUIA_TheBar_Attr_Disabled MUIV_TheBar_Attr_Disabled
#define MUIA_TheBar_Attr_Hide MUIV_TheBar_Attr_Hide
#define MUIA_TheBar_Attr_Selected MUIV_TheBar_Attr_Selected
#define MUIA_TheBar_Attr_Sleep MUIV_TheBar_Attr_Sleep
#define MUIA_TheBar_BarPos 0xF76B0246
#define MUIA_TheBar_BarSpacer 0xF76B0250
#define MUIA_TheBar_BarSpacerSpacing 0xF76B0261
#define MUIA_TheBar_Borderless 0xF76B023C
#define MUIA_TheBar_BottomBarFrameSpacing 0xF76B0268
#define MUIA_TheBar_BottomInnerSpacing 0xF76B0264
#define MUIA_TheBar_Columns 0xF76B024B
#define MUIA_TheBar_DisMode 0xF76B026E
#define MUIA_TheBar_DontMove 0xF76B0273
#define MUIA_TheBar_EnableKeys 0xF76B0243
#define MUIA_TheBar_Frame 0xF76B0248
#define MUIA_TheBar_Free 0xF76B024F
#define MUIA_TheBar_FreeHoriz 0xF76B024D
#define MUIA_TheBar_FreeVert 0xF76B024E
#define MUIA_TheBar_HorizInnerSpacing 0xF76B0262
#define MUIA_TheBar_HorizSpacing 0xF76B025F
#define MUIA_TheBar_HorizTextGfxSpacing 0xF76B0269
#define MUIA_TheBar_HoveredButton 0xF76B0279
#define MUIA_TheBar_IgnoreAppearance 0xF76B0278
#define MUIA_TheBar_IgnoreDisImages 0xF76B0272
#define MUIA_TheBar_IgnoreSelImages 0xF76B0271
#define MUIA_TheBar_LeftBarFrameSpacing 0xF76B0265
#define MUIA_TheBar_Limbo 0xF76B0249
#define MUIA_TheBar_MinVer 0xF76B0236
#define MUIA_TheBar_MouseOver 0xF76B0274
#define MUIA_TheBar_NtRaiseActive 0xF76B0275
#define MUIA_TheBar_Precision 0xF76B026B
#define MUIA_TheBar_Raised 0xF76B023D
#define MUIA_TheBar_RemoveSpacers 0xF76B0251
#define MUIA_TheBar_RightBarFrameSpacing 0xF76B0266
#define MUIA_TheBar_Rows 0xF76B024C
#define MUIA_TheBar_Scale 0xF76B026D
#define MUIA_TheBar_Scaled 0xF76B023F
#define MUIA_TheBar_SpacerIndex 0xF76B0240
#define MUIA_TheBar_SpacersSize 0xF76B0276
#define MUIA_TheBar_SpecialSelect 0xF76B026F
#define MUIA_TheBar_Sunny 0xF76B023E
#define MUIA_TheBar_TextOnly 0xF76B0244
#define MUIA_TheBar_TextOverUseShine 0xF76B0270
#define MUIA_TheBar_TopBarFrameSpacing 0xF76B0267
#define MUIA_TheBar_TopInnerSpacing 0xF76B0263
#define MUIA_TheBar_VertSpacing 0xF76B0260
#define MUIA_TheBar_VertTextGfxSpacing 0xF76B026A
#define MUIM_TheBar_AddSpacer 0xF76B0230
#define MUIM_TheBar_DeActivate 0xF76B022E
#define MUIM_TheBar_GetDragImage 0xF76B0238
#define MUIM_TheBar_KillNotify 0xF76B023A
#define MUIM_TheBar_Rebuild 0xF76B022C
#define MUIV_TheBar_BarPos_Left 0
#define MUIV_TheBar_BarPos_Center 1
#define MUIV_TheBar_BarPos_Right 2
#define MUIV_TheBar_BarPos_Up MUIV_TheBar_BarPos_Left
#define MUIV_TheBar_BarPos_Down MUIV_TheBar_BarPos_Right
#define MUIV_TheBar_RemoveSpacers_Bar (1 << 0)
#define MUIV_TheBar_RemoveSpacers_Button (1 << 1)
#define MUIV_TheBar_RemoveSpacers_Image (1 << 2)
#define MUIV_TheBar_RemoveSpacers_All 7
#define MUIV_TheBar_Precision_GUI 0
#define MUIV_TheBar_Precision_Icon 1
#define MUIV_TheBar_Precision_Image 2
#define MUIV_TheBar_Precision_Exact 3
#define MUIV_TheBar_DisMode_Shape 0
#define MUIV_TheBar_DisMode_Grid 1
#define MUIV_TheBar_DisMode_FullGrid 2
#define MUIV_TheBar_DisMode_Sunny 3
#define MUIV_TheBar_DisMode_Blend 4
#define MUIV_TheBar_DisMode_BlendGrey 5
#define MUIV_TheBar_SpacersSize_Quarter 0
#define MUIV_TheBar_SpacersSize_Half 1
#define MUIV_TheBar_SpacersSize_One 2
#define MUIV_TheBar_SpacersSize_None 3
#define MUIV_TheBar_SpacersSize_OnePoint 4
#define MUIV_TheBar_SpacersSize_TwoPoint 5
#define MUIV_TheBar_Appearance_Borderless (1 << 0)
#define MUIV_TheBar_Appearance_Raised (1 << 1)
#define MUIV_TheBar_Appearance_Sunny (1 << 2)
#define MUIV_TheBar_Appearance_Scaled (1 << 3)
#define MUIV_TheBar_Appearance_BarSpacer (1 << 4)
#define MUIV_TheBar_Appearance_EnableKeys (1 << 5)
#define MUIV_TheBar_SkipPic ((STRPTR)(-1))
struct MUIS_TheBar_Appearance { ULONG viewMode; ULONG flags; ULONG labelPos; ULONG dummy[2]; };
struct MUIS_TheBar_DragImage { ULONG width; ULONG height; struct BitMap* bitMap; struct MUI_DragImage* di; ULONG dummy[8]; };
struct MUIP_TheBar_AddSpacer { ULONG MethodID; ULONG ID; ULONG type; };
struct MUIP_TheBar_GetDragImage { ULONG MethodID; ULONG horiz; ULONG flags; };
struct MUIP_TheBar_KillNotify { ULONG MethodID; ULONG ID; Tag attr; Object* dest; };
#endif
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewWindow(const struct TagItem* tags);
Object* UP_NewApplication(const struct TagItem* tags);
Object* UP_NewFlexgroup(const struct TagItem* tags);
Object* UP_NewIconimage(const struct TagItem* tags);
Object* UP_NewQrcode(const struct TagItem* tags);
Object* UP_NewGraph(const struct TagItem* tags);
Object* UP_NewListtree(const struct TagItem* tags);
Object* UP_NewNList(const struct TagItem* tags);
Object* UP_NewNListtree(const struct TagItem* tags);
Object* UP_NewThebar(const struct TagItem* tags);
#endif

/* MUI gap E: UP-Imagedisplay, UP-Popimage, UP-Imageadjust (0x22) and UP-Framedisplay, UP-Popframe, UP-Frameadjust (0x23), the MUI 3.8
 * classes of those names. The spec is a string: image "<d>:<value>", frame "TSLRTB" (src/map/up_specs.h). The MUI 3.8 mui.h keeps these
 * classes private and names no attribute; the ids below are the ones Zune publishes, byte-matched (big-endian) in the MUI 3.8
 * Imagedisplay/Framedisplay/Imageadjust/Popimage/Popframe/Frameadjust.mui binaries. */
#define UP_CLS_IMAGEDISPLAY 0x22
#define UP_CLS_FRAMEDISPLAY 0x23
#ifndef MUIA_Imagedisplay_Spec
#define MUIA_Imagedisplay_Spec 0x8042a547UL /* ISG char*: image spec; Imagedisplay, Popimage, Imageadjust. A value <= 0xFFFF on display/pop is an MUII_ number */
#endif
#ifndef MUIA_Framedisplay_Spec
#define MUIA_Framedisplay_Spec 0x80421794UL /* ISG char*: frame spec; Framedisplay, Popframe, Frameadjust */
#endif
#ifndef MUIA_Imageadjust_Type
#define MUIA_Imageadjust_Type 0x80422f2bUL /* I ULONG: MUIV_Imageadjust_Type_All / _Image / _Background / _Pen, the kinds offered */
#endif
#define UPM_Imageadjust_Changed UP_TAG(UP_CLS_IMAGEDISPLAY, 0x10) /* method: a child changed. Internal */
#define UPM_Popimage_Changed UP_TAG(UP_CLS_IMAGEDISPLAY, 0x11)    /* method: the popup's spec changed. Internal */
#define UPM_Imageadjust_Pick UP_TAG(UP_CLS_IMAGEDISPLAY, 0x12)    /* method: page (0 pattern, 1 vector), index; a grid image was selected. Internal */
#define UPM_Frameadjust_Changed UP_TAG(UP_CLS_FRAMEDISPLAY, 0x10) /* method: a child changed. Internal */
#define UPM_Popframe_Changed UP_TAG(UP_CLS_FRAMEDISPLAY, 0x11)    /* method: the popup's spec changed. Internal */
#define MUIC_UP_Imagedisplay "UP-Imagedisplay.mcc"
#define MUIC_UP_Popimage "UP-Popimage.mcc"
#define MUIC_UP_Imageadjust "UP-Imageadjust.mcc"
#define MUIC_UP_Framedisplay "UP-Framedisplay.mcc"
#define MUIC_UP_Popframe "UP-Popframe.mcc"
#define MUIC_UP_Frameadjust "UP-Frameadjust.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewImagedisplay(const struct TagItem* tags);
Object* UP_NewPopimage(const struct TagItem* tags);
Object* UP_NewImageadjust(const struct TagItem* tags);
Object* UP_NewFramedisplay(const struct TagItem* tags);
Object* UP_NewPopframe(const struct TagItem* tags);
Object* UP_NewFrameadjust(const struct TagItem* tags);
#endif

/* Gap 5: small drop-in MCCs. Each UP-<Name>.mcc answers the public ids of <Name>.mcc (MUI 5 SDK include/mui/<Name>_mcc.h), so an
 * app switches by class name only. No UPA_ tags of their own.
 * UP-Busy (Busy.mcc): MUIA_Busy_Speed (ISG LONG, ms per step, default 50; MUIV_Busy_Speed_Off stops, MUIV_Busy_Speed_User steps only
 * on MUIM_Busy_Move), MUIA_Busy_ShowHideIH (ISG BOOL, stored; the timer always runs only while shown). */
#ifndef MUIA_Busy_Speed
#define MUIM_Busy_Move 0x80020001
#define MUIA_Busy_ShowHideIH 0x800200a9
#define MUIA_Busy_Speed 0x80020049
#define MUIV_Busy_Speed_Off 0
#define MUIV_Busy_Speed_User -1
#endif
#define MUIC_UP_Busy "UP-Busy.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewBusy(const struct TagItem* tags);
#endif

/* UP-Hyperlink (Hyperlink.mcc): a UP-Text subclass in the Link tone. MUIA_Hyperlink_URI (ISG STRPTR, copied; also the text when no
 * MUIA_Text_Contents is given, and the tooltip), MUIA_Hyperlink_HoverTip (..G, the URI), MUIA_Text_Contents / MUIA_Text_SetMax map
 * onto UPA_Text_Contents / UPA_Text_Fixed. A click sends MUIM_Hyperlink_Follow (openurl.library); MUIM_Hyperlink_Copy puts the URI
 * on the clipboard; MUIM_Hyperlink_Encode/Decode percent-encode (output NULL: return the bytes needed, NUL included). */
#ifndef MUIA_Hyperlink_URI
#define MUIA_Hyperlink_URI 0xfed10033
#define MUIA_Hyperlink_HoverTip 0xfed10036
#define MUIA_Hyperlink_Text MUIA_Text_Contents
#define MUIA_Hyperlink_SetMax MUIA_Text_SetMax
#define MUIM_Hyperlink_Follow 0xfed10034
#define MUIM_Hyperlink_Copy 0xfed10035
#define MUIM_Hyperlink_Encode 0xfed10037
#define MUIM_Hyperlink_Decode 0xfed10038
#define MUIV_Hyperlink_Encode_Count NULL
#if defined(__amigaos__) || defined(AMIGA)
struct MUIP_Hyperlink_Follow {
    ULONG MethodID;
};
struct MUIP_Hyperlink_Copy {
    ULONG MethodID;
    ULONG unit;
};
struct MUIP_Hyperlink_Encode {
    ULONG MethodID;
    CONST_STRPTR input;
    STRPTR output;
};
struct MUIP_Hyperlink_Decode {
    ULONG MethodID;
    CONST_STRPTR input;
    STRPTR output;
};
#endif
#endif
#define MUIC_UP_Hyperlink "UP-Hyperlink.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewHyperlink(const struct TagItem* tags);
Object* UP_NewNListview(const struct TagItem* tags);
#endif

/* UP-Aboutbox (Aboutbox.mcc): a Window subclass built from UP-Image, UP-Text and UP-Button. Shows the application's Title (or
 * Version), Copyright, Author and Description, read when the window opens; MUIA_Aboutbox_Credits (I STRPTR, one line per '\n'),
 * MUIA_Aboutbox_Build (I STRPTR), MUIA_Aboutbox_LogoFile (I STRPTR, through UP-Image). LogoData / LogoFallbackMode are accepted and
 * ignored. A Close button and the close gadget set MUIA_Window_Open FALSE. */
#define MUIC_UP_Aboutbox "UP-Aboutbox.mcc"
#ifndef MUIA_Aboutbox_Credits
#define MUIC_Aboutbox "Aboutbox.mcc"
#define MUIA_Aboutbox_Credits 0xfed10001
#define MUIA_Aboutbox_LogoData 0xfed10002
#define MUIA_Aboutbox_LogoFallbackMode 0xfed10003
#define MUIA_Aboutbox_LogoFile 0xfed10004
#define MUIA_Aboutbox_Build 0xfed1001e
#define MUIV_Aboutbox_LogoFallbackMode_NoLogo 0
#define MUIV_Aboutbox_LogoFallbackMode_Auto MAKE_ID('D', 'E', 'I', '\0')
#endif
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewAboutbox(const struct TagItem* tags);
#endif

/* UP-Aboutpage: the UP-Aboutbox content (logo, application info, credits, build) as a vertical group for a page in an app's own
 * window, no Close button. Takes the MUIA_Aboutbox_* tags; the application info is read at MUIM_Setup. */
#define MUIC_UP_Aboutpage "UP-Aboutpage.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewAboutpage(const struct TagItem* tags);
#endif

/* UP-Popmenu (Popmenu.mui) and UP-Menudisplay (Menudisplay.mui): UP-Menu under the MUI names (every UPA_Menu_ id, MUIA_Family_Child
 * MUIC_Menuitem children, UPA_Menu_Chosen notifies). The public header has no Popmenu attributes; the MUIV_Popmenu_ values are
 * given for sources that use them. UP-Menubar (Menubar.mui): a horizontal group in a window holding UP-Menu titles left-aligned
 * by a filler; MUIA_Family_Child at creation, MUIM_Family_AddTail / AddHead / Insert / Remove later (AddHead and Insert append). */
#define MUIC_UP_Popmenu "UP-Popmenu.mcc"
#define MUIC_UP_Menudisplay "UP-Menudisplay.mcc"
#define MUIC_UP_Menubar "UP-Menubar.mcc"
#ifndef MUIC_Popmenu
#define MUIC_Popmenu "Popmenu.mui"
#define MUIV_Popmenu_Active_First -3
#define MUIV_Popmenu_Active_Last -2
#define MUIV_Popmenu_Active_None -1
#define MUIV_Popmenu_PosX_Type_Center 0
#define MUIV_Popmenu_PosX_Type_Left 1
#define MUIV_Popmenu_PosX_Type_Right 2
#define MUIV_Popmenu_PosY_Type_Middle 0
#define MUIV_Popmenu_PosY_Type_Top 1
#define MUIV_Popmenu_PosY_Type_Bottom 2
#define MUIV_Popmenu_PosY_Type_Active 3
#define MUIV_Popmenu_Stickyness_Auto 0
#define MUIV_Popmenu_Stickyness_Always 1
#define MUIV_Popmenu_Stickyness_Never 2
#define MUIV_Popmenu_Type_Context 0
#define MUIV_Popmenu_Type_Menu 1
#define MUIV_Popmenu_Type_Cycle 2
#define MUIV_Popmenu_Type_Popup 3
#define MUIV_Popmenu_Type_Other 255
#endif
#ifndef MUIC_Menubar
#define MUIC_Menubar "Menubar.mui"
#endif
#ifndef MUIC_Menudisplay
#define MUIC_Menudisplay "Menudisplay.mui"
#endif
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewPopmenu(const struct TagItem* tags);
Object* UP_NewMenudisplay(const struct TagItem* tags);
Object* UP_NewMenubar(const struct TagItem* tags);
#endif

/* UP-Rootgrp (Rootgrp.mui), UP-Winborder (Winborder.mui), UP-Slave (Slave.mui): MUI 5 internal classes with no documented
 * attributes, given as plain MUIC_Group subclasses so sources that name them create a working group. */
#define MUIC_UP_Rootgrp "UP-Rootgrp.mcc"
#define MUIC_UP_Winborder "UP-Winborder.mcc"
#define MUIC_UP_Slave "UP-Slave.mcc"
#ifndef MUIC_Rootgrp
#define MUIC_Rootgrp "Rootgrp.mui"
#endif
#ifndef MUIC_Winborder
#define MUIC_Winborder "Winborder.mui"
#endif
#ifndef MUIC_Slave
#define MUIC_Slave "Slave.mui"
#endif

/* UP-Audiomixer (Audiomixer.mui): a vertical group of UP-Sliders (0..100), one per channel. UPA_Audiomixer_Channels (I, 1..8,
 * default 2). UPA_Audiomixer_Volume (ISGN) is (channel << 16) | volume: setting it moves that slider; a slider the user moves
 * sets it. UP-Audiocontrols (Audiocontrols.mui): Play, Pause and Stop UP-Buttons in a row; a press sets
 * UPA_Audiocontrols_Command (GN) to UPV_Audiocontrols_Play / _Pause / _Stop. No public header gives ids for either class. */
#define UP_CLS_AUDIO 0x58
#define UPA_Audiomixer_Channels UP_TAG(UP_CLS_AUDIO, 0x01)
#define UPA_Audiomixer_Volume UP_TAG(UP_CLS_AUDIO, 0x02)
#define UPA_Audiocontrols_Command UP_TAG(UP_CLS_AUDIO, 0x10)
#define UPV_Audiocontrols_Play 1
#define UPV_Audiocontrols_Pause 2
#define UPV_Audiocontrols_Stop 3
#define MUIC_UP_Audiomixer "UP-Audiomixer.mcc"
#define MUIC_UP_Audiocontrols "UP-Audiocontrols.mcc"
#ifndef MUIC_Audiomixer
#define MUIC_Audiomixer "Audiomixer.mui"
#endif
#ifndef MUIC_Audiocontrols
#define MUIC_Audiocontrols "Audiocontrols.mui"
#endif

/* UP-Applist (Applist.mui): a UP-Volumelist-style list of the running MUI applications (public ports named BASE.n), and
 * UP-Cclist (Cclist.mui): the same list of commodity broker names. Both answer MUIA_List_Active / _Entries and
 * MUIM_List_GetEntry; MUIM_Dirlist_ReRead re-reads them. */
#define MUIC_UP_Applist "UP-Applist.mcc"
#define MUIC_UP_Cclist "UP-Cclist.mcc"
#ifndef MUIC_Applist
#define MUIC_Applist "Applist.mui"
#endif
#ifndef MUIC_Cclist
#define MUIC_Cclist "Cclist.mui"
#endif
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewRootgrp(const struct TagItem* tags);
Object* UP_NewWinborder(const struct TagItem* tags);
Object* UP_NewSlave(const struct TagItem* tags);
Object* UP_NewAudiomixer(const struct TagItem* tags);
Object* UP_NewAudiocontrols(const struct TagItem* tags);
Object* UP_NewApplist(const struct TagItem* tags);
Object* UP_NewCclist(const struct TagItem* tags);
#endif

/* UP-HotkeyString (HotkeyString.mcc): UP-Field (every MUIA_String_ and MUIA_BetterString_ id) whose key presses, while
 * MUIA_HotkeyString_Snoop (IS BOOL, default TRUE) is on, replace the text with the commodities description of the key, e.g.
 * "lshift control f1". MUIA_HotkeyString_IX (IS BOOL) is stored only. */
#ifndef MUIA_HotkeyString_Snoop
#define MUIA_HotkeyString_Snoop 0xad001000UL
#define MUIA_HotkeyString_IX 0xad001002UL
#endif
#define MUIC_UP_HotkeyString "UP-HotkeyString.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewHotkeyString(const struct TagItem* tags);
#endif

/* Calendar.mcc drop-in: public ids of the Zune/AROS calendar.h (MUIB_AROS | 0x100); the MUI 5 SDK has no Calendar header.
 * MUIA_Calendar_Date takes and answers a struct ClockData * (utility/date.h). */
#ifndef MUIA_Calendar_Date
#define MUIA_Calendar_Date 0x90470100UL      /* ISG struct ClockData * */
#define MUIA_Calendar_MonthDay 0x90470101UL  /* .SG UWORD 1..31, notifies on a click */
#define MUIA_Calendar_MonthDay0 0x90470102UL /* .SG UWORD 0..30 */
#define MUIA_Calendar_Month 0x90470103UL     /* .SG UWORD 1..12 */
#define MUIA_Calendar_Month0 0x90470104UL    /* .SG UWORD 0..11 */
#define MUIA_Calendar_Year 0x90470105UL      /* .SG UWORD */
#define MUIA_Calendar_DayLabels 0x90470106UL /* I.. STRPTR[7], Sunday first */
#endif
#define MUIC_UP_Calendar "UP-Calendar.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewCalendar(const struct TagItem* tags);
#endif

/* Clock.mcc drop-in: public ids of the MUI 5 SDK Clock_mcc.h. */
#ifndef MUIA_Clock_Hour
#define MUIA_Clock_Hour 0xfecd0030UL    /* .SG LONG, notifies each tick */
#define MUIA_Clock_Minute 0xfecd0031UL  /* .SG LONG */
#define MUIA_Clock_Second 0xfecd0032UL  /* .SG LONG */
#define MUIA_Clock_Wrapped 0xfecd0033UL /* ..G BOOL: the last tick passed midnight */
#define MUIM_Clock_OffsetFromTime 0xfecd0070UL
struct MUIP_Clock_OffsetFromTime {
    ULONG MethodID;
    LONG hour;
    LONG min;
    LONG sec;
};
#endif
#define MUIC_UP_Clock "UP-Clock.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewClock(const struct TagItem* tags);
#endif

/* Colorring.mui drop-in: the SDK names only the class; it answers MUIA_Coloradjust_Red, _Green, _Blue and _RGB. */
#define MUIC_UP_Colorring "UP-Colorring.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewColorring(const struct TagItem* tags);
#endif

/* Imagebrowser.mui drop-in: the SDK names only the class; MUIA_Dirlist_Directory and _AcceptPattern at init, the chosen image
 * as MUIA_Imagedisplay_Spec (..G, notifies). */
#define MUIC_UP_Imagebrowser "UP-Imagebrowser.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewImagebrowser(const struct TagItem* tags);
#endif

/* UP-Textinput / UP-Textinputscroll (Textinput.mcc / Textinputscroll.mcc, public ids of the MUI 4/5 Textinput API): a Group around
 * a UP-Field (single line) or, with MUIA_Textinput_Multiline (default TRUE for Textinputscroll), a UP-Textarea, both opened by
 * name. The ids below are answered; the other Textinput ids are accepted and change nothing. Contents notifies on every edit,
 * Acknowledge on Return (single line). The guard is the one of the original header, so including both does no harm. */
#ifndef TEXTINPUT_MCC_H
#define TEXTINPUT_MCC_H
#define MCC_TI_TAGBASE (0x80000000UL | ((1307UL << 16) + 0x712UL))
#define MCC_TI_ID(x) (MCC_TI_TAGBASE + (x))
#define MUIC_Textinput "Textinput.mcc"
#define MUIC_Textinputscroll "Textinputscroll.mcc"
#define MUIM_Textinput_DoRevert MCC_TI_ID(8)
#define MUIM_Textinput_DoMarkAll MCC_TI_ID(11)
#define MUIM_Textinput_DoCut MCC_TI_ID(12)
#define MUIM_Textinput_DoCopy MCC_TI_ID(13)
#define MUIM_Textinput_DoPaste MCC_TI_ID(14)
#define MUIM_Textinput_AppendText MCC_TI_ID(15)   /* (STRPTR text, LONG len; len < 0: to the NUL) */
#define MUIM_Textinput_InsertText MCC_TI_ID(22)   /* (STRPTR text, LONG len) at the cursor */
#define MUIM_Textinput_DoToggleCase MCC_TI_ID(51)
#define MUIM_Textinput_DoIncrementDec MCC_TI_ID(53)
#define MUIM_Textinput_DoDecrementDec MCC_TI_ID(54)
#define MUIM_Textinput_DoUndo MCC_TI_ID(56)
#define MUIM_Textinput_DoRedo MCC_TI_ID(57)
#define MUIA_Textinput_Multiline MCC_TI_ID(100)   /* I.G BOOL */
#define MUIA_Textinput_MaxLen MCC_TI_ID(101)      /* I.G ULONG: single line only */
#define MUIA_Textinput_Contents MCC_TI_ID(104)    /* ISG STRPTR */
#define MUIA_Textinput_AdvanceOnCR MCC_TI_ID(110) /* ISG BOOL: single line only */
#define MUIA_Textinput_Acknowledge MCC_TI_ID(113) /* ..G STRPTR */
#define MUIA_Textinput_Integer MCC_TI_ID(114)     /* ISG ULONG: single line only */
#define MUIA_Textinput_AcceptChars MCC_TI_ID(122) /* ISG STRPTR: single line only */
#define MUIA_Textinput_RejectChars MCC_TI_ID(123) /* ISG STRPTR: single line only */
#define MUIA_Textinput_Changed MCC_TI_ID(124)     /* .SG BOOL: set by every edit */
#define MUIA_Textinput_AttachedList MCC_TI_ID(125) /* ISG Object*: single line only */
#define MUIA_Textinput_CursorPos MCC_TI_ID(127)   /* .SG ULONG */
#define MUIA_Textinput_Secret MCC_TI_ID(128)      /* ISG BOOL: single line only */
#define MUIA_Textinput_Lines MCC_TI_ID(129)       /* ..G ULONG */
#define MUIA_Textinput_Editable MCC_TI_ID(130)    /* ISG BOOL: multiline only */
#define MUIA_Textinput_NoInput MCC_TI_ID(136)     /* I.G BOOL: multiline only */
#define MUIA_Textinput_Format MCC_TI_ID(142)      /* I.G ULONG MUIV_Textinput_Format_*: single line only */
#define MUIV_Textinput_Format_Left 0
#define MUIV_Textinput_Format_Center 1
#define MUIV_Textinput_Format_Right 2
#endif
#define MUIC_UP_Textinput "UP-Textinput.mcc"
#define MUIC_UP_Textinputscroll "UP-Textinputscroll.mcc"

/* UP-Argstring (Argstring.mui): MUI 5 documents no Argstring attributes, so it is UP-Field under another name (every MUIA_String_
 * and MUIA_BetterString_ id). */
#define MUIC_UP_Argstring "UP-Argstring.mcc"

/* UP-Calltips (Calltips.mcc, public ids of MUI 5): a borderless Window subclass holding the caller's MUIA_Window_RootObject, shown
 * over a rectangle of the MUIA_Calltips_Source object's window (MUIM_Calltips_SetRectangle, window coordinates) plus the margins.
 * ParentShow / ParentHide open and close it; ParentSetup / ParentCleanup / ParentWindowArranged re-place it. Layout is stored,
 * only Exact is used, as in MUI 5. */
#ifndef MUIA_Calltips_Rectangle
#define MUIC_Calltips "Calltips.mcc"
#define TAGBASE_Calltips 0xfecf1004UL
#define MUIA_Calltips_Rectangle (TAGBASE_Calltips + 0)  /* ISG struct Rect32*: MinX, MinY, MaxX, MaxY */
#define MUIA_Calltips_Layout (TAGBASE_Calltips + 1)     /* ISG ULONG MUIV_Calltips_Layout_* */
#define MUIA_Calltips_Source (TAGBASE_Calltips + 2)     /* I.G Object* */
#define MUIA_Calltips_MarginLeft (TAGBASE_Calltips + 4) /* ISG LONG */
#define MUIA_Calltips_MarginTop (TAGBASE_Calltips + 5)  /* ISG LONG */
#define MUIV_Calltips_Layout_Exact 0
#define MUIV_Calltips_Layout_RightThenBelow 1
#define MUIV_Calltips_Layout_BelowThenAbove 2
#define MUIM_Calltips_SetRectangle (TAGBASE_Calltips + 0)
#define MUIM_Calltips_ParentSetup (TAGBASE_Calltips + 1)
#define MUIM_Calltips_ParentCleanup (TAGBASE_Calltips + 2)
#define MUIM_Calltips_ParentShow (TAGBASE_Calltips + 3)
#define MUIM_Calltips_ParentHide (TAGBASE_Calltips + 4)
#define MUIM_Calltips_ParentWindowArranged (TAGBASE_Calltips + 5)
struct MUIP_Calltips_SetRectangle {
    ULONG MethodID;
    LONG MinX, MinY, MaxX, MaxY;
};
#endif
#define MUIC_UP_Calltips "UP-Calltips.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewTextinput(const struct TagItem* tags);
Object* UP_NewTextinputscroll(const struct TagItem* tags);
Object* UP_NewArgstring(const struct TagItem* tags);
Object* UP_NewCalltips(const struct TagItem* tags);
#endif

/* MUI 5 Backgroundadjust.mui, Frimagedisplay.mui, Popfrimage.mui, Imagespace.mui, Screenspace.mui drop-ins: the SDK names only the
 * classes, so they answer the public MUI 3.8 ids of their parts. UP-Backgroundadjust is UP-Imageadjust with MUIA_Imageadjust_Type
 * defaulting to _Background (2). UP-Frimagedisplay (a UP-Framedisplay beside a UP-Imagedisplay) and UP-Popfrimage (a UP-Popframe beside
 * a UP-Popimage) take MUIA_Framedisplay_Spec and MUIA_Imagedisplay_Spec (ISG; the pop notifies both). UP-Imagespace (a font-high
 * square) and UP-Screenspace (screen title bar height) are fixed-size UP-Rectangle spacers. */
#define UPM_Popfrimage_Changed UP_TAG(UP_CLS_IMAGEDISPLAY, 0x13) /* method: 0 frame side, 1 image side changed. Internal */
#define MUIC_UP_Backgroundadjust "UP-Backgroundadjust.mcc"
#define MUIC_UP_Frimagedisplay "UP-Frimagedisplay.mcc"
#define MUIC_UP_Popfrimage "UP-Popfrimage.mcc"
#define MUIC_UP_Imagespace "UP-Imagespace.mcc"
#define MUIC_UP_Screenspace "UP-Screenspace.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewBackgroundadjust(const struct TagItem* tags);
Object* UP_NewFrimagedisplay(const struct TagItem* tags);
Object* UP_NewPopfrimage(const struct TagItem* tags);
Object* UP_NewImagespace(const struct TagItem* tags);
Object* UP_NewScreenspace(const struct TagItem* tags);
#endif

/* Pubscreen.mui family and Screenmodepanel.mui drop-ins. The MUI 5 SDK names these classes with only one public id,
 * MUIA_Pubscreenlist_Selection, so the rest are UP ids:
 * UP-Pubscreenlist: a UP-Volumelist of public screen names; MUIA_List_Active, MUIA_List_Entries, MUIM_List_GetEntry (a STRPTR),
 *   MUIM_Dirlist_ReRead, and MUIA_Pubscreenlist_Selection (..G STRPTR, the active name or NULL).
 * UP-Pubscreen: a Notify data object describing one public screen (UPA_Pubscreen_Name, _Title, _ModeID, _Open).
 * UP-Pubscreenadjust: Name and Title fields plus a UP-Scrmodelist, the same ids as UP-Pubscreen; each notifies on a change.
 * UP-Pubscreenpanel: UP-Pubscreenlist with Refresh, To Front and Default buttons; MUIA_Pubscreenlist_Selection notifies.
 * UP-Screenmodepanel: UP-Scrmodelist with the chosen mode's size and colours under it; UPA_Scrmodelist_ModeID ISG, notifies. */
#define UP_CLS_PUBSCREEN 0x5A /* high index, clear of the gap rows other agents add from 0x49 */
#define UPA_Pubscreen_Name UP_TAG(UP_CLS_PUBSCREEN, 0x01)   /* ISG STRPTR copied: public screen name (MAXPUBSCREENNAME) */
#define UPA_Pubscreen_Title UP_TAG(UP_CLS_PUBSCREEN, 0x02)  /* ISG STRPTR copied: screen title (79 characters) */
#define UPA_Pubscreen_ModeID UP_TAG(UP_CLS_PUBSCREEN, 0x03) /* ISG ULONG: display ID (INVALID_ID = none) */
#define UPA_Pubscreen_Open UP_TAG(UP_CLS_PUBSCREEN, 0x04)   /* ..G BOOL: a public screen of that name is open now */
#ifndef MUIA_Pubscreenlist_Selection
#define MUIC_Pubscreen "Pubscreen.mui"
#define MUIC_Pubscreenadjust "Pubscreenadjust.mui"
#define MUIC_Pubscreenlist "Pubscreenlist.mui"
#define MUIC_Pubscreenpanel "Pubscreenpanel.mui"
#define MUIC_Screenmodepanel "Screenmodepanel.mui"
#define MUIA_Pubscreenlist_Selection 0x8042fe58UL /* V20 ..G STRPTR */
#endif
#define MUIC_UP_Pubscreen "UP-Pubscreen.mcc"
#define MUIC_UP_Pubscreenadjust "UP-Pubscreenadjust.mcc"
#define MUIC_UP_Pubscreenlist "UP-Pubscreenlist.mcc"
#define MUIC_UP_Pubscreenpanel "UP-Pubscreenpanel.mcc"
#define MUIC_UP_Screenmodepanel "UP-Screenmodepanel.mcc"
#if (defined(__amigaos__) || defined(AMIGA)) && (defined(UP_MCC_LIBRARY) || defined(UP_MCC_STATIC_CTORS))
Object* UP_NewPubscreen(const struct TagItem* tags);
Object* UP_NewPubscreenadjust(const struct TagItem* tags);
Object* UP_NewPubscreenlist(const struct TagItem* tags);
Object* UP_NewPubscreenpanel(const struct TagItem* tags);
Object* UP_NewScreenmodepanel(const struct TagItem* tags);
#endif

/* Theme token names (I685d2): UPTOK_<id> equals SEL_GUI_TOKEN_<id> for every token of the SEL_GUI_TOKENS list in
 * selecta/uimodel/tokens.h. The names are generated from that list, so a token added or removed there appears or goes here. */
#include <selecta/uimodel/tokens.h>
enum {
#define UPTOK_X(id, name, def, lo, hi) UPTOK_##id = SEL_GUI_TOKEN_##id,
    SEL_GUI_TOKENS(UPTOK_X)
#undef UPTOK_X
    UPTOK_END_
};

#endif

/* Support library functions (UP_ThemeLoad, UP_IconFind, ...). */
#include "up_lib.h"
