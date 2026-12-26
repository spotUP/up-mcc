/* mui_aa_draw (I667a, design 2026-10-28-mui-custom-classes.md section 2): the Amiga half shared by every Selecta_AA class.
 * Pen handling, rounded fills, and antialiased text with three backends picked once per object in aa_setup:
 *   AA_TC    screen depth 15 or more: ttengine TT_Text blends with RGB foreground/background;
 *   AA_PAL   palette screen: TT_GetPixmap coverage drawn through ObtainBestPen shade pens, only when the screen shows them (mui_aa_shades_enough);
 *   AA_PLAIN antialiasing off, too few pens, no ttengine or no Inter font: graphics Text() in the DrawInfo text pen.
 * The pure maths (states, ramps, metrics) live in map/mui_aa.c and are host tested. */
#ifndef MUI_AA_DRAW_H
#define MUI_AA_DRAW_H

#include <exec/types.h>
#include <graphics/rastport.h>
#include <libraries/mui.h>
#include <stdint.h>

#include "map/mui_aa.h"

enum { AA_PLAIN, AA_TC, AA_PAL };
#define AA_MAX_PENS 40

/* Layout frozen, ABI 3 (up-mcc.library UP_DrawSetup checks sizeof): append only. ABI 3 (2026-12-14): tok grew by FIELD. */
typedef struct aa_ctx {
    struct ColorMap* cm;
    struct Screen* scr;
    int backend, kind, font_px;
    int lowcol;            /* I1349: mui_aa_lowcol: 1 = 8 colours or fewer: the dark tokens snap to one pen, so cards and fields get an outline; 2 = 16 to 256 colours: panels only, in a palette pen; 0 = more: panels only, any colour */
    int tc;                /* I685w: 15+ bit screen with an RTG fill library open: direct RGB fills, no pens */
    uint32_t bg_rgb;       /* I685w: what aa_erase fills on tc; the Background token unless the class sets another */
    int aspect_q8;         /* I685e1: pixel height over width x 256 of this object's screen (DrawInfo resolution), 256..512 */
    APTR font;
    int npens;
    uint32_t pen_rgb[AA_MAX_PENS];
    LONG pen[AA_MAX_PENS];
    uint32_t tok[SEL_GUI_TOKEN_COUNT];
    Object* obj;           /* I676c: the owning class object, for the live THEME redraw */
    struct aa_ctx* next;   /* I676c: every set-up context is in one list (aa_setup .. aa_cleanup) */
    int linked;
    struct TextFont* plain; /* I685w run 6: PLAIN backend tone font (diskfont), NULL = the object's MUI font */
    int plain_bold;         /* I685w run 6: PLAIN backend draws the title and heading tones in algorithmic bold */
} aa_ctx;
#ifdef __mc68000__
/* ABI 3 is frozen: up-mcc.library UP_DrawSetup refuses a class built with another size, so a layout change must bump the ABI, not slip through.
 * ABI 2 was 588; the FIELD token (owner 2026-12-14) made it 592, so a class and the library must come from the same release. */
_Static_assert(sizeof(aa_ctx) == 592, "aa_ctx size is frozen (ABI 3); append only and bump the ABI");
#endif

/* Backend, font, and the n colours in rgb[] as held pens. Call from MUIM_Setup after the super class. */
void aa_setup(Object* obj, aa_ctx* c, const uint32_t* rgb, int n);
/* Another font size on top of aa_setup (the title tone, base + 4); the bitmap tier and a failed open keep the base font. */
void aa_set_font_px(aa_ctx* c, int px);
/* I676c (live THEME): every set-up context drops its pens, copies the tokens in force (mui_theme_tokens), and its object redraws;
 * pens are re-obtained lazily by aa_pen at the next draw. Returns how many contexts were refreshed. */
uint32_t aa_retheme_all(void);
/* I685w run 6: the PLAIN backend (no ttengine or no Inter, rig 2) has no scalable font, so aa_set_font_px cannot grow a tone there.
 * This opens the MUI font's family (helvetica when that family has no drawn font of the size) at up_screen_font's size for the tone and
 * draws it bold when asked. On tall pixels only a font that keeps its shape is taken (mui_aa_tone_font_fits), else the MUI font stays,
 * bold. No-op on the antialiased backends, for px <= 0 or when the open fails (the MUI font stays).
 * Call after aa_setup; aa_cleanup closes it. */
