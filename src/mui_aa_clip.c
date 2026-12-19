/* aa_visible, aa_redraw, aa_inside, aa_pop_fit, aa_pop_push_close / aa_pop_unpush: clipping and hit tests in MUI geometry only, no draw code. Own file so a class library compiles it
 * itself (MCC_CLIENT_SOURCES) next to lib/classlib_draw_shims.c instead of pulling mui_aa_draw.o, and with it the whole draw layer, from
 * the archive. */
#include "mui_aa_draw.h"
#include "class/mui_aa_class.h" /* MUIM_Application_UnpushMethod */

#include <clib/alib_protos.h>
#include <intuition/intuitionbase.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>

/* Replaces libamiga's SetSuperAttrs (bebbo toolchain, libamiga.a member SetSuperAttrs.o): it hands the hook call the object in a0
 * instead of cl->cl_Super and jumps through *(obj + 8), so every call ran garbage and reset the machine (illegal instruction at
 * 0x0000000A: set(UP-List, UPA_List_Active, 1) via aalist_set, MUI_NewObject(UP-Hyperlink)). Defined here, compiled into every
 * .mcc and the static build, so the archive member is never pulled. */
ULONG SetSuperAttrs(struct IClass* cl, Object* obj, ULONG tag1, ...) {
    struct opSet m = {OM_SET, (struct TagItem*)&tag1, NULL}; /* m68k: the variadic tags lie on the stack as a TagItem array */
    return DoSuperMethodA(cl, obj, (Msg)&m);
}

int aa_visible(Object* obj, int* x0, int* y0, int* x1, int* y1) {
    Object *o = obj, *p = NULL, *win = muiRenderInfo(obj) != NULL ? _win(obj) : NULL;
    int l = _left(obj), t = _top(obj), r = _right(obj), b = _bottom(obj);
    /* start from the object's own box, not -32768..32767: for a window root the loop below never runs, and the width 65536 that
     * aa_redraw passed to MUI_AddClipping (WORD) truncated to 0, an empty clip that dropped every self-redraw (UP-Busy, row 1311) */
    *x0 = l, *y0 = t, *x1 = r, *y1 = b;
    /* a normal child lies inside its parent; only a virtual one sticks out. Stop at the window: the root object's MUIA_Parent is the
     * Window (OpenMUI window.c MUIM_ConnectParent), whose parent is the Application, and neither is an Area: reading _left() of them
     * gave garbage, an empty clip, and aa_redraw dropped every self-redraw of a window root (UP-Busy block never moved, row 1311) */
    while (GetAttr(MUIA_Parent, o, (ULONG*)&p) && p != NULL && p != win) {
        *x0 = _left(p) > *x0 ? _left(p) : *x0;
        *y0 = _top(p) > *y0 ? _top(p) : *y0;
        *x1 = _right(p) < *x1 ? _right(p) : *x1;
        *y1 = _bottom(p) < *y1 ? _bottom(p) : *y1;
        o = p;
        p = NULL;
    }
    return l <= *x1 && r >= *x0 && t <= *y1 && b >= *y0 && *x0 <= *x1 && *y0 <= *y1;
}

void aa_redraw(Object* obj, ULONG flags) {
    int x0, y0, x1, y1;
    APTR clip;
    ULONG root = 0;
    if (aa_live(obj)) {
        GetAttr(MUIA_Window_RootObject, _win(obj), &root);
    }
    if (!aa_live(obj) || (Object*)(uintptr_t)root == obj) {
        /* a window root has no parent to stick out of, and a root UP-Panel also paints the window margin around its box: clipped to
         * the box, a recolour lost the size grip, which lies in that margin */
        MUI_Redraw(obj, flags);
        return;
    }
    if (!aa_visible(obj, &x0, &y0, &x1, &y1)) {
        return; /* scrolled out of the view: the virtgroup repaints it when it comes back */
    }
    clip = MUI_AddClipping(muiRenderInfo(obj), x0, y0, x1 - x0 + 1, y1 - y0 + 1);
    MUI_Redraw(obj, flags);
    MUI_RemoveClipping(muiRenderInfo(obj), clip);
}

int aa_inside(int shown, Object* obj, const struct IntuiMessage* im) {
    int x0, y0, x1, y1;
    return shown && im->MouseX >= _left(obj) && im->MouseX <= _right(obj) && im->MouseY >= _top(obj) && im->MouseY <= _bottom(obj) &&
           aa_visible(obj, &x0, &y0, &x1, &y1) && im->MouseX >= x0 && im->MouseX <= x1 && im->MouseY >= y0 && im->MouseY <= y1;
}

