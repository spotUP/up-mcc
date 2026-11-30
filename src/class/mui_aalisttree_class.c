/* UP-Listtree and UP-NList. One Group subclass, two dispatchers, in the UP-Dirlist pattern: a UP-List (with its UP-Scroller) shows the
 * rows through a hook, and the group answers the Listtree.mcc or NList.mcc ids itself.
 * UP-Listtree keeps its nodes in one preorder array (a node's subtree is the run of deeper nodes after it) and a second array of the
 * rows shown (closed subtrees left out). A row is the name indented two spaces per level, "+ " for a closed list node, "- " for an
 * open one. A double click or Return on a list node opens or closes it.
 * UP-NList keeps an array of entries: pointers, or AllocVec'd copies under MUIV_NList_ConstructHook_String. A display hook gives the
 * column texts; without one an entry is the STRPTR of column 0. */

#include "mui_aalisttree_class.h"
#include "mui_aa_class.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

enum { AALT_K_TREE, AALT_K_NLIST };

/* private notify targets: the list's active and picked rows land here first */
#define AALT_Row UP_TAG(UP_CLS_LISTTREE, 0x01)
#define AALT_Pick UP_TAG(UP_CLS_LISTTREE, 0x02)

#define AALT_COLS 5

typedef struct lt_node {
    struct MUIS_Listtree_TreeNode tn; /* first: the pointer the application sees */
    struct lt_node* parent;
    LONG depth;
} lt_node;

typedef struct aalt_data {
    Object* list;
    int kind, quiet;
    struct Hook hook; /* UPA_List_RowHook (tree) or UPA_List_CellHook (NList); h_Data is this data */
    /* Listtree */
    lt_node** node; /* preorder */
    LONG nn, ncap;
    LONG* vis; /* index into node of each shown row */
    LONG nvis, viscap;
    lt_node* active;
    char row[128];
    /* NList */
    APTR* ent;
    LONG n, cap, nactive, dbl;
    int copy, cols;
    struct Hook* disp;
    STRPTR title;
} aalt_data;

static struct MUI_CustomClass *g_listtree_class, *g_nlist_class;

static int aalt_grow(void** arr, LONG* cap, LONG need, ULONG size) {
    void* p;
    LONG c;
    if (need <= *cap) {
        return 1;
    }
    c = *cap > 0 ? *cap * 2 : 16;
    while (c < need) c *= 2;
    p = AllocVec((ULONG)c * size, MEMF_ANY);
    if (p == NULL) {
        return 0;
    }
    if (*arr != NULL) {
        memcpy(p, *arr, (size_t)*cap * size);
        FreeVec(*arr);
    }
    *arr = p;
    *cap = c;
    return 1;
}

/* ---- Listtree ---- */

static LONG lt_index(const aalt_data* d, const lt_node* x) {
    LONG i;
    for (i = 0; i < d->nn; i++) {
        if (d->node[i] == x) return i;
    }
    return -1;
}

static LONG lt_end(const aalt_data* d, LONG i) { /* one past node i's subtree */
    LONG j = i + 1;
    while (j < d->nn && d->node[j]->depth > d->node[i]->depth) j++;
    return j;
}

/* The range [*a, *b) holding the children of p (NULL = root); FALSE when p is not a node of this tree. */
static int lt_kids(const aalt_data* d, const lt_node* p, LONG* a, LONG* b) {
    LONG i;
    if (p == NULL) {
        *a = 0, *b = d->nn;
        return 1;
    }
    i = lt_index(d, p);
    if (i < 0) return 0;
    *a = i + 1, *b = lt_end(d, i);
    return 1;
}

static LONG lt_row_of(const aalt_data* d, const lt_node* x) {
    LONG r;
    for (r = 0; x != NULL && r < d->nvis; r++) {
        if (d->node[d->vis[r]] == x) return r;
    }
    return -1;
}