void aa_plain_font(aa_ctx* c, Object* obj, int px, int bold);
/* I685w run 6: the font the PLAIN backend draws in for this context (the tone font, else the object's MUI font). */
struct TextFont* aa_plain_textfont(const aa_ctx* c, Object* obj);
/* Releases every held pen and the font reference. Call from MUIM_Cleanup. */
void aa_cleanup(aa_ctx* c);
/* True when obj sits in an open window (between MUIM_Setup and MUIM_Cleanup). _win(obj) alone reads through the render
 * info, which is NULL before the first MUIM_Setup: that read returns whatever lies at address 0, and a redraw on that
 * garbage window crashed the Amiga (I684a, AACycle set before the window opened). Use this before every redraw from
 * OM_SET or an outside call. */
int aa_live(Object* obj);
/* Move the open dropdown popup of obj onto the screen: flipped above obj when it does not fit below, clamped otherwise. */
void aa_pop_fit(Object* obj, Object* popup);
/* Queue set(popup, MUIA_Window_Open, FALSE) on obj's application. For a close from the popup's own MUIA_Window_Activate FALSE notify:
 * OpenMUI sends that notify while the IDCMP_INACTIVEWINDOW message is unreplied and replies it afterwards, so a CloseWindow in
 * between frees the message under it (guest hang / reset loop, up-mcc 71a57ac). Closing a closed window does nothing. */
void aa_pop_push_close(Object* obj, Object* popup);
/* Drop closes queued by aa_pop_push_close: before popup is disposed and before it opens again. MUI 3.8 ignores UnpushMethod. */
void aa_pop_unpush(Object* obj, Object* popup);
/* Before a kept popup window opens again: aa_pop_unpush, then MUIA_Window_Activate = activate. The lost-activation close leaves the
 * attribute FALSE, and MUI opens the window with it, so a reopen without this comes up inactive and an outside click never closes it.
 * Set with MUIA_NoNotify: the Activate FALSE notify (the popup's Deactivated / close) must not run for a window that is not open. */
void aa_pop_reopen(Object* obj, Object* popup, int activate);
/* A popup window opened from inside another popup is inside it, not outside: its window carries MUIA_UserData = the window it was
 * opened from (each UP popup sets it), and aa_pop_holds_active is TRUE when the active window is popup itself or such a nested popup.
 * Every lost-activation (Deactivated) close checks it first: else opening the Colour cycle of the Popimage popup closed the Popimage. */
int aa_pop_holds_active(Object* obj, Object* popup);
/* From a popup's Closed notify: when obj sits in a popup window, a pick / cancel (deact 0) that left no window active gives the activation
 * back to that popup, so an outside click still closes it; a lost activation (deact 1) to a window outside that popup closes it too. */
void aa_pop_child_closed(Object* obj, int deact);
/* Milliseconds from Intuition CurrentTime, the clock of mui_aa_pop_click / mui_aa_pop_closed. */
uint32_t aa_pop_now(void);
/* True when the mouse of im lies in obj AND obj is on screen. A Setup object on a hidden PageMode page keeps its event handler and its
 * old box, so a bare box test lets a click on the visible page open the hidden page's popups. Every HandleEvent hit test goes here. */
struct IntuiMessage;
/* shown: the class's AA_SHOWN_CASES flag. */
int aa_inside(int shown, Object* obj, const struct IntuiMessage* im);
/* D4: the part of the window obj may paint, the intersection of every ancestor's box. Inside a UP-Virtgroup the contents extend past
 * the view; only the virtgroup's own MUIM_Draw clips, so a redraw a child starts itself (hover, OM_SET, timer) or a hit test would reach
 * past the view onto the objects around it. False when obj lies wholly outside. Every class redraw and hit test goes through it. */
int aa_visible(Object* obj, int* x0, int* y0, int* x1, int* y1);
/* MUI_Redraw clipped to aa_visible; skipped when obj is scrolled wholly out of view. Use instead of MUI_Redraw in every class. */
void aa_redraw(Object* obj, ULONG flags);
/* In a class dispatcher: tracks MUIM_Show / MUIM_Hide into d->shown (an int beside aa in the instance data), then falls to the super class. D is the instance data type. */
#define AA_SHOWN_CASES(D) \
    case MUIM_Show: \
    case MUIM_Hide: \
        ((D*)INST_DATA(cl, obj))->shown = (msg->MethodID == MUIM_Show); \
        break;
