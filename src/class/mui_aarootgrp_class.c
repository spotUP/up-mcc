/* UP-Rootgrp, UP-Winborder and UP-Slave: the MUI 5 internal class names Rootgrp.mui, Winborder.mui and Slave.mui. MUI documents no
 * attribute or method for them, so each is a plain MUIC_Group subclass under its name: every MUIA_Group_* id and MUIM_Family_*
 * method works, children come as MUIA_Group_Child. One pass-through dispatcher, no instance data, so no class pointer is read in
 * the dispatcher (alias libraries leave the other slots NULL).
 * shortcut: no window-root, border-gadget or slave-window behaviour; add it if an app relies on undocumented internals. */
#include <mcc/up.h>
#include "mui_aa_class.h"

#include <stdint.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>

static struct MUI_CustomClass *g_rootgrp_class, *g_winborder_class, *g_slave_class;

static ULONG __attribute__((used)) aarootgrp_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return DoSuperMethodA(cl, obj, msg);
}

extern ULONG aarootgrp_dispatch(void);
const struct aa_class_desc aarootgrp_class_desc = {MUIC_Group, 0, aarootgrp_dispatch, &g_rootgrp_class};
const struct aa_class_desc aawinborder_class_desc = {MUIC_Group, 0, aarootgrp_dispatch, &g_winborder_class};
const struct aa_class_desc aaslave_class_desc = {MUIC_Group, 0, aarootgrp_dispatch, &g_slave_class};
__asm__(".section .text._aarootgrp_dispatch,\"ax\"\n.even\n.globl _aarootgrp_dispatch\n_aarootgrp_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aarootgrp_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static Object* aarootgrp_make(struct MUI_CustomClass** slot, const struct aa_class_desc* desc, const struct TagItem* tags) {
    if (*slot == NULL) {
        *slot = AA_CLASS_CREATE(desc);
    }
    return *slot != NULL ? NewObjectA((*slot)->mcc_Class, NULL, (struct TagItem*)tags) : NULL;
}

Object* UP_NewRootgrp(const struct TagItem* tags) {
    return aarootgrp_make(&g_rootgrp_class, &aarootgrp_class_desc, tags);
}

Object* UP_NewWinborder(const struct TagItem* tags) {
    return aarootgrp_make(&g_winborder_class, &aawinborder_class_desc, tags);
}

Object* UP_NewSlave(const struct TagItem* tags) {
    return aarootgrp_make(&g_slave_class, &aaslave_class_desc, tags);
}