static void lt_refresh(aalt_data* d) {
    LONG i = 0;
    d->nvis = 0;
    if (aalt_grow((void**)&d->vis, &d->viscap, d->nn, sizeof(LONG))) {
        while (i < d->nn) {
            lt_node* x = d->node[i];
            d->vis[d->nvis++] = i;
            i = (x->tn.tn_Flags & TNF_LIST) && !(x->tn.tn_Flags & TNF_OPEN) ? lt_end(d, i) : i + 1;
        }
    }
    if (d->list != NULL && !d->quiet) {
        SetAttrs(d->list, MUIA_NoNotify, TRUE, UPA_List_Count, (ULONG)d->nvis, UPA_List_Active, (ULONG)lt_row_of(d, d->active), TAG_DONE);
    }
}

static const char* lt_text(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    aalt_data* d = (aalt_data*)hook->h_Data;
    const lt_node* x;
    size_t k = 0, room = sizeof d->row - 1;
    LONG i;
    const char* s;
    (void)obj;
    if (cell->row < 0 || cell->row >= d->nvis) return "";
    x = d->node[d->vis[cell->row]];
    for (i = 0; i < x->depth && k + 2 <= room; i++) d->row[k++] = ' ', d->row[k++] = ' ';
    if (k + 2 <= room) {
        d->row[k++] = (x->tn.tn_Flags & TNF_LIST) ? ((x->tn.tn_Flags & TNF_OPEN) ? '-' : '+') : ' ';
        d->row[k++] = ' ';
    }
    for (s = x->tn.tn_Name != NULL ? (const char*)x->tn.tn_Name : ""; *s != '\0' && k < room; s++) d->row[k++] = *s;
    d->row[k] = '\0';
    return d->row;
}

static lt_node* lt_listnode(const aalt_data* d, APTR v) { /* Root (0) or Active (-2): a non-list active node means its parent */
    if (v == NULL) return NULL;
    if ((LONG)(uintptr_t)v == -2) {
        if (d->active == NULL) return NULL;
        return (d->active->tn.tn_Flags & TNF_LIST) ? d->active : d->active->parent;
    }
    return (lt_node*)v;
}

static ULONG lt_insert(Object* obj, aalt_data* d, struct MUIP_Listtree_Insert* m) {
    lt_node *p = lt_listnode(d, m->ListNode), *x;
    LONG a, b, pos, pi, len = m->Name != NULL ? (LONG)strlen((const char*)m->Name) : 0;
    (void)obj;
    if (!lt_kids(d, p, &a, &b) || !aalt_grow((void**)&d->node, &d->ncap, d->nn + 1, sizeof(lt_node*))) return 0;
    if ((LONG)(uintptr_t)m->PrevNode == MUIV_Listtree_Insert_PrevNode_Head) {
        pos = a;
    } else if ((LONG)(uintptr_t)m->PrevNode == MUIV_Listtree_Insert_PrevNode_Tail) {
        pos = b;
    } else {
        pi = lt_index(d, (lt_node*)m->PrevNode);
        pos = pi >= a && pi < b ? lt_end(d, pi) : b;
    }
    x = AllocVec(sizeof *x + (ULONG)len + 1, MEMF_CLEAR);
    if (x == NULL) return 0;
    x->tn.tn_Name = (STRPTR)(x + 1);
    if (len > 0) memcpy(x->tn.tn_Name, m->Name, (size_t)len);
    x->tn.tn_Flags = (UWORD)(m->Flags & (TNF_OPEN | TNF_LIST));
    x->tn.tn_User = m->User;
    x->parent = p;
    x->depth = p != NULL ? p->depth + 1 : 0;
    memmove(&d->node[pos + 1], &d->node[pos], (size_t)(d->nn - pos) * sizeof(lt_node*));
    d->node[pos] = x;
    d->nn++;
    if (m->Flags & MUIV_Listtree_Insert_Flags_Active) {
        d->active = x;
    }
    lt_refresh(d);
    return (ULONG)(uintptr_t)x;
}