void aa_pop_fit(Object* obj, Object* popup) {
    struct Window *win = _window(obj), *pw = NULL;
    struct Screen* scr = _screen(obj);
    struct RasInfo* ri;
    long x, y, vx = 0, vy = 0, vw, vh;
    GetAttr(MUIA_Window_Window, popup, (ULONG*)&pw);
    if (pw == NULL || win == NULL || scr == NULL) {
        return;
    }
    /* the visible part of the screen, not the whole screen: an oversized (autoscroll) screen shows only DWidth x DHeight
     * from the scroll offset, and a popup clamped to scr->Height still ran off the display bottom (row 1093) */
    vw = scr->Width;
    vh = scr->Height;
    ri = scr->ViewPort.RasInfo;
    if (ri != NULL) {
        vx = ri->RxOffset;
        vy = ri->RyOffset;
    }
    if (scr->ViewPort.DWidth > 0 && scr->ViewPort.DWidth < vw) {
        vw = scr->ViewPort.DWidth;
    }
    if (scr->ViewPort.DHeight > 0 && scr->ViewPort.DHeight < vh) {
        vh = scr->ViewPort.DHeight;
    }
    if (vx < 0 || vx + vw > scr->Width) {
        vx = 0;
    }
    if (vy < 0 || vy + vh > scr->Height) {
        vy = 0;
    }
    /* the size is only known once the window is open, so it opens below obj and moves here; y is asked from the object, not
     * from pw->TopEdge, since WA_AutoAdjust may already have shifted the window onto the button */
    x = mui_aa_pop_fit(pw->LeftEdge, vx + vw, pw->Width, vx, vx + vw);
    y = mui_aa_pop_fit(pw->TopEdge < win->TopEdge + _bottom(obj) ? win->TopEdge + _bottom(obj) + 2 : pw->TopEdge,
                       win->TopEdge + _top(obj) - 2, pw->Height, vy, vy + vh);
    if (x != pw->LeftEdge || y != pw->TopEdge) {
        MoveWindow(pw, x - pw->LeftEdge, y - pw->TopEdge);
    }
}

static Object* aa_pop_app(Object* obj) {
    Object* app = NULL;
    if (aa_live(obj)) {
        GetAttr(MUIA_ApplicationObject, _win(obj), (ULONG*)&app);
    }
    return app;
}

void aa_pop_push_close(Object* obj, Object* popup) {
    Object* app = popup != NULL ? aa_pop_app(obj) : NULL;
    if (app != NULL) {
        DoMethod(app, MUIM_Application_PushMethod, (ULONG)popup, 3, MUIM_Set, MUIA_Window_Open, FALSE);
    }
}

void aa_pop_unpush(Object* obj, Object* popup) {
    Object* app = popup != NULL ? aa_pop_app(obj) : NULL;
    if (app != NULL) {
        DoMethod(app, MUIM_Application_UnpushMethod, (ULONG)popup, 0, 0);
    }
}

uint32_t aa_pop_now(void) {
    ULONG s = 0, m = 0;
    CurrentTime(&s, &m);
    return (uint32_t)(s * 1000UL + m / 1000UL);
}

void aa_pop_reopen(Object* obj, Object* popup, int activate) {
    aa_pop_unpush(obj, popup);
    if (popup != NULL) {
        SetAttrs(popup, MUIA_NoNotify, TRUE, MUIA_Window_Activate, (ULONG)(activate != 0), TAG_DONE);
    }
}

static struct Window* aa_pop_active(void) {
    return ((struct IntuitionBase*)(void*)IntuitionBase)->ActiveWindow; /* a pointer compare only: no LockIBase */
}

/* True when act is the Intuition window of a popup opened from inside popup (MUIA_UserData = popup), or of one nested in that. Only
 * pointers are compared: the UserData of an application's own window is never followed. */
static int aa_pop_tree_has(Object* app, Object* popup, struct Window* act, int depth) {
    struct List* wl = NULL;
    Object *st, *w;
    ULONG u, iw;
    GetAttr(MUIA_Application_WindowList, app, (ULONG*)&wl);
    st = wl != NULL ? (Object*)wl->lh_Head : NULL;
    while (st != NULL && (w = NextObject((APTR)&st)) != NULL) {
        u = 0, iw = 0;
        GetAttr(MUIA_UserData, w, &u);
        if ((Object*)u != popup || w == popup) {
            continue;
        }
        GetAttr(MUIA_Window_Window, w, &iw);
        if ((struct Window*)iw == act || (depth < 4 && aa_pop_tree_has(app, w, act, depth + 1))) {
            return 1;
        }
    }
    return 0;
}

int aa_pop_holds_active(Object* obj, Object* popup) {
    Object* app = popup != NULL ? aa_pop_app(obj) : NULL;
    struct Window *act = aa_pop_active(), *pw = NULL;
    if (app == NULL || act == NULL) {
        return 0;
    }
    GetAttr(MUIA_Window_Window, popup, (ULONG*)&pw);
    return act == pw || aa_pop_tree_has(app, popup, act, 0);
}

void aa_pop_child_closed(Object* obj, int deact) {
    Object* owner = aa_live(obj) ? _win(obj) : NULL;
    struct Window* act = aa_pop_active();
    ULONG u = 0;
    if (owner == NULL || _window(obj) == NULL || !(_window(obj)->Flags & WFLG_BORDERLESS) || !GetAttr(MUIA_UserData, owner, &u) || u == 0) {
        return; /* obj's window is no popup */
    }
    if (!deact && (act == NULL || act == _window(obj))) {
        set(owner, MUIA_Window_Activate, TRUE);
    } else if (deact && !aa_pop_holds_active(obj, owner)) {
        set(owner, MUIA_Window_Activate, FALSE); /* runs the owner popup's own Deactivated: it closes as if it had lost the click itself */
    }
}