/* I685w: every fill takes the 0xRRGGBB itself. On a truecolour screen (c->tc) the RGB reaches the screen unchanged through
 * p96RectFill or FillPixelArray; on a palette screen it goes through the nearest held pen. Classes never see a pen. */
/* Palette screens: hold the pen of rgb now, so a later draw cannot find the colour table full. A no-op on truecolour. */
void aa_hold(aa_ctx* c, uint32_t rgb);
LONG aa_nearest_pen(aa_ctx* c, uint32_t rgb);
/* Inclusive rectangle (x0, y0)-(x1, y1). */
void aa_rect(aa_ctx* c, struct RastPort* rp, int x0, int y0, int x1, int y1, uint32_t rgb);
/* Rows with the insets of mui_aa_round_inset; radius 0 is one rectangle. */
void aa_round_fill(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb);
/* The UP-Scroller bar, one struct up_bar op (mcc/up_lib.h UP_DrawBar; src/mui_aasbar.c, the class libraries' shim calls the library). */
struct up_bar;
LONG aa_bar(aa_ctx* c, struct RastPort* rp, struct up_bar* b);
/* aa_round_fill that leaves the hole rectangle (hx, hy, hw, hh) untouched: for a Group subclass that paints after its super call
 * around a child the super already drew. */
void aa_round_fill_holes(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb, const int* holes, int n);
void aa_round_fill_hole(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb, int hx, int hy, int hw, int hh);
/* Only the four corner wedges outside the rounded shape, in rgb: rounds a box whose square face its background already filled. */
void aa_round_corners(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb);
/* One pixel rounded outline, same inset maths. */
void aa_round_frame(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t rgb);
void aa_low_outline(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius); /* I1349: only on a screen of 8 colours or fewer */
/* The edge of a panel with face colour face: aa_low_outline on 8 colours or fewer, on 16 to 256 colours one pixel in the darkest pen
 * that differs from the face, on 15 bits or more one pixel in mui_theme_edge_rgb of the face. */
void aa_panel_edge(aa_ctx* c, struct RastPort* rp, int x, int y, int w, int h, int radius, uint32_t face);
/* Runs of equal nonzero slot in one row of n cells at (x, y); slot_rgb[slot] is the colour (glyph rows). */
void aa_runs(aa_ctx* c, struct RastPort* rp, int x, int y, const unsigned char* slot, int n, const uint32_t* slot_rgb);
/* Baked Lucide icon index icon (map/mui_icons.h) at px x ph, or data's alpha mask when data is not NULL, as runs of a four step ramp from
 * face to ink (I1542: shared by AAButton and the AAList row action strip). */
struct UP_IconData;
void aa_icon(aa_ctx* c, struct RastPort* rp, int icon, const struct UP_IconData* data, int x, int y, int px, int ph, uint32_t face, uint32_t ink);
int aa_icon_ink(int icon, const struct UP_IconData* data, int px, int ph, int* box);
/* Clear the box (x, y, w, h) of obj to its background: bg_rgb on truecolour, MUIM_DrawBackground otherwise. */
void aa_erase(aa_ctx* c, Object* obj, int x, int y, int w, int h);
/* Caption pixel size. */
int aa_text_width(aa_ctx* c, Object* obj, const char* str);
int aa_text_height(aa_ctx* c, Object* obj);
/* Draw str with its top-left at x,y. fg and bg are 0xRRGGBB; an unreadable pair (contrast gate) uses the DrawInfo text pen.
 * AA_TEXT_CENTRE in fg: the TTF is narrower than aa_text_width, so draw it in the middle of that width, not at its left. It sits in the
 * unused byte of fg because UP_DrawText and struct up_text are ABI. */
#define AA_TEXT_CENTRE 0x01000000u
void aa_text(aa_ctx* c, Object* obj, struct RastPort* rp, int x, int y, const char* str, uint32_t fg, uint32_t bg);
/* Process wide: closes ttengine at the last class free. */
void aa_free(void);

#endif