static void lt_cut(aalt_data* d, LONG a, LONG b) { /* frees nodes [a, b) */
    LONG i;
    for (i = a; i < b; i++) {
        if (d->node[i] == d->active) d->active = NULL;
        FreeVec(d->node[i]);
    }
    memmove(&d->node[a], &d->node[b], (size_t)(d->nn - b) * sizeof(lt_node*));
    d->nn -= b - a;
}

static ULONG lt_remove(aalt_data* d, struct MUIP_Listtree_Remove* m) {
    LONG t = (LONG)(uintptr_t)m->TreeNode, a, b, i;
    if (t == MUIV_Listtree_Remove_TreeNode_All) {
        if (!lt_kids(d, lt_listnode(d, m->ListNode), &a, &b)) return 0;
        lt_cut(d, a, b);
    } else {
        i = lt_index(d, t == MUIV_Listtree_Remove_TreeNode_Active ? d->active : (lt_node*)m->TreeNode);
        if (i < 0) return 0;
        lt_cut(d, i, lt_end(d, i));
    }
    lt_refresh(d);
    return 0;
}

static ULONG lt_open(aalt_data* d, struct MUIP_Listtree_Remove* m, int open) {
    LONG t = (LONG)(uintptr_t)m->TreeNode, a, b, i;
    lt_node* x;
    if (t == MUIV_Listtree_Open_TreeNode_All) {
        if (!lt_kids(d, lt_listnode(d, m->ListNode), &a, &b)) return 0;
        for (i = a; i < b; i++) {
            if (d->node[i]->tn.tn_Flags & TNF_LIST) {
                d->node[i]->tn.tn_Flags = (UWORD)(open ? d->node[i]->tn.tn_Flags | TNF_OPEN : d->node[i]->tn.tn_Flags & ~TNF_OPEN);
            }
        }
    } else {
        x = t == MUIV_Listtree_Open_TreeNode_Active ? d->active : (lt_node*)m->TreeNode;
        if (lt_index(d, x) < 0) return 0;
        if (open) {
            for (; x != NULL; x = x->parent) x->tn.tn_Flags |= TNF_OPEN; /* the node and every parent, so it shows */
        } else if (x->tn.tn_Flags & TNF_LIST) {
            x->tn.tn_Flags &= (UWORD)~TNF_OPEN;
        }
    }
    lt_refresh(d);
    return 0;
}

static ULONG lt_getentry(const aalt_data* d, struct MUIP_Listtree_GetEntry* m) {
    lt_node* x = m->Node == NULL ? NULL : (LONG)(uintptr_t)m->Node == MUIV_Listtree_GetEntry_ListNode_Active ? d->active : (lt_node*)m->Node;
    LONG a, b, i, k = 0, last = -1, pos = m->Position;
    if (pos == MUIV_Listtree_GetEntry_Position_Active) return (ULONG)(uintptr_t)d->active;
    if (pos == MUIV_Listtree_GetEntry_Position_Parent) return x != NULL && lt_index(d, x) >= 0 ? (ULONG)(uintptr_t)x->parent : 0;
    if (pos == MUIV_Listtree_GetEntry_Position_Next || pos == MUIV_Listtree_GetEntry_Position_Previous) {
        if (x == NULL || !lt_kids(d, x->parent, &a, &b)) return 0;
        for (i = a; i < b; i++) { /* walk the siblings */
            if (d->node[i]->depth != x->depth) continue;
            if (d->node[i] == x) {
                if (pos == MUIV_Listtree_GetEntry_Position_Previous) return last >= 0 ? (ULONG)(uintptr_t)d->node[last] : 0;
                k = 1;
            } else if (k) {
                return (ULONG)(uintptr_t)d->node[i];
            }
            last = i;
        }
        return 0;
    }
    /* Head (0), Tail (-1) or the pos'th child of x (NULL = root) */
    if (!lt_kids(d, x, &a, &b)) return 0;
    for (i = a; i < b; i++) {
        if (d->node[i]->depth != (x != NULL ? x->depth + 1 : 0)) continue;
        if (k == pos) return (ULONG)(uintptr_t)d->node[i];
        last = i, k++;
    }
    return pos == MUIV_Listtree_GetEntry_Position_Tail && last >= 0 ? (ULONG)(uintptr_t)d->node[last] : 0;
}

/* ---- NList ---- */

static const char* nl_text(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    aalt_data* d = (aalt_data*)hook->h_Data;
    char* slot[AALT_COLS + 1];
    char** arr = slot + 1;
    APTR e;
    (void)obj;
    if (cell->col < 0 || cell->col >= AALT_COLS || cell->row >= d->n) return "";
    if (cell->row < 0 && d->disp == NULL) return cell->col == 0 && d->title != NULL ? (const char*)d->title : "";
    e = cell->row < 0 ? NULL : d->ent[cell->row];
    if (d->disp == NULL) return cell->col == 0 && e != NULL ? (const char*)e : "";
    memset(slot, 0, sizeof slot);
    slot[0] = (char*)(intptr_t)cell->row; /* array[-1]: the row */
    CallHookPkt(d->disp, arr, e);
    return arr[cell->col] != NULL ? arr[cell->col] : "";
}

static void nl_refresh(aalt_data* d) {
    if (d->nactive >= d->n) d->nactive = d->n - 1;
    if (d->list != NULL && !d->quiet) {
        SetAttrs(d->list, MUIA_NoNotify, TRUE, UPA_List_Count, (ULONG)d->n, UPA_List_Active, (ULONG)d->nactive, TAG_DONE);
    }
}

static int nl_put(aalt_data* d, APTR e, LONG pos) {
    if (e == NULL || !aalt_grow((void**)&d->ent, &d->cap, d->n + 1, sizeof(APTR))) return 0;
    if (d->copy) {
        size_t len = strlen((const char*)e) + 1;
        APTR c = AllocVec((ULONG)len, MEMF_ANY);
        if (c == NULL) return 0;
        memcpy(c, e, len);
        e = c;
    }
    memmove(&d->ent[pos + 1], &d->ent[pos], (size_t)(d->n - pos) * sizeof(APTR));
    d->ent[pos] = e;
    d->n++;
    if (d->nactive >= pos) d->nactive++;
    return 1;
}

static LONG nl_inspos(const aalt_data* d, LONG pos) {
    if (pos == MUIV_NList_Insert_Active) return d->nactive >= 0 ? d->nactive : d->n;
    if (pos < 0 || pos > d->n) return d->n; /* Sorted (no sort hook here) and Bottom */
    return pos;
}

static void nl_drop(aalt_data* d, LONG pos) {
    if (pos < 0 || pos >= d->n) return;
    if (d->copy) FreeVec(d->ent[pos]);
    memmove(&d->ent[pos], &d->ent[pos + 1], (size_t)(d->n - pos - 1) * sizeof(APTR));
    d->n--;
    if (d->nactive > pos || d->nactive >= d->n) d->nactive--;
}

static LONG nl_pos(const aalt_data* d, LONG pos) { /* GetEntry / Exchange / Jump: Active (-1) is the active row */
    return pos == MUIV_NList_GetEntry_Active ? d->nactive : pos;
}

/* ---- both ---- */

static void aalt_clear(aalt_data* d) {
    LONG i;
    for (i = 0; i < d->nn; i++) FreeVec(d->node[i]);
    d->nn = 0, d->active = NULL;
    for (i = 0; d->copy && i < d->n; i++) FreeVec(d->ent[i]);
    d->n = 0, d->nactive = -1;
}

static void aalt_tags(Object* obj, struct IClass* cl, aalt_data* d, struct TagItem* tags) {
    struct TagItem* t;
    LONG r;
    while ((t = NextTagItem(&tags)) != NULL) {
        LONG v = (LONG)t->ti_Data;
        switch (t->ti_Tag) {
        case AALT_Row: /* the list's active row moved */
            if (d->kind == AALT_K_TREE) {
                lt_node* x = v >= 0 && v < d->nvis ? d->node[d->vis[v]] : NULL;
                if (x != d->active) {
                    d->active = x;
                    SetSuperAttrs(cl, obj, MUIA_Listtree_Active, (ULONG)(uintptr_t)x, MUIA_List_Active, (ULONG)v, TAG_DONE);
                }
            } else if (v != d->nactive) {
                d->nactive = v;
                SetSuperAttrs(cl, obj, MUIA_NList_Active, (ULONG)v, MUIA_List_Active, (ULONG)v, TAG_DONE);
            }
            break;
        case AALT_Pick: /* double click or Return */
            if (d->kind == AALT_K_TREE) {
                if (d->active != NULL && (d->active->tn.tn_Flags & TNF_LIST)) {
                    d->active->tn.tn_Flags ^= TNF_OPEN;
                    lt_refresh(d);
                }
                SetSuperAttrs(cl, obj, MUIA_Listview_DoubleClick, TRUE, TAG_DONE);
            } else {
                d->dbl = v;
                SetSuperAttrs(cl, obj, MUIA_NList_DoubleClick, (ULONG)v, MUIA_Listview_DoubleClick, TRUE, TAG_DONE);
            }
            break;
        case MUIA_Listtree_Active:
            if (d->kind == AALT_K_TREE) {
                lt_node* x = lt_index(d, (lt_node*)t->ti_Data) >= 0 ? (lt_node*)t->ti_Data : NULL;
                d->active = x;
                for (x = x != NULL ? x->parent : NULL; x != NULL; x = x->parent) x->tn.tn_Flags |= TNF_OPEN; /* show it */
                lt_refresh(d);
            }
            break;
        case MUIA_NList_Active:
            if (d->kind == AALT_K_NLIST) {
                d->nactive = v >= 0 && v < d->n ? v : -1;
                nl_refresh(d);
            }
            break;
        case MUIA_Listtree_Quiet:
        case MUIA_NList_Quiet:
            r = d->quiet;
            d->quiet = v != 0;
            if (r && !d->quiet) {
                if (d->kind == AALT_K_TREE) lt_refresh(d);
                else nl_refresh(d);
            }
            break;
        }
    }
}

static ULONG aalt_new(struct IClass* cl, Object* obj, struct opSet* msg, int kind) {
    struct TagItem gt[] = {{MUIA_Group_Horiz, TRUE}, {MUIA_Group_Spacing, 0}, {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    struct TagItem tl[10];
    struct TagItem* tags = msg->ops_AttrList;
    struct opSet sup = *msg;
    UP_ListColumns cols;
    aalt_data* d;
    Object *list = NULL, *group;
    int k = 0, c;
    sup.ops_AttrList = gt;
    obj = (Object*)DoSuperMethodA(cl, obj, (Msg)&sup);
    if (obj == NULL) {
        return 0;
    }
    d = INST_DATA(cl, obj);
    memset(d, 0, sizeof *d);
    d->kind = kind, d->nactive = -1, d->cols = 1;
    d->hook.h_Entry = (__typeof__(d->hook.h_Entry))(void (*)(void))HookEntry;
    d->hook.h_SubEntry = (__typeof__(d->hook.h_SubEntry))(void (*)(void))(kind == AALT_K_TREE ? lt_text : nl_text);
    d->hook.h_Data = d;
    tl[k].ti_Tag = kind == AALT_K_TREE ? UPA_List_RowHook : UPA_List_CellHook, tl[k++].ti_Data = (ULONG)(uintptr_t)&d->hook;
    tl[k].ti_Tag = UPA_List_DoublePick, tl[k++].ti_Data = TRUE;
    tl[k].ti_Tag = UPA_List_Count, tl[k++].ti_Data = 0;
    if (kind == AALT_K_NLIST) {
        const char* f = (const char*)GetTagData(MUIA_NList_Format, 0, tags);
        ULONG ti = GetTagData(MUIA_NList_Title, 0, tags);
        d->copy = (LONG)GetTagData(MUIA_NList_ConstructHook, 0, tags) == MUIV_NList_ConstructHook_String;
        d->disp = (struct Hook*)(uintptr_t)GetTagData(MUIA_NList_DisplayHook, 0, tags);
        for (; f != NULL && *f != '\0'; f++) d->cols += *f == ',' && d->cols < AALT_COLS;
        memset(&cols, 0, sizeof cols);
        cols.n = d->cols;
        for (c = 0; c < d->cols; c++) cols.weight[c] = 100;
        tl[k].ti_Tag = UPA_List_Columns, tl[k++].ti_Data = (ULONG)(uintptr_t)&cols;
        if (ti != 0) {
            d->title = ti != TRUE ? (STRPTR)ti : NULL;
            tl[k].ti_Tag = UPA_List_Title, tl[k++].ti_Data = TRUE;
        }
        tl[k].ti_Tag = UPA_List_MultiSelect, tl[k++].ti_Data = GetTagData(MUIA_NList_MultiSelect, UPV_List_MultiSelect_None, tags);
        tl[k].ti_Tag = UPA_List_Input, tl[k++].ti_Data = GetTagData(MUIA_NList_Input, TRUE, tags);
    }
#ifdef UP_MCC_LIBRARY
    /* .mcc build: this library holds only its own class slots, so the list and its scroller are made by name */
    {
        Object* sc = MUI_NewObject((char*)"UP-Scroller.mcc", MUIA_Frame, MUIV_Frame_None, TAG_DONE);
        tl[k].ti_Tag = UPA_List_Scroller, tl[k++].ti_Data = (ULONG)(uintptr_t)sc;
        tl[k].ti_Tag = TAG_DONE, tl[k].ti_Data = 0;
        group = list = sc != NULL ? MUI_NewObjectA((char*)"UP-List.mcc", tl) : NULL;
        if (list == NULL) {
            if (sc != NULL) MUI_DisposeObject(sc);
        } else {
            DoMethod(obj, OM_ADDMEMBER, (ULONG)list);
            DoMethod(obj, OM_ADDMEMBER, (ULONG)sc);
            DoMethod(sc, MUIM_Notify, UPA_Scroller_First, MUIV_EveryTime, (ULONG)list, 3, MUIM_Set, UPA_List_First, MUIV_TriggerValue);
        }
    }
#else
    tl[k].ti_Tag = TAG_DONE, tl[k].ti_Data = 0;
    group = UP_NewList(tl, &list);
    if (group != NULL) {
        DoMethod(obj, OM_ADDMEMBER, (ULONG)group);
    }
#endif
    if (group == NULL) {
        CoerceMethod(cl, obj, OM_DISPOSE);
        return 0;
    }
    d->list = list;
    DoMethod(list, MUIM_Notify, UPA_List_Active, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Row, MUIV_TriggerValue);
    DoMethod(list, MUIM_Notify, UPA_List_Picked, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Pick, MUIV_TriggerValue);
    if (kind == AALT_K_NLIST) {
        APTR* src = (APTR*)(uintptr_t)GetTagData(MUIA_NList_SourceArray, 0, tags);
        for (; src != NULL && *src != NULL; src++) nl_put(d, *src, d->n);
        d->nactive = (LONG)GetTagData(MUIA_NList_Active, (ULONG)MUIV_NList_Active_Off, tags);
        if (d->nactive < -1 || d->nactive >= d->n) d->nactive = -1;
        nl_refresh(d);
    }
    return (ULONG)obj;
}

static ULONG aalt_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aalt_data* d = INST_DATA(cl, obj);
    ULONG* s = msg->opg_Storage;
    if (d->kind == AALT_K_TREE) {
        switch (msg->opg_AttrID) {
        case MUIA_Listtree_Active: *s = (ULONG)(uintptr_t)d->active; return TRUE;
        case MUIA_Listtree_Quiet: *s = (ULONG)d->quiet; return TRUE;
        case MUIA_List_Active: *s = (ULONG)lt_row_of(d, d->active); return TRUE;
        case MUIA_List_Entries: *s = (ULONG)d->nvis; return TRUE;
        }
    } else {
        switch (msg->opg_AttrID) {
        case MUIA_NList_Active:
        case MUIA_List_Active: *s = (ULONG)d->nactive; return TRUE;
        case MUIA_NList_Entries:
        case MUIA_List_Entries: *s = (ULONG)d->n; return TRUE;
        case MUIA_NList_DoubleClick: *s = (ULONG)d->dbl; return TRUE;
        case MUIA_NList_Quiet: *s = (ULONG)d->quiet; return TRUE;
        case MUIA_NList_First: *s = 0; if (d->list != NULL) GetAttr(UPA_List_First, d->list, s); return TRUE;
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

static ULONG aalt_nlist_method(Object* obj, aalt_data* d, Msg msg, int* done) {
    LONG i, p;
    APTR t;
    (void)obj;
    *done = 1;
    switch (msg->MethodID) {
    case MUIM_NList_Clear:
        aalt_clear(d);
        nl_refresh(d);
        return 0;
    case MUIM_NList_Insert: {
        struct MUIP_NList_Insert* m = (struct MUIP_NList_Insert*)msg;
        p = nl_inspos(d, m->pos);
        for (i = 0; m->entries != NULL && (m->count < 0 ? m->entries[i] != NULL : i < m->count); i++) {
            if (nl_put(d, m->entries[i], p)) p++;
        }
        nl_refresh(d);
        return 0;
    }
    case MUIM_NList_InsertSingle: {
        struct MUIP_NList_InsertSingle* m = (struct MUIP_NList_InsertSingle*)msg;
        nl_put(d, m->entry, nl_inspos(d, m->pos));
        nl_refresh(d);
        return 0;
    }
    case MUIM_NList_Remove: {
        LONG pos = ((struct MUIP_NList_Remove*)msg)->pos;
        nl_drop(d, pos == MUIV_NList_Remove_Active ? d->nactive : pos == MUIV_NList_Remove_Last ? d->n - 1 : pos);
        nl_refresh(d);
        return 0;
    }
    case MUIM_NList_GetEntry: {
        struct MUIP_NList_GetEntry* m = (struct MUIP_NList_GetEntry*)msg;
        p = nl_pos(d, m->pos);
        *m->entry = p >= 0 && p < d->n ? d->ent[p] : NULL;
        return (ULONG)(uintptr_t)*m->entry;
    }
    case MUIM_NList_Exchange: { /* layout unverified: pos1, pos2 */
        LONG a = nl_pos(d, ((LONG*)msg)[1]), b = nl_pos(d, ((LONG*)msg)[2]);
        if (a >= 0 && a < d->n && b >= 0 && b < d->n) {
            t = d->ent[a], d->ent[a] = d->ent[b], d->ent[b] = t;
            nl_refresh(d);
        }
        return 0;
    }
    case MUIM_NList_Jump: /* layout unverified: pos */
        p = nl_pos(d, ((LONG*)msg)[1]);
        if (d->list != NULL && p >= 0 && p < d->n) SetAttrs(d->list, UPA_List_First, (ULONG)p, TAG_DONE);
        return 0;
    case MUIM_NList_Redraw:
        nl_refresh(d);
        return 0;
    case MUIM_NList_Select: { /* layout unverified: as MUIM_List_Select, forwarded to the UP-List */
        UP_ListSelect m = *(UP_ListSelect*)msg;
        m.MethodID = UPM_List_Select;
        return d->list != NULL ? DoMethodA(d->list, (Msg)&m) : 0;
    }
    case MUIM_NList_NextSelected: { /* layout unverified: as MUIM_List_NextSelected */
        UP_ListNextSelected m = *(UP_ListNextSelected*)msg;
        m.MethodID = UPM_List_NextSelected;
        return d->list != NULL ? DoMethodA(d->list, (Msg)&m) : 0;
    }
    }
    *done = 0;
    return 0;
}

static ULONG aalt_dispatch_c(struct IClass* cl, Object* obj, Msg msg, int kind) {
    aalt_data* d;
    ULONG r;
    int done;
    switch (msg->MethodID) {
    case OM_NEW:
        return aalt_new(cl, obj, (struct opSet*)msg, kind);
    case OM_DISPOSE:
        d = INST_DATA(cl, obj);
        aalt_clear(d);
        if (d->node != NULL) FreeVec(d->node);
        if (d->vis != NULL) FreeVec(d->vis);
        if (d->ent != NULL) FreeVec(d->ent);
        d->node = NULL, d->vis = NULL, d->ent = NULL;
        break;
    case OM_SET:
        aalt_tags(obj, cl, INST_DATA(cl, obj), ((struct opSet*)msg)->ops_AttrList);
        break;
    case OM_GET:
        return aalt_get(cl, obj, (struct opGet*)msg);
    }
    d = INST_DATA(cl, obj);
    if (kind == AALT_K_TREE) {
        switch (msg->MethodID) {
        case MUIM_Listtree_Insert: return lt_insert(obj, d, (struct MUIP_Listtree_Insert*)msg);
        case MUIM_Listtree_Remove: return lt_remove(d, (struct MUIP_Listtree_Remove*)msg);
        case MUIM_Listtree_Open: return lt_open(d, (struct MUIP_Listtree_Remove*)msg, 1);
        case MUIM_Listtree_Close: return lt_open(d, (struct MUIP_Listtree_Remove*)msg, 0);
        case MUIM_Listtree_GetEntry: return lt_getentry(d, (struct MUIP_Listtree_GetEntry*)msg);
        case MUIM_Listtree_GetNr: {
            struct MUIP_Listtree_GetNr* m = (struct MUIP_Listtree_GetNr*)msg;
            return (ULONG)lt_row_of(d, (LONG)(uintptr_t)m->TreeNode == -2 ? d->active : (lt_node*)m->TreeNode);
        }
        }
    } else if (msg->MethodID != OM_DISPOSE && msg->MethodID != OM_SET) {
        r = aalt_nlist_method(obj, d, msg, &done);
        if (done) return r;
    }
    return DoSuperMethodA(cl, obj, msg);
}

static ULONG __attribute__((used)) aalisttree_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aalt_dispatch_c(cl, obj, msg, AALT_K_TREE);
}
static ULONG __attribute__((used)) aanlist_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aalt_dispatch_c(cl, obj, msg, AALT_K_NLIST);
}

extern ULONG aalisttree_dispatch(void);
extern ULONG aanlist_dispatch(void);
const struct aa_class_desc aalisttree_class_desc = {MUIC_Group, sizeof(aalt_data), aalisttree_dispatch, &g_listtree_class};
const struct aa_class_desc aanlist_class_desc = {MUIC_Group, sizeof(aalt_data), aanlist_dispatch, &g_nlist_class};
__asm__(".section .text._aalisttree_dispatch,\"ax\"\n.even\n.globl _aalisttree_dispatch\n_aalisttree_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aalisttree_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aanlist_dispatch,\"ax\"\n.even\n.globl _aanlist_dispatch\n_aanlist_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aanlist_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

static Object* aalt_make(struct MUI_CustomClass** slot, const struct aa_class_desc* desc, const struct TagItem* tags) {
    if (*slot == NULL) {
        *slot = AA_CLASS_CREATE(desc);
    }
    if (*slot == NULL) {
        return NULL;
    }
    return NewObjectA((*slot)->mcc_Class, NULL, (struct TagItem*)tags);
}

Object* UP_NewListtree(const struct TagItem* tags) {
    return aalt_make(&g_listtree_class, &aalisttree_class_desc, tags);
}

Object* UP_NewNList(const struct TagItem* tags) {
    return aalt_make(&g_nlist_class, &aanlist_class_desc, tags);
}

void mui_aalisttree_class_free(void) {
    if (g_listtree_class != NULL) {
        MUI_DeleteCustomClass(g_listtree_class);
        g_listtree_class = NULL;
    }
    if (g_nlist_class != NULL) {
        MUI_DeleteCustomClass(g_nlist_class);
        g_nlist_class = NULL;
    }
}
