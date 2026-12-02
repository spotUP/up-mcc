/* UP-Listtree and UP-NList. One Group subclass, two dispatchers, in the UP-Dirlist pattern: a UP-List (with its UP-Scroller) shows the
 * rows through a hook, and the group answers the Listtree.mcc or NList.mcc ids itself.
 * UP-Listtree keeps its nodes in one preorder array (a node's subtree is the run of deeper nodes after it) and a second array of the
 * rows shown (closed subtrees left out). A row is the name indented two spaces per level, "+ " for a closed list node, "- " for an
 * open one. A double click or Return on a list node opens or closes it.
 * UP-NList keeps an array of entries: pointers, or AllocVec'd copies under MUIV_NList_ConstructHook_String. A display hook gives the
 * column texts; without one an entry is the STRPTR of column 0. */

#include "mui_aalisttree_class.h"
#include "mui_aa_class.h"
#include "map/up_entries.h"
#include "mui_aaedit.h"

#include <stdint.h>
#include <string.h>

#include <clib/alib_protos.h>
#include <clib/muimaster_protos.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/muimaster.h>
#include <proto/utility.h>

extern struct Library* MUIMasterBase;

enum { AALT_K_TREE, AALT_K_NLIST, AALT_K_NLTREE }; /* NLTREE: the tree, entered through the NListtree id tables */

/* private notify targets: the list's active and picked rows land here first */
#define AALT_Row UP_TAG(UP_CLS_LISTTREE, 0x01)
#define AALT_Pick UP_TAG(UP_CLS_LISTTREE, 0x02)
#define AALT_Title UP_TAG(UP_CLS_LISTTREE, 0x03)
#define AALT_Drop UP_TAG(UP_CLS_LISTTREE, 0x04) /* the list dropped its active row at this window y */
#define NL_KEPT_MAX 72

#define AALT_COLS 5

typedef struct lt_node {
    struct MUIS_Listtree_TreeNode tn; /* first: the pointer the application sees */
    struct lt_node* parent;
    LONG depth;
    STRPTR own; /* a name set by MUIM_Listtree_Rename */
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
    /* NList: the entries live in the inner UP-List (MUI List model on up_entries) */
    LONG nactive, dbl;
    int copy, cols;
    struct Hook* disp; /* DisplayHook (both kinds) */
    STRPTR title;
    int cell;                 /* the tree uses UPA_List_CellHook (DisplayHook, Format or Title given) */
    struct Hook *con, *des;   /* Listtree Construct/DestructHook (copy covers the _String values) */
    ULONG sortv;              /* Listtree SortHook: a Hook* or MUIV_Listtree_SortHook_* */
    LONG ltdbl;               /* MUIA_Listtree_DoubleClick mode */
    int ddsort;               /* MUIA_Listtree_DragDropSort, stored */
    Object* self;             /* the object NListtree hooks get */
    ULONG nlt[17];            /* NListtree attributes kept as given, in nlt_kept order */
    ULONG nlk[NL_KEPT_MAX];   /* NList attributes kept as given, in nl_kept order */
    APTR src;                 /* NList SourceString copies: a chain, the first ULONG of each links the next */
} aalt_data;

/* NListtree attributes UP-NListtree keeps as values (set, get, read by the tree code through nlt_v). */
static const ULONG nlt_kept[] = {
    MUIA_NListtree_CloseHook, MUIA_NListtree_DragDropSort, MUIA_NListtree_DupNodeName, MUIA_NListtree_EmptyNodes,
    MUIA_NListtree_OpenHook, MUIA_NListtree_TreeColumn, MUIA_NListtree_AutoVisible, MUIA_NListtree_FindNameHook,
    MUIA_NListtree_MultiSelect, MUIA_NListtree_MultiTestHook, MUIA_NListtree_CopyToClipHook, MUIA_NListtree_DropType,
    MUIA_NListtree_DropTarget, MUIA_NListtree_DropTargetPos, MUIA_NListtree_FindUserDataHook, MUIA_NListtree_ShowTree,
    MUIA_NListtree_SelectChange,
};
static int nlt_slot(ULONG id) {
    int i;
    for (i = 0; i < (int)(sizeof nlt_kept / sizeof nlt_kept[0]); i++) {
        if (nlt_kept[i] == id) return i;
    }
    return -1;
}
static ULONG nlt_v(const aalt_data* d, ULONG id) { return d->kind == AALT_K_NLTREE ? d->nlt[nlt_slot(id)] : 0; }
/* A hook attribute holding a real hook, not a MUIV_*_ value (those are 0 and small negatives). */
static struct Hook* nlt_hook(const aalt_data* d, ULONG id) {
    LONG v = (LONG)nlt_v(d, id);
    return v > 0 || v < -16 ? (struct Hook*)(uintptr_t)(ULONG)v : NULL;
}

static struct MUI_CustomClass *g_listtree_class, *g_nlist_class, *g_nltree_class;

/* Ask the DisplayHook for one row: object = char* array (array[-1] = row), message = the entry (NULL = title row). */
static unsigned long aalt_call_hook(void* hook, void* object, void* message) {
    return (unsigned long)CallHookPkt((struct Hook*)hook, object, message);
}

/* NListtree DisplayHook: hook = the data, object = the array (array[-1] = row), message = the node (NULL = title row). */
static unsigned long nlt_call_hook(void* hook, void* object, void* message) {
    static STRPTR pre[UP_ENT_DISP_COLS];
    aalt_data* d = hook;
    struct MUIP_NListtree_DisplayMessage m = {MUIA_NListtree_DisplayHook, message, (LONG)(intptr_t)((STRPTR*)object)[-1], object, pre};
    memset(pre, 0, sizeof pre);
    return (unsigned long)CallHookPkt(d->disp, d->self, &m);
}

static const char* aalt_cols(aalt_data* d, LONG row, LONG col, APTR e) {
    int nlt = d->kind == AALT_K_NLTREE;
    const char* s = col < AALT_COLS ? up_ent_disp_col(nlt ? nlt_call_hook : aalt_call_hook, nlt ? (void*)d : (void*)d->disp, row, e, col) : NULL;
    return s != NULL ? s : "";
}

/* ---- Listtree ---- */

static const char* lt_name(const lt_node* x) { return x->tn.tn_Name != NULL ? (const char*)x->tn.tn_Name : ""; }

/* NListtree FindNameHook / FindUserDataHook (id says which): TRUE when key matches node x. The MUIV_ modes compare the name, or the
 * user data as a string, as NListtree's built-in hooks do. */
static int nlt_match(const aalt_data* d, ULONG id, APTR key, const lt_node* x, ULONG flags) {
    int byname = id == MUIA_NListtree_FindNameHook;
    struct Hook* h = nlt_hook(d, id);
    const char *k = key != NULL ? (const char*)key : "", *s = byname ? lt_name(x) : x->tn.tn_User != NULL ? (const char*)x->tn.tn_User : "";
    if (h != NULL) {
        if (byname) {
            struct MUIP_NListtree_FindNameMessage m = {id, (STRPTR)key, x->tn.tn_Name, x->tn.tn_User, flags};
            return CallHookPkt(h, d->self, &m) == 0;
        } else {
            struct MUIP_NListtree_FindUserDataMessage m = {id, key, x->tn.tn_User, x->tn.tn_Name, flags};
            return CallHookPkt(h, d->self, &m) == 0;
        }
    }
    switch ((LONG)nlt_v(d, id)) {
    case MUIV_NListtree_FindNameHook_CaseInsensitive: return Stricmp((CONST_STRPTR)k, (CONST_STRPTR)s) == 0;
    case MUIV_NListtree_FindNameHook_Part: return strncmp(k, s, strlen(k)) == 0;
    case MUIV_NListtree_FindNameHook_PartCaseInsensitive: return Strnicmp((CONST_STRPTR)k, (CONST_STRPTR)s, (LONG)strlen(k)) == 0;
    case MUIV_NListtree_FindNameHook_PointerCompare: return key == (byname ? (APTR)x->tn.tn_Name : x->tn.tn_User);
    default: return strcmp(k, s) == 0; /* CaseSensitive */
    }
}

static APTR lt_construct(aalt_data* d, STRPTR name, APTR u) { /* ConstructHook: (hook, pool NULL, user data) */
    if (d->copy && u != NULL) {
        size_t len = strlen((const char*)u) + 1;
        APTR c = AllocVec((ULONG)len, MEMF_ANY);
        if (c != NULL) memcpy(c, u, len);
        return c;
    }
    if (d->con != NULL && d->kind == AALT_K_NLTREE) {
        struct MUIP_NListtree_ConstructMessage m = {MUIA_NListtree_ConstructHook, name, u, NULL, 0};
        return (APTR)CallHookPkt(d->con, d->self, &m);
    }
    return d->con != NULL ? (APTR)CallHookPkt(d->con, NULL, u) : u;
}

static void lt_unuser(aalt_data* d, lt_node* x) { /* DestructHook: (hook, pool NULL, user data) */
    if (x->tn.tn_User != NULL) {
        if (d->copy) FreeVec(x->tn.tn_User);
        else if (d->des != NULL && d->kind == AALT_K_NLTREE) {
            struct MUIP_NListtree_DestructMessage m = {MUIA_NListtree_DestructHook, x->tn.tn_Name, x->tn.tn_User, NULL, 0};
            CallHookPkt(d->des, d->self, &m);
        } else if (d->des != NULL) CallHookPkt(d->des, NULL, x->tn.tn_User);
    }
    x->tn.tn_User = NULL;
}

/* < 0: x sorts before y. SortHook values: Head/Tail keep insert order, Leaves* order leaves against lists then compare names, else a
 * Hook called as (hook, node1, node2). */
static LONG lt_cmp(const aalt_data* d, lt_node* x, lt_node* y) {
    LONG s = (LONG)d->sortv;
    int lx = (x->tn.tn_Flags & TNF_LIST) != 0, ly = (y->tn.tn_Flags & TNF_LIST) != 0;
    if (s == MUIV_Listtree_SortHook_Head) return -1;
    if (s == MUIV_Listtree_SortHook_Tail) return 1;
    if (s == MUIV_Listtree_SortHook_LeavesTop && lx != ly) return lx ? 1 : -1;
    if (s == MUIV_Listtree_SortHook_LeavesBottom && lx != ly) return lx ? -1 : 1;
    if (s >= MUIV_Listtree_SortHook_LeavesBottom && s <= MUIV_Listtree_SortHook_LeavesTop) return (LONG)Stricmp((CONST_STRPTR)lt_name(x), (CONST_STRPTR)lt_name(y));
    if (d->kind == AALT_K_NLTREE) { /* NListtree CompareHook */
        struct MUIP_NListtree_CompareMessage m = {MUIA_NListtree_CompareHook, &x->tn, &y->tn, 0};
        return (LONG)CallHookPkt((struct Hook*)(uintptr_t)d->sortv, d->self, &m);
    }
    return (LONG)CallHookPkt((struct Hook*)(uintptr_t)d->sortv, x, y);
}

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

/* NListtree MultiSelect: the list's row selection mirrors TNF_SELECTED of the visible nodes; hidden nodes keep their flag */
static int lt_multi(const aalt_data* d) {
    return d->list != NULL && !d->quiet && nlt_v(d, MUIA_NListtree_MultiSelect) != MUIV_NListtree_MultiSelect_None;
}

static void lt_push_sel(aalt_data* d) {
    LONG r;
    if (!lt_multi(d)) return;
    DoMethod(d->list, MUIM_List_Select, (ULONG)MUIV_List_Select_All, MUIV_List_Select_Off, 0);
    for (r = 0; r < d->nvis; r++) {
        if (d->node[d->vis[r]]->tn.tn_Flags & TNF_SELECTED) DoMethod(d->list, MUIM_List_Select, (ULONG)r, MUIV_List_Select_On, 0);
    }
}

/* Read the rows the user selected into TNF_SELECTED: run before any node change, while vis[] still matches the list rows. */
static void lt_pull_sel(aalt_data* d) {
    LONG r, on;
    if (!lt_multi(d)) return;
    for (r = 0; r < d->nvis; r++) {
        lt_node* x = d->node[d->vis[r]];
        on = 0;
        DoMethod(d->list, MUIM_List_Select, (ULONG)r, MUIV_List_Select_Ask, (ULONG)(uintptr_t)&on);
        x->tn.tn_Flags = on ? x->tn.tn_Flags | TNF_SELECTED : x->tn.tn_Flags & (UWORD)~TNF_SELECTED;
    }
}

static void lt_refresh(aalt_data* d) {
    LONG i = 0;
    d->nvis = 0;
    if (aa_grow((void**)&d->vis, &d->viscap, d->nn, sizeof(LONG))) {
        while (i < d->nn) {
            lt_node* x = d->node[i];
            d->vis[d->nvis++] = i;
            i = (x->tn.tn_Flags & TNF_LIST) && !(x->tn.tn_Flags & TNF_OPEN) ? lt_end(d, i) : i + 1;
        }
    }
    if (d->list != NULL && !d->quiet) {
        SetAttrs(d->list, MUIA_NoNotify, TRUE, UPA_List_Count, (ULONG)d->nvis, UPA_List_Active, (ULONG)lt_row_of(d, d->active), TAG_DONE);
    }
    lt_push_sel(d);
}

static const char* lt_text(struct Hook* hook, Object* obj, UP_ListCell* cell) {
    aalt_data* d = (aalt_data*)hook->h_Data;
    lt_node* x;
    size_t k = 0, room = sizeof d->row - 1;
    LONG i, col = d->cell ? cell->col : 0, tc = (LONG)nlt_v(d, MUIA_NListtree_TreeColumn);
    int tree = d->kind != AALT_K_NLTREE || nlt_v(d, MUIA_NListtree_ShowTree);
    const char* s;
    (void)obj;
    if (cell->row < 0) return d->disp != NULL ? aalt_cols(d, -1, col, NULL) : col == 0 && d->title != NULL ? (const char*)d->title : "";
    if (cell->row >= d->nvis) return "";
    x = d->node[d->vis[cell->row]];
    if (d->disp != NULL && col != tc) return aalt_cols(d, cell->row, col, x);
    for (i = 0; tree && i < x->depth && k + 2 <= room; i++) d->row[k++] = ' ', d->row[k++] = ' ';
    if (tree && !(x->tn.tn_Flags & TNF_NOSIGN) && k + 2 <= room) {
        d->row[k++] = (x->tn.tn_Flags & TNF_LIST) ? ((x->tn.tn_Flags & TNF_OPEN) ? '-' : '+') : ' ';
        d->row[k++] = ' ';
    }
    for (s = d->disp != NULL ? aalt_cols(d, cell->row, tc, x) : lt_name(x); *s != '\0' && k < room; s++) d->row[k++] = *s;
    d->row[k] = '\0';
    return d->row;
}

/* Hit test X/Y (window coordinates) against the shown rows through UPM_List_GetRow.
   Returns the row or -1; *where is 1 Above, 2 Below, 3 Onto (middle half of a list node). */
/* The row of the first n whose box holds window X/Y (x < 0: any x), -1 when none; g gets its box. */
static LONG aalt_rowat(aalt_data* d, LONG n, LONG x, LONG y, UP_ListGetRow* g) {
    LONG r;
    for (r = 0; r < n; r++) {
        memset(g, 0, sizeof(*g));
        g->MethodID = UPM_List_GetRow, g->row = r, g->text = d->row, g->cap = (LONG)sizeof(d->row);
        if (DoMethodA(d->list, (Msg)g) && g->h > 0 && y >= g->y && y < g->y + g->h && (x < 0 || (x >= g->x && x < g->x + g->w))) return r;
    }
    return -1;
}

static LONG lt_testpos(aalt_data* d, LONG x, LONG y, ULONG* where) {
    UP_ListGetRow g;
    LONG r = aalt_rowat(d, d->nvis, x, y, &g);
    *where = 0;
    if (r < 0) return -1;
    if (d->node[d->vis[r]]->tn.tn_Flags & TNF_LIST)
        *where = y < g.y + g.h / 4 ? 1 : y >= g.y + g.h - g.h / 4 ? 2 : 3;
    else
        *where = y < g.y + g.h / 2 ? 1 : 2;
    return r;
}

static lt_node* lt_listnode(const aalt_data* d, APTR v) { /* Root (0) or Active (-2): a non-list active node means its parent */
    if (v == NULL) return NULL;
    if ((LONG)(uintptr_t)v == -2) {
        if (d->active == NULL) return NULL;
        return (d->active->tn.tn_Flags & TNF_LIST) ? d->active : d->active->parent;
    }
    return (lt_node*)v;
}

/* Where x goes among the children [a, b): PrevNode Sorted, Head, Tail or the node it follows. */
static LONG lt_pos(const aalt_data* d, lt_node* x, LONG a, LONG b, APTR prev) {
    LONG pos, pi;
    if ((LONG)(uintptr_t)prev == MUIV_Listtree_Insert_PrevNode_Sorted) {
        for (pos = a; pos < b; pos = lt_end(d, pos)) { /* step over the direct children */
            if (lt_cmp(d, x, d->node[pos]) < 0) break;
        }
        return pos;
    }
    if ((LONG)(uintptr_t)prev == MUIV_Listtree_Insert_PrevNode_Head) return a;
    if ((LONG)(uintptr_t)prev == MUIV_Listtree_Insert_PrevNode_Tail) return b;
    pi = lt_index(d, (lt_node*)prev);
    return pi >= a && pi < b ? lt_end(d, pi) : b;
}

/* A new node, not yet in the array: the name copied after the struct, user data through the ConstructHook. */
static lt_node* lt_new(aalt_data* d, const char* name, APTR user, ULONG flags) {
    size_t len = name != NULL ? strlen(name) : 0;
    lt_node* x = AllocVec(sizeof *x + (ULONG)len + 1, MEMF_CLEAR);
    if (x == NULL) return NULL;
    x->tn.tn_Name = (STRPTR)(x + 1);
    if (len > 0) memcpy(x->tn.tn_Name, name, len);
    x->tn.tn_Flags = (UWORD)(flags & (TNF_OPEN | TNF_LIST));
    x->tn.tn_User = lt_construct(d, x->tn.tn_Name, user);
    return x;
}

static ULONG lt_insert(Object* obj, aalt_data* d, struct MUIP_Listtree_Insert* m) {
    lt_node *p = lt_listnode(d, m->ListNode), *x;
    LONG a, b, pos;
    (void)obj;
    if (!lt_kids(d, p, &a, &b) || !aa_grow((void**)&d->node, &d->ncap, d->nn + 1, sizeof(lt_node*))) return 0;
    x = lt_new(d, (const char*)m->Name, m->User, m->Flags);
    if (x == NULL) return 0;
    pos = lt_pos(d, x, a, b, m->PrevNode);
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

static void lt_free(aalt_data* d, lt_node* x) {
    if (x == d->active) d->active = NULL;
    lt_unuser(d, x);
    if (x->own != NULL) FreeVec(x->own);
    FreeVec(x);
}

static void lt_cut(aalt_data* d, LONG a, LONG b) { /* frees nodes [a, b) */
    LONG i;
    for (i = a; i < b; i++) lt_free(d, d->node[i]);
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

/* NListtree Open/CloseHook for list node x. */
static void nlt_openhook(aalt_data* d, lt_node* x, int open) {
    ULONG id = open ? MUIA_NListtree_OpenHook : MUIA_NListtree_CloseHook;
    struct Hook* h = nlt_hook(d, id);
    if (h != NULL && (x->tn.tn_Flags & TNF_LIST)) {
        struct MUIP_NListtree_OpenMessage m = {id, &x->tn};
        CallHookPkt(h, d->self, &m);
    }
}

static ULONG lt_open(aalt_data* d, struct MUIP_Listtree_Remove* m, int open) {
    LONG t = (LONG)(uintptr_t)m->TreeNode, a, b, i;
    lt_node* x;
    if (t == MUIV_Listtree_Open_TreeNode_All) {
        if (!lt_kids(d, lt_listnode(d, m->ListNode), &a, &b)) return 0;
        for (i = a; i < b; i++) {
            if (d->node[i]->tn.tn_Flags & TNF_LIST) {
                d->node[i]->tn.tn_Flags = (UWORD)(open ? d->node[i]->tn.tn_Flags | TNF_OPEN : d->node[i]->tn.tn_Flags & ~TNF_OPEN);
                nlt_openhook(d, d->node[i], open);
            }
        }
    } else {
        x = t == MUIV_Listtree_Open_TreeNode_Active ? d->active : (lt_node*)m->TreeNode;
        if (lt_index(d, x) < 0) return 0;
        nlt_openhook(d, x, open);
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

/* id 0: Listtree FindName (Stricmp); else the NListtree hook attribute that matches (MUIP_NListtree_FindUserData has this layout). */
static ULONG lt_findname(aalt_data* d, struct MUIP_Listtree_FindName* m, ULONG id) {
    const lt_node* p = lt_listnode(d, m->ListNode);
    LONG a, b, i;
    if (!lt_kids(d, p, &a, &b)) return 0;
    for (i = a; i < b; i++) {
        lt_node* x = d->node[i];
        if ((m->Flags & MUIV_Listtree_FindName_Flags_SameLevel) && x->depth != (p != NULL ? p->depth + 1 : 0)) continue;
        if ((m->Flags & MUIV_Listtree_FindName_Flags_Visible) && lt_row_of(d, x) < 0) continue;
        if (id == 0) {
            if (Stricmp((CONST_STRPTR)lt_name(x), (CONST_STRPTR)(m->Name != NULL ? (const char*)m->Name : "")) == 0) return (ULONG)(uintptr_t)x;
            continue;
        }
        /* shortcut: StartNode and Reverse flags are ignored, search runs forward from ListNode; add when an app needs them */
        if ((m->Flags & MUIV_NListtree_FindName_Flag_Selected) && !(x->tn.tn_Flags & TNF_SELECTED)) continue;
        if (nlt_match(d, id, m->Name, x, m->Flags)) {
            if (m->Flags & MUIV_NListtree_FindName_Flag_Activate) d->active = x, lt_refresh(d);
            return (ULONG)(uintptr_t)x;
        }
    }
    return 0;
}

static ULONG lt_rename(aalt_data* d, struct MUIP_Listtree_Rename* m) {
    lt_node* x = (LONG)(uintptr_t)m->TreeNode == MUIV_Listtree_Rename_TreeNode_Active ? d->active : (lt_node*)m->TreeNode;
    if (lt_index(d, x) < 0) return 0;
    if (m->Flags & MUIV_Listtree_Rename_Flags_User) {
        lt_unuser(d, x);
        x->tn.tn_User = lt_construct(d, x->tn.tn_Name, m->NewName);
    } else {
        size_t len = m->NewName != NULL ? strlen((const char*)m->NewName) + 1 : 1;
        STRPTR s = AllocVec((ULONG)len, MEMF_CLEAR);
        if (s == NULL) return 0;
        if (m->NewName != NULL) memcpy(s, m->NewName, len);
        if (x->own != NULL) FreeVec(x->own);
        x->own = x->tn.tn_Name = s;
    }
    if (!(m->Flags & MUIV_Listtree_Rename_Flags_NoRefresh)) lt_refresh(d);
    return (ULONG)(uintptr_t)x;
}

/* Sort the direct children of ListNode with the SortHook; each child moves with its subtree. Stable insertion sort. */
static ULONG lt_sort(aalt_data* d, struct MUIP_Listtree_Sort* m) {
    LONG a, b, i, j, k = 0, n = 0, *st;
    lt_node** tmp;
    if (d->sortv == (ULONG)MUIV_Listtree_SortHook_Head || d->sortv == (ULONG)MUIV_Listtree_SortHook_Tail) return 0;
    if (!lt_kids(d, lt_listnode(d, m->ListNode), &a, &b) || b - a < 2) return 0;
    st = AllocVec((ULONG)(b - a) * sizeof(LONG), MEMF_ANY);
    tmp = AllocVec((ULONG)(b - a) * sizeof(lt_node*), MEMF_ANY);
    if (st != NULL && tmp != NULL) {
        for (i = a; i < b; i = lt_end(d, i)) {
            for (j = n; j > 0 && lt_cmp(d, d->node[i], d->node[st[j - 1]]) < 0; j--) st[j] = st[j - 1];
            st[j] = i, n++;
        }
        for (i = 0; i < n; i++) {
            for (j = st[i]; j < lt_end(d, st[i]); j++) tmp[k++] = d->node[j];
        }
        memcpy(&d->node[a], tmp, (size_t)(b - a) * sizeof(lt_node*));
        lt_refresh(d);
    }
    if (st != NULL) FreeVec(st);
    if (tmp != NULL) FreeVec(tmp);
    return 0;
}

/* ---- NList ---- */

/* NList ids with the same meaning, message layout and MUIV values as the MUI List ids (NList_mcc.h, github.com/amiga-mui/nlist master):
 * the inner UP-List runs its MUI List model, so NList keeps no entries of its own. This table is the NList attribute coverage. */
static const ULONG nl_attrs[][2] = {
    {MUIA_NList_Active, MUIA_List_Active},
    {MUIA_NList_CompareHook, MUIA_List_CompareHook},
    {MUIA_NList_ConstructHook, MUIA_List_ConstructHook},
    {MUIA_NList_DestructHook, MUIA_List_DestructHook},
    {MUIA_NList_DisplayHook, MUIA_List_DisplayHook},
    {MUIA_NList_DragSortable, MUIA_List_DragSortable},
    {MUIA_NList_DropMark, MUIA_List_DropMark},
    {MUIA_NList_Entries, MUIA_List_Entries},
    {MUIA_NList_First, MUIA_List_First},
    {MUIA_NList_Format, MUIA_List_Format},
    {MUIA_NList_InsertPosition, MUIA_List_InsertPosition},
    {MUIA_NList_Pool, MUIA_List_Pool},
    {MUIA_NList_Quiet, MUIA_List_Quiet},
    {MUIA_NList_SourceArray, MUIA_List_SourceArray},
    {MUIA_NList_Title, MUIA_List_Title},
    {MUIA_NList_Visible, MUIA_List_Visible},
    {MUIA_NList_ClickColumn, UPA_List_ClickColumn},
    {MUIA_NList_DefClickColumn, UPA_List_DefClickColumn},
    {MUIA_NList_Prop_Entries, MUIA_List_Entries}, /* scroller units are rows: Prop_DeltaFactor stays 1 */
    {MUIA_NList_Prop_First, MUIA_List_First},
    {MUIA_NList_Prop_Visible, MUIA_List_Visible},
};

/* NList method, MUI List method, message size in ULONGs: the MUI List message is a prefix of the NList one. The NList method coverage. */
static const ULONG nl_methods[][3] = {
    {MUIM_NList_Clear, MUIM_List_Clear, 1},
    {MUIM_NList_Exchange, MUIM_List_Exchange, 3},
    {MUIM_NList_GetEntry, MUIM_List_GetEntry, 3},
    {MUIM_NList_Insert, MUIM_List_Insert, 4},
    {MUIM_NList_InsertSingle, MUIM_List_InsertSingle, 3},
    {MUIM_NList_InsertSingleWrap, MUIM_List_InsertSingle, 3},
    {MUIM_NList_InsertWrap, MUIM_List_Insert, 4}, /* no word wrap: wrapcol, align and flags are dropped */
    {MUIM_NList_Jump, MUIM_List_Jump, 2},
    {MUIM_NList_Move, MUIM_List_Move, 3},
    {MUIM_NList_NextSelected, MUIM_List_NextSelected, 2},
    {MUIM_NList_Redraw, MUIM_List_Redraw, 2},
    {MUIM_NList_Remove, MUIM_List_Remove, 2},
    {MUIM_NList_Select, MUIM_List_Select, 4},
    {MUIM_NList_Sort, MUIM_List_Sort, 1},
};

#define NL_COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* NList attributes UP-NList stores and returns as given, {id, default}: pens, backgrounds, focus keys, horizontal scrolling,
 * pools, clip hooks, import/export and the click details. They do not change how the UP-List draws or behaves. */
static const ULONG nl_kept[][2] = {
    {MUIA_NList_ActiveObjectOnClick, 0},
    {MUIA_NList_AdjustHeight, 0},
    {MUIA_NList_AdjustWidth, 0},
    {MUIA_NList_AutoClip, 0},
    {MUIA_NList_AutoCopyToClip, 0},
    {MUIA_NList_AutoVisible, 0},
    {MUIA_NList_ButtonClick, (ULONG)-1},
    {MUIA_NList_Columns, 0},
    {MUIA_NList_CopyColumnToClipHook, 0},
    {MUIA_NList_CopyEntryToClipHook, 0},
    {MUIA_NList_CursorBackground, 0},
    {MUIA_NList_CursorPen, 0},
    {MUIA_NList_DefaultObjectOnClick, 1},
    {MUIA_NList_DisplayRecall, 0},
    {MUIA_NList_DragColOnly, (ULONG)-1},
    {MUIA_NList_DragSortInsert, 0},
    {MUIA_NList_DragType, 0},
    {MUIA_NList_DropType, 0},
    {MUIA_NList_EntryClick, (ULONG)-1},
    {MUIA_NList_EntryValueDependent, 0},
    {MUIA_NList_Exports, 0},
    {MUIA_NList_ForcePen, 0},
    {MUIA_NList_Horiz_DeltaFactor, 1},
    {MUIA_NList_Horiz_Entries, 0},
    {MUIA_NList_Horiz_First, 0},
    {MUIA_NList_Horiz_Visible, 0},
    {MUIA_NList_IgnoreSpecialChars, 0},
    {MUIA_NList_Imports, 0},
    {MUIA_NList_InactiveBackground, 0},
    {MUIA_NList_InactivePen, 0},
    {MUIA_NList_KeepActive, 0},
    {MUIA_NList_KeyDownFocus, 0},
    {MUIA_NList_KeyLeftFocus, 0},
    {MUIA_NList_KeyRightFocus, 0},
    {MUIA_NList_KeyUpFocus, 0},
    {MUIA_NList_LineHeight, 0},
    {MUIA_NList_ListAltBackground, 0},
    {MUIA_NList_ListBackground, 0},
    {MUIA_NList_ListCompatibility, 0},
    {MUIA_NList_ListPen, 0},
    {MUIA_NList_MinColSortable, 1},
    {MUIA_NList_MinLineHeight, 0},
    {MUIA_NList_MultiClick, 0},
    {MUIA_NList_MultiClickAlone, 0},
    {MUIA_NList_MultiTestHook, 0},
    {MUIA_NList_PoolPuddleSize, 2008},
    {MUIA_NList_PoolThreshSize, 1024},
    {MUIA_NList_PrivateData, 0},
    {MUIA_NList_Prop_DeltaFactor, 1},
    {MUIA_NList_SelectBackground, 0},
    {MUIA_NList_SelectChange, 0},
    {MUIA_NList_SelectPen, 0},
    {MUIA_NList_ShowDropMarks, 1},
    {MUIA_NList_SkipChars, 0},
    {MUIA_NList_SortType, 0},
    {MUIA_NList_StackCheck, 0},
    {MUIA_NList_TabSize, 8},
    {MUIA_NList_TitleBackground, 0},
    {MUIA_NList_TitleMark, 0},
    {MUIA_NList_TitlePen, 0},
    {MUIA_NList_TitleSeparator, 1},
    {MUIA_NList_TypeSelect, 0},
    {MUIA_NList_UnselCurBackground, 0},
    {MUIA_NList_UnselCurPen, 0},
    {MUIA_NList_VertDeltaFactor, 1},
    {MUIA_NList_WordSelectChars, 0},
};
typedef char nl_kept_fits[NL_COUNT(nl_kept) <= NL_KEPT_MAX ? 1 : -1];
static LONG nl_slot(ULONG id) {
    LONG i;
    for (i = 0; i < (LONG)NL_COUNT(nl_kept); i++) {
        if (nl_kept[i][0] == id) return i;
    }
    return -1;
}

/* The MUI List id for an NList id (a MUI List id given to the NList maps to itself), 0 when the list does not take it. */
static ULONG nl_attr(ULONG id) { return up_ent_idmap((const unsigned long*)nl_attrs[0], NL_COUNT(nl_attrs), 2, id, 1); }

/* A copy of tags with ids translated through map (2 words a row, n rows): the rest dropped, or kept with keep; FreeVec it. */
static struct TagItem* aalt_xlat(struct TagItem* tags, const ULONG* map, long rows, int keep) {
    struct TagItem *t, *w = tags, *out;
    ULONG n = 0;
    while (NextTagItem(&w) != NULL) n++;
    out = AllocVec((n + 1) * sizeof *out, MEMF_ANY);
    if (out == NULL) return NULL;
    n = 0, w = tags;
    while ((t = NextTagItem(&w)) != NULL) {
        ULONG id = up_ent_idmap((const unsigned long*)map, rows, 2, t->ti_Tag, !keep);
        if (id != 0 || keep) out[n].ti_Tag = id != 0 ? id : t->ti_Tag, out[n++].ti_Data = t->ti_Data;
    }
    out[n].ti_Tag = TAG_DONE, out[n].ti_Data = 0;
    return out;
}

/* NList tags with no MUI List twin: kept values, the drag type, MakeActive and the source tags. init loads the defaults. */
static void nl_tags(Object* obj, aalt_data* d, struct TagItem* tags, int init) {
    struct TagItem* t;
    LONG i;
    if (init) {
        for (i = 0; i < (LONG)NL_COUNT(nl_kept); i++) d->nlk[i] = nl_kept[i][1];
    }
    while ((t = NextTagItem(&tags)) != NULL) {
        if ((i = nl_slot(t->ti_Tag)) >= 0) d->nlk[i] = t->ti_Data;
        switch (t->ti_Tag) {
        case MUIA_NList_DragType: /* every NList drag type drags at once: UP-List has no border or qualifier drag */
            SetAttrs(d->list, UPA_List_DragType, (ULONG)(t->ti_Data != MUIV_NList_DragType_None ? UPV_List_DragType_Immediate : UPV_List_DragType_None), TAG_DONE);
            break;
        case MUIA_NList_MakeActive: { /* only once in a window */
            Object* win = NULL;
            if (t->ti_Data && GetAttr(MUIA_WindowObject, obj, (ULONG*)&win) && win != NULL) SetAttrs(win, MUIA_Window_ActiveObject, (ULONG)(uintptr_t)d->list, TAG_DONE);
            break;
        }
        case MUIA_NList_SourceString: { /* lines split at newlines; the copy lives until dispose, as the entries may point into it */
            STRPTR src = (STRPTR)t->ti_Data, p;
            ULONG n;
            if (src == NULL) break;
            n = (ULONG)strlen(src) + 1;
            p = AllocVec(n + sizeof(APTR), MEMF_ANY);
            if (p == NULL) break;
            *(APTR*)p = d->src, d->src = p, p += sizeof(APTR);
            memcpy(p, src, n);
            while (p != NULL) {
                STRPTR e = strchr(p, '\n');
                if (e != NULL) *e++ = '\0';
                DoMethod(d->list, MUIM_List_InsertSingle, (ULONG)(uintptr_t)p, (ULONG)MUIV_List_Insert_Bottom);
                p = e;
            }
            break;
        }
        case MUIA_NList_SourceInsert: {
            struct MUIP_NList_InsertWrap* m = (struct MUIP_NList_InsertWrap*)t->ti_Data;
            if (m != NULL) DoMethod(d->list, MUIM_List_Insert, (ULONG)(uintptr_t)m->entries, (ULONG)m->count, (ULONG)m->pos);
            break;
        }
        }
    }
}

static ULONG nlt_move(Object* obj, aalt_data* d, struct MUIP_NListtree_Move* m, int copy);

/* ---- both ---- */

static void aalt_clear(aalt_data* d) {
    if (d->nn > 0) lt_cut(d, 0, d->nn);
    d->active = NULL;
}

static void aalt_tags(Object* obj, struct IClass* cl, aalt_data* d, struct TagItem* tags) {
    struct TagItem *t, *all = tags;
    LONG r;
    while ((t = NextTagItem(&tags)) != NULL) {
        LONG v = (LONG)t->ti_Data;
        switch (t->ti_Tag) {
        case AALT_Row: /* the list's active row moved */
            if (d->kind != AALT_K_NLIST) {
                lt_node* x = v >= 0 && v < d->nvis ? d->node[d->vis[v]] : NULL;
                if (x != d->active) {
                    d->active = x;
                    SetSuperAttrs(cl, obj, MUIA_Listtree_Active, (ULONG)(uintptr_t)x, MUIA_List_Active, (ULONG)v,
                                  d->kind == AALT_K_NLTREE ? MUIA_NListtree_Active : TAG_IGNORE, (ULONG)(uintptr_t)x, TAG_DONE);
                }
            } else { /* the trigger may be a MUIV_List_Active_* value: read the row the list settled on */
                v = -1;
                if (d->list != NULL) GetAttr(MUIA_List_Active, d->list, (ULONG*)&v);
                if (v != d->nactive) {
                    d->nactive = v;
                    /* shortcut: EntryClick and SelectChange follow the active row, not each click; enough for apps that read the row */
                    d->nlk[nl_slot(MUIA_NList_EntryClick)] = (ULONG)v, d->nlk[nl_slot(MUIA_NList_SelectChange)] = TRUE;
                    SetSuperAttrs(cl, obj, MUIA_NList_Active, (ULONG)v, MUIA_List_Active, (ULONG)v, MUIA_NList_EntryClick, (ULONG)v,
                                  MUIA_NList_SelectChange, TRUE, TAG_DONE);
                }
            }
            break;
        case AALT_Drop: /* DragDropSort: the active node goes above, below or into the node at window y */
            if (d->kind != AALT_K_NLIST && d->active != NULL) {
                ULONG w;
                LONG row = lt_testpos(d, -1, v, &w), k;
                lt_node *t = row >= 0 ? d->node[d->vis[row]] : NULL, *q;
                struct MUIP_NListtree_Move m = {MUIM_NListtree_Move, NULL, (APTR)d->active, NULL, NULL, 0};
                for (q = t; q != NULL && q != d->active; q = q->parent) {
                }
                if (t == NULL || q != NULL) break; /* off the rows, or onto itself or its own subtree */
                if (w == 3) {
                    m.NewListNode = (APTR)t, m.NewTreeNode = (APTR)(intptr_t)MUIV_Listtree_Insert_PrevNode_Tail;
                } else if (w == 2) {
                    m.NewListNode = (APTR)t->parent, m.NewTreeNode = (APTR)t;
                } else { /* above t: after its previous sibling, or at the head */
                    m.NewListNode = (APTR)t->parent, m.NewTreeNode = (APTR)(intptr_t)MUIV_Listtree_Insert_PrevNode_Head;
                    for (k = lt_index(d, t) - 1; k >= 0 && d->node[k] != t->parent; k--) {
                        if (d->node[k]->parent == t->parent) {
                            m.NewTreeNode = (APTR)d->node[k];
                            break;
                        }
                    }
                }
                if (m.NewTreeNode == (APTR)d->active) break; /* already there */
                q = (lt_node*)(uintptr_t)nlt_move(obj, d, &m, 0);
                if (q != NULL) SetAttrs(obj, MUIA_Listtree_Active, (ULONG)(uintptr_t)q, TAG_DONE);
            }
            break;
        case AALT_Pick: /* double click or Return */
            if (d->kind != AALT_K_NLIST) {
                int list = d->active != NULL && (d->active->tn.tn_Flags & TNF_LIST);
                if (list && d->ltdbl != MUIV_Listtree_DoubleClick_Off && d->ltdbl != MUIV_Listtree_DoubleClick_NoTrigger) {
                    d->active->tn.tn_Flags ^= TNF_OPEN;
                    lt_refresh(d);
                }
                if (d->ltdbl == MUIV_Listtree_DoubleClick_Off || (d->ltdbl == MUIV_Listtree_DoubleClick_Tree && !list)) {
                    SetSuperAttrs(cl, obj, MUIA_Listview_DoubleClick, TRUE, TAG_DONE);
                } else {
                    SetSuperAttrs(cl, obj, MUIA_Listtree_DoubleClick, (ULONG)d->ltdbl, MUIA_Listview_DoubleClick, TRUE,
                                  d->kind == AALT_K_NLTREE ? MUIA_NListtree_DoubleClick : TAG_IGNORE, (ULONG)(uintptr_t)d->active, TAG_DONE);
                }
            } else {
                d->dbl = v;
                SetSuperAttrs(cl, obj, MUIA_NList_DoubleClick, (ULONG)v, MUIA_Listview_DoubleClick, TRUE, TAG_DONE);
            }
            break;
        case AALT_Title: /* NList title row clicked: v is the column */
            SetSuperAttrs(cl, obj, MUIA_NList_TitleClick, (ULONG)v, TAG_DONE);
            break;
        case MUIA_Listtree_Active:
            if (d->kind != AALT_K_NLIST) {
                lt_node* x = lt_index(d, (lt_node*)t->ti_Data) >= 0 ? (lt_node*)t->ti_Data : NULL;
                d->active = x;
                for (x = x != NULL ? x->parent : NULL; x != NULL; x = x->parent) x->tn.tn_Flags |= TNF_OPEN; /* show it */
                lt_refresh(d);
                /* the NListtree wrapper passed this tag on as MUIA_Listtree_Active: its own id notifies here, as a real set does */
                if (d->kind == AALT_K_NLTREE) {
                    SetSuperAttrs(cl, obj, MUIA_NoNotify, GetTagData(MUIA_NoNotify, FALSE, all), MUIA_NListtree_Active, (ULONG)(uintptr_t)d->active, TAG_DONE);
                }
            }
            break;
        case MUIA_Listtree_DoubleClick:
            d->ltdbl = v;
            break;
        case MUIA_Listtree_SortHook:
            d->sortv = t->ti_Data;
            break;
        case MUIA_Listtree_DragDropSort:
            d->ddsort = v != 0;
            if (d->list != NULL) SetAttrs(d->list, MUIA_List_DragSortable, (ULONG)d->ddsort, TAG_DONE);
            break;
        case MUIA_Listtree_Quiet:
            r = d->quiet;
            d->quiet = v != 0;
            if (r && !d->quiet && d->kind != AALT_K_NLIST) lt_refresh(d);
            break;
        }
    }
}

static ULONG aalt_new(struct IClass* cl, Object* obj, struct opSet* msg, int kind) {
    struct TagItem gt[] = {{MUIA_Group_Horiz, TRUE}, {MUIA_Group_Spacing, 0}, {TAG_MORE, (ULONG)(uintptr_t)msg->ops_AttrList}};
    struct TagItem tl[11];
    struct TagItem* xl = NULL;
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
    d->kind = kind, d->nactive = -1, d->cols = 1, d->self = obj;
    d->hook.h_Entry = (__typeof__(d->hook.h_Entry))(void (*)(void))HookEntry;
    d->hook.h_SubEntry = (__typeof__(d->hook.h_SubEntry))(void (*)(void))lt_text;
    d->hook.h_Data = d;
    {
        int tree = kind != AALT_K_NLIST;
        const char* f = (const char*)GetTagData(tree ? MUIA_Listtree_Format : MUIA_NList_Format, 0, tags);
        ULONG ti = GetTagData(tree ? MUIA_Listtree_Title : MUIA_NList_Title, 0, tags);
        LONG ch = (LONG)GetTagData(tree ? MUIA_Listtree_ConstructHook : MUIA_NList_ConstructHook, 0, tags);
        d->copy = ch == MUIV_NList_ConstructHook_String; /* MUIV_Listtree_ConstructHook_String has the same value */
        d->disp = (struct Hook*)(uintptr_t)GetTagData(tree ? MUIA_Listtree_DisplayHook : MUIA_NList_DisplayHook, 0, tags);
        if (tree) {
            LONG dh = (LONG)GetTagData(MUIA_Listtree_DestructHook, 0, tags);
            d->con = ch != 0 && !d->copy ? (struct Hook*)(uintptr_t)ch : NULL;
            d->des = dh != 0 && dh != MUIV_Listtree_DestructHook_String ? (struct Hook*)(uintptr_t)dh : NULL;
            d->sortv = GetTagData(MUIA_Listtree_SortHook, (ULONG)MUIV_Listtree_SortHook_Tail, tags);
            d->ltdbl = (LONG)GetTagData(MUIA_Listtree_DoubleClick, (ULONG)MUIV_Listtree_DoubleClick_Default, tags);
            d->ddsort = GetTagData(MUIA_Listtree_DragDropSort, FALSE, tags) != 0; /* the list turns sortable at the end of new */
        }
        tl[k].ti_Tag = UPA_List_DoublePick, tl[k++].ti_Data = TRUE;
        if (tree) {
            d->cell = d->disp != NULL || f != NULL || ti != 0;
            tl[k].ti_Tag = d->cell ? UPA_List_CellHook : UPA_List_RowHook, tl[k++].ti_Data = (ULONG)(uintptr_t)&d->hook;
            tl[k].ti_Tag = UPA_List_Count, tl[k++].ti_Data = 0;
            tl[k].ti_Tag = UPA_List_MultiSelect, tl[k++].ti_Data = GetTagData(MUIA_NListtree_MultiSelect, UPV_List_MultiSelect_None, tags);
            for (; f != NULL && *f != '\0'; f++) d->cols += *f == ',' && d->cols < AALT_COLS;
            memset(&cols, 0, sizeof cols);
            cols.n = d->cols;
            for (c = 0; c < d->cols; c++) cols.weight[c] = 100;
            tl[k].ti_Tag = UPA_List_Columns, tl[k++].ti_Data = (ULONG)(uintptr_t)&cols;
            if (ti != 0) {
                d->title = ti != TRUE ? (STRPTR)ti : NULL;
                tl[k].ti_Tag = UPA_List_Title, tl[k++].ti_Data = TRUE;
            }
        } else { /* no row or cell hook: the UP-List runs the MUI List model with the translated NList tags */
            tl[k].ti_Tag = UPA_List_MultiSelect, tl[k++].ti_Data = GetTagData(MUIA_NList_MultiSelect, UPV_List_MultiSelect_None, tags);
            tl[k].ti_Tag = UPA_List_Input, tl[k++].ti_Data = GetTagData(MUIA_NList_Input, TRUE, tags);
            xl = aalt_xlat(tags, nl_attrs[0], NL_COUNT(nl_attrs), 0);
            if (xl == NULL) {
                CoerceMethod(cl, obj, OM_DISPOSE);
                return 0;
            }
        }
    }
#ifdef UP_MCC_LIBRARY
    /* .mcc build: this library holds only its own class slots, so the list and its scroller are made by name */
    {
        Object* sc = MUI_NewObject((char*)"UP-Scroller.mcc", MUIA_Frame, MUIV_Frame_None, TAG_DONE);
        tl[k].ti_Tag = UPA_List_Scroller, tl[k++].ti_Data = (ULONG)(uintptr_t)sc;
        tl[k].ti_Tag = xl != NULL ? TAG_MORE : TAG_DONE, tl[k].ti_Data = (ULONG)(uintptr_t)xl;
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
    tl[k].ti_Tag = xl != NULL ? TAG_MORE : TAG_DONE, tl[k].ti_Data = (ULONG)(uintptr_t)xl;
    group = UP_NewList(tl, &list);
    if (group != NULL) {
        DoMethod(obj, OM_ADDMEMBER, (ULONG)group);
    }
#endif
    if (xl != NULL) FreeVec(xl);
    if (group == NULL) {
        CoerceMethod(cl, obj, OM_DISPOSE);
        return 0;
    }
    d->list = list;
    /* NList: the MUI List model publishes MUIA_List_Active for clicks, keys and inserts alike */
    DoMethod(list, MUIM_Notify, kind != AALT_K_NLIST ? UPA_List_Active : MUIA_List_Active, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Row, MUIV_TriggerValue);
    DoMethod(list, MUIM_Notify, UPA_List_Picked, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Pick, MUIV_TriggerValue);
    if (kind == AALT_K_NLIST) DoMethod(list, MUIM_Notify, UPA_List_TitleClick, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Title, MUIV_TriggerValue);
    if (kind == AALT_K_NLIST) GetAttr(MUIA_List_Active, list, (ULONG*)&d->nactive);
    if (kind == AALT_K_NLIST) nl_tags(obj, d, msg->ops_AttrList, 1);
    if (kind != AALT_K_NLIST) DoMethod(list, MUIM_Notify, UPA_List_DropY, MUIV_EveryTime, (ULONG)obj, 3, MUIM_Set, AALT_Drop, MUIV_TriggerValue);
    if (kind != AALT_K_NLIST && d->ddsort) SetAttrs(list, MUIA_List_DragSortable, TRUE, TAG_DONE);
    return (ULONG)obj;
}

static ULONG aalt_get(struct IClass* cl, Object* obj, struct opGet* msg) {
    aalt_data* d = INST_DATA(cl, obj);
    ULONG* s = msg->opg_Storage;
    if (d->kind != AALT_K_NLIST) {
        switch (msg->opg_AttrID) {
        case MUIA_Listtree_Active: *s = (ULONG)(uintptr_t)d->active; return TRUE;
        case MUIA_Listtree_Quiet: *s = (ULONG)d->quiet; return TRUE;
        case MUIA_Listtree_DragDropSort: *s = (ULONG)d->ddsort; return TRUE;
        case MUIA_Listtree_DoubleClick: *s = (ULONG)d->ltdbl; return TRUE;
        case MUIA_List_Active: *s = (ULONG)lt_row_of(d, d->active); return TRUE;
        case MUIA_List_Entries: *s = (ULONG)d->nvis; return TRUE;
        }
    } else {
        ULONG id = nl_attr(msg->opg_AttrID);
        if (msg->opg_AttrID == MUIA_NList_TitleClick && d->list != NULL) return GetAttr(UPA_List_TitleClick, d->list, s);
        if (msg->opg_AttrID == MUIA_NList_DoubleClick) {
            *s = (ULONG)d->dbl;
            return TRUE;
        }
        if (id != 0 && d->list != NULL) return GetAttr(id, d->list, s);
        if (nl_slot(msg->opg_AttrID) >= 0) {
            *s = d->nlk[nl_slot(msg->opg_AttrID)];
            return TRUE;
        }
    }
    return DoSuperMethodA(cl, obj, (Msg)msg);
}

/* Forward an NList method to the inner UP-List as its MUI List twin. */
/* The index of entry e from index from on, -1 when absent. */
static LONG nl_find(Object* list, APTR e, LONG from) {
    APTR x;
    for (; from >= 0; from++) {
        x = NULL;
        DoMethod(list, MUIM_List_GetEntry, (ULONG)from, (ULONG)(uintptr_t)&x);
        if (x == NULL) return -1;
        if (x == e) return from;
    }
    return -1;
}

/* The display text of the rows pos picks (CopyToClip Active, Selected, Entry or a row), one per line; FreeVec it. NULL when none. */
static char* nl_text(aalt_data* d, LONG pos, APTR entry, LONG* len) {
    LONG n = 0, act = -1, r, on, cap = 0, l;
    char* b = NULL;
    UP_ListGetRow g;
    *len = 0;
    GetAttr(MUIA_List_Entries, d->list, (ULONG*)&n);
    GetAttr(MUIA_List_Active, d->list, (ULONG*)&act);
    if (pos == MUIV_NList_CopyToClip_Entry) pos = nl_find(d->list, entry, 0);
    for (r = 0; r < n; r++) {
        on = 0;
        if (pos == MUIV_NList_CopyToClip_Selected) DoMethod(d->list, MUIM_List_Select, (ULONG)r, (ULONG)MUIV_List_Select_Ask, (ULONG)(uintptr_t)&on);
        if (pos == MUIV_NList_CopyToClip_Active ? r != act : pos == MUIV_NList_CopyToClip_Selected ? !on : pos >= 0 ? r != pos : pos != -3) continue;
        memset(&g, 0, sizeof(g));
        g.MethodID = UPM_List_GetRow, g.row = r, g.text = d->row, g.cap = (LONG)sizeof(d->row);
        if (!DoMethodA(d->list, (Msg)&g)) continue;
        l = (LONG)strlen(d->row);
        if (!aa_grow((void**)&b, &cap, *len + l + 2, 1)) break;
        memcpy(b + *len, d->row, (size_t)l);
        *len += l, b[(*len)++] = '\n', b[*len] = '\0';
    }
    if (b == NULL && pos == MUIV_NList_CopyToClip_Selected) return nl_text(d, MUIV_NList_CopyToClip_Active, NULL, len); /* nothing selected: the active row */
    return b;
}

static ULONG aalt_nlist_method(Object* obj, aalt_data* d, Msg msg, int* done) {
    ULONG i, w[5] = {0};
    LONG pos, act = -1;
    *done = 1;
    if (d->list == NULL) {
        *done = 0;
        return 0;
    }
    switch (msg->MethodID) { /* the NList methods with no MUI List twin, built from the list's own methods */
    case MUIM_NList_GetPos: {
        struct MUIP_NList_GetPos* m = (APTR)msg;
        if (m->pos == NULL) return FALSE;
        *m->pos = nl_find(d->list, m->entry, *m->pos + 1); /* Start is -1, so the search begins at 0 */
        return TRUE;
    }
    case MUIM_NList_SetActive: {
        struct MUIP_NList_SetActive* m = (APTR)msg;
        pos = m->flags & MUIV_NList_SetActive_Entry ? nl_find(d->list, (APTR)(intptr_t)m->pos, 0) : m->pos;
        SetAttrs(d->list, MUIA_List_Active, (ULONG)pos, TAG_DONE);
        return TRUE;
    }
    case MUIM_NList_PrevSelected: { /* the selected row before *pos (Start: from the last row), End when none */
        struct MUIP_NList_PrevSelected* m = (APTR)msg;
        LONG n = 0, on;
        if (m->pos == NULL) return FALSE;
        GetAttr(MUIA_List_Entries, d->list, (ULONG*)&n);
        for (pos = *m->pos == MUIV_NList_PrevSelected_Start || *m->pos > n ? n - 1 : *m->pos - 1; pos >= 0; pos--) {
            on = 0;
            DoMethod(d->list, MUIM_List_Select, (ULONG)pos, (ULONG)MUIV_List_Select_Ask, (ULONG)(uintptr_t)&on);
            if (on) break;
        }
        *m->pos = pos >= 0 ? pos : MUIV_NList_PrevSelected_End;
        return TRUE;
    }
    case MUIM_NList_TestPos: { /* shortcut: column 0 and no character position; NList's MUI_MAXMAX (current mouse) form is not taken */
        struct MUIP_NList_TestPos* m = (APTR)msg;
        struct MUI_NList_TestPos_Result* q = (APTR)m->res;
        UP_ListGetRow g;
        LONG n = 0;
        if (q == NULL) return FALSE;
        GetAttr(MUIA_List_Entries, d->list, (ULONG*)&n);
        pos = aalt_rowat(d, n, m->x, m->y, &g);
        memset(q, 0, sizeof(*q));
        q->entry = pos, q->column = pos >= 0 ? 0 : -1;
        if (pos >= 0) q->flags = m->y < g.y + g.h / 2 ? MUI_NLPR_ABOVE : MUI_NLPR_BELOW, q->xoffset = (WORD)(m->x - g.x), q->yoffset = (WORD)(m->y - g.y - g.h / 2);
        return TRUE;
    }
    case MUIM_NList_GetEntryInfo: { /* no word wrap: every entry is one line */
        struct MUI_NList_GetEntryInfo* q = ((struct MUIP_NList_GetEntryInfo*)msg)->res;
        APTR x = NULL;
        if (q == NULL) return FALSE;
        pos = q->pos == MUIV_NList_GetEntryInfo_Line ? q->line : q->pos;
        if (pos >= 0) DoMethod(d->list, MUIM_List_GetEntry, (ULONG)pos, (ULONG)(uintptr_t)&x);
        q->entry = x, q->entry_pos = q->line = x != NULL ? pos : -1, q->wrapcol = 0, q->charpos = q->charlen = 0;
        return TRUE;
    }
    case MUIM_NList_GetSelectInfo: { /* the selected range; nothing selected: the active row */
        struct MUI_NList_GetSelectInfo* q = ((struct MUIP_NList_GetSelectInfo*)msg)->res;
        LONG n = 0, on;
        if (q == NULL) return FALSE;
        memset(q, 0, sizeof(*q));
        q->start = q->end = q->start_pos = q->end_pos = -1, q->start_column = q->end_column = 0;
        GetAttr(MUIA_List_Entries, d->list, (ULONG*)&n);
        for (pos = 0; pos < n; pos++) {
            on = 0;
            DoMethod(d->list, MUIM_List_Select, (ULONG)pos, (ULONG)MUIV_List_Select_Ask, (ULONG)(uintptr_t)&on);
            if (!on) continue;
            if (q->start < 0) q->start = pos;
            q->end = pos, q->num++;
        }
        GetAttr(MUIA_List_Active, d->list, (ULONG*)&act);
        if (q->num == 0 && act >= 0) q->start = q->end = act, q->num = 1;
        q->vstart = q->start, q->vend = q->end, q->vnum = q->num;
        return TRUE;
    }
    case MUIM_NList_RedrawEntry: {
        pos = nl_find(d->list, ((struct MUIP_NList_RedrawEntry*)msg)->entry, 0);
        if (pos >= 0) DoMethod(d->list, MUIM_List_Redraw, (ULONG)pos);
        return pos >= 0;
    }
    case MUIM_NList_CopyToClip: { /* the display text; shortcut: clipnum and the CopyHook are ignored, unit 0 */
        struct MUIP_NList_CopyToClip* m = (APTR)msg;
        LONG len;
        char* t;
        if (m->pos == MUIV_NList_CopyToClip_String) {
            if (m->entries == NULL) return FALSE;
            aaedit_clip_put((const char*)m->entries, (int)strlen((const char*)m->entries));
            return TRUE;
        }
        t = nl_text(d, m->pos, m->entries, &len);
        if (t == NULL) return FALSE;
        aaedit_clip_put(t, (int)len);
        FreeVec(t);
        return TRUE;
    }
    case MUIM_NList_CopyTo: { /* to a file, or with no filename the text itself in *result (FreeVec it) */
        struct MUIP_NList_CopyTo* m = (APTR)msg;
        LONG len;
        char* t = nl_text(d, m->pos, m->entries, &len);
        BPTR fh;
        if (m->filename == NULL) {
            if (m->result != NULL) *(APTR*)m->result = t;
            else if (t != NULL) FreeVec(t);
            return t != NULL;
        }
        fh = t != NULL ? Open((STRPTR)m->filename, MODE_NEWFILE) : 0;
        if (fh != 0) {
            if (Write(fh, t, len) != len) fh = (Close(fh), 0);
            else Close(fh);
        }
        if (m->result != NULL) *(LONG*)m->result = fh != 0 ? 0 : (LONG)IoErr();
        if (t != NULL) FreeVec(t);
        return fh != 0;
    }
    case MUIM_NList_DoMethod: { /* the method on each picked entry, on the entry, the list or the application */
        struct MUIP_NList_DoMethod* m = (APTR)msg;
        ULONG a[12], *p = (ULONG*)(&m->FollowParams + 1);
        LONG n = 0, on, c = (LONG)m->FollowParams, k;
        Object* dest;
        APTR x;
        if (c < 1 || c > 12) return 0; /* the method id and at most 11 arguments */
        GetAttr(MUIA_List_Entries, d->list, (ULONG*)&n);
        GetAttr(MUIA_List_Active, d->list, (ULONG*)&act);
        for (pos = 0; pos < n; pos++) {
            on = 0;
            if (m->pos == MUIV_NList_DoMethod_Selected) DoMethod(d->list, MUIM_List_Select, (ULONG)pos, (ULONG)MUIV_List_Select_Ask, (ULONG)(uintptr_t)&on);
            if (m->pos == MUIV_NList_DoMethod_Active ? pos != act : m->pos == MUIV_NList_DoMethod_Selected ? !on : m->pos >= 0 ? pos != m->pos : 0) continue;
            x = NULL;
            DoMethod(d->list, MUIM_List_GetEntry, (ULONG)pos, (ULONG)(uintptr_t)&x);
            dest = m->DestObj == (APTR)MUIV_NList_DoMethod_Entry ? (Object*)x : m->DestObj == (APTR)MUIV_NList_DoMethod_Self ? obj : (Object*)m->DestObj;
            if (m->DestObj == (APTR)MUIV_NList_DoMethod_App) dest = NULL, GetAttr(MUIA_ApplicationObject, obj, (ULONG*)&dest);
            for (k = 0; k < c; k++) a[k] = p[k] == (ULONG)MUIV_NList_EntryValue ? (ULONG)(uintptr_t)x : p[k] == (ULONG)MUIV_NList_EntryPosValue ? (ULONG)pos : p[k];
            if (dest != NULL) DoMethodA(dest, (Msg)a);
        }
        return 0;
    }
    case MUIM_NList_ColToColumn: return (ULONG)((struct MUIP_NList_ColToColumn*)msg)->col;    /* columns are never reordered */
    case MUIM_NList_ColumnToCol: return (ULONG)((struct MUIP_NList_ColumnToCol*)msg)->column;
    case MUIM_NList_ColWidth: /* widths come from the Format string; a set is ignored */
    case MUIM_NList_SetColumnCol:
    /* subclass hooks and drawing callbacks NList calls on itself: UP-List draws, so the base versions answer nothing */
    case MUIM_NList_Compare:
    case MUIM_NList_Construct:
    case MUIM_NList_Destruct:
    case MUIM_NList_Display:
    case MUIM_NList_CreateImage: /* no images in NList entries: NULL */
    case MUIM_NList_DeleteImage:
    case MUIM_NList_UseImage:
    case MUIM_NList_ContextMenuBuild:
    case MUIM_NList_DropDraw:
    case MUIM_NList_DropEntryDrawErase:
    case MUIM_NList_DropType:
    case MUIM_NList_GoActive:
    case MUIM_NList_GoInactive:
    case MUIM_NList_QueryBeginning:
    case MUIM_NList_SelectChange:
        return 0;
    case MUIM_NList_ReplaceSingle: {
        struct MUIP_NList_ReplaceSingle* m = (APTR)msg;
        GetAttr(MUIA_List_Active, d->list, (ULONG*)&act);
        pos = m->pos == MUIV_NList_Insert_Active ? act : m->pos;
        APTR x = NULL;
        if (pos >= 0) DoMethod(d->list, MUIM_List_GetEntry, (ULONG)pos, (ULONG)(uintptr_t)&x);
        if (m->entry == NULL || x == NULL) return FALSE; /* no entry at pos */
        DoMethod(d->list, MUIM_List_Remove, (ULONG)pos);
        DoMethod(d->list, MUIM_List_InsertSingle, (ULONG)(uintptr_t)m->entry, (ULONG)pos);
        if (act == pos) SetAttrs(d->list, MUIA_List_Active, (ULONG)act, TAG_DONE);
        return TRUE;
    }
    }
    for (i = 0; i < NL_COUNT(nl_methods); i++) {
        if (nl_methods[i][0] == msg->MethodID) {
            memcpy(w, msg, nl_methods[i][2] * sizeof(ULONG));
            w[0] = nl_methods[i][1];
            return DoMethodA(d->list, (Msg)w);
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
        d->node = NULL, d->vis = NULL;
        while (d->src != NULL) { /* SourceString copies */
            APTR nx = *(APTR*)d->src;
            FreeVec(d->src);
            d->src = nx;
        }
        break;
    case OM_SET:
        d = INST_DATA(cl, obj);
        aalt_tags(obj, cl, d, ((struct opSet*)msg)->ops_AttrList);
        if (kind == AALT_K_NLIST && d->list != NULL) {
            struct TagItem* xl = aalt_xlat(((struct opSet*)msg)->ops_AttrList, nl_attrs[0], NL_COUNT(nl_attrs), 0);
            if (xl != NULL && xl[0].ti_Tag != TAG_DONE) SetAttrsA(d->list, xl);
            if (xl != NULL) FreeVec(xl);
            nl_tags(obj, d, ((struct opSet*)msg)->ops_AttrList, 0);
        }
        break;
    case OM_GET:
        return aalt_get(cl, obj, (struct opGet*)msg);
    }
    d = INST_DATA(cl, obj);
    if (kind != AALT_K_NLIST) {
        switch (msg->MethodID) {
        case MUIM_Listtree_Insert: return lt_insert(obj, d, (struct MUIP_Listtree_Insert*)msg);
        case MUIM_Listtree_Remove: return lt_remove(d, (struct MUIP_Listtree_Remove*)msg);
        case MUIM_Listtree_Open: return lt_open(d, (struct MUIP_Listtree_Remove*)msg, 1);
        case MUIM_Listtree_Close: return lt_open(d, (struct MUIP_Listtree_Remove*)msg, 0);
        case MUIM_Listtree_GetEntry: return lt_getentry(d, (struct MUIP_Listtree_GetEntry*)msg);
        case MUIM_Listtree_FindName: return lt_findname(d, (struct MUIP_Listtree_FindName*)msg, d->kind == AALT_K_NLTREE ? MUIA_NListtree_FindNameHook : 0);
        case MUIM_Listtree_Rename: return lt_rename(d, (struct MUIP_Listtree_Rename*)msg);
        case MUIM_Listtree_Sort: return lt_sort(d, (struct MUIP_Listtree_Sort*)msg);
        case MUIM_Listtree_TestPos: {
            struct MUIP_Listtree_TestPos* m = (struct MUIP_Listtree_TestPos*)msg;
            struct MUIS_Listtree_TestPos_Result* q = (struct MUIS_Listtree_TestPos_Result*)m->Result;
            ULONG w;
            LONG row = lt_testpos(d, m->X, m->Y, &w);
            if (q != NULL) {
                q->tpr_TreeNode = row >= 0 ? (APTR)d->node[d->vis[row]] : NULL;
                q->tpr_Flags = (UWORD)w, q->tpr_ListEntry = row, q->tpr_ListFlags = 0;
            }
            return 0;
        }
        case MUIM_Listtree_SetDropMark: { /* Below marks the gap under the row: UP-List draws the mark above its row */
            struct MUIP_Listtree_SetDropMark* m = (struct MUIP_Listtree_SetDropMark*)msg;
            LONG e = m->Entry < 0 || m->Entry >= d->nvis || m->Values == 0 ? -1 : m->Entry + (m->Values == 2);
            SetAttrs(d->list, MUIA_List_DropMark, (ULONG)e, TAG_DONE);
            return 0;
        }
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

/* ---- NListtree ---- */

/* NListtree ids with the same meaning, message layout and MUIV values as the Listtree ids (NListtree_mcc.h, OpenMUI/Zune nlist): the
 * object runs as UP-Listtree. These tables, ActiveList and Clear are the NListtree coverage; other NListtree ids go to the Group. */
/* ---- NListtree node methods ---- */

#define NLT_INSERTSTRUCT_DUPS (1 << 11) /* MUIV_NListtree_InsertStruct_Flag_AllowDuplicates (nlist private.h) */

/* A node argument of Move, Exchange, Copy: Head (0) or Tail (-1) child of list, Active (-2), else the node itself; NULL for none. */
static lt_node* nlt_node(const aalt_data* d, APTR list, APTR v) {
    LONG t = (LONG)(intptr_t)v, a, b, i, last = -1;
    if (t == -2) return d->active;
    if (t != 0 && t != -1) return lt_index(d, (lt_node*)v) >= 0 ? (lt_node*)v : NULL;
    if (!lt_kids(d, lt_listnode(d, list), &a, &b) || a >= b) return NULL;
    for (i = a; t == -1 && i < b; i = lt_end(d, i)) last = i;
    return d->node[t == 0 ? a : last];
}

/* Puts the n nodes blk (one subtree in preorder, out of the array) among the children of p after prev (Head, Tail, Sorted or a
 * node). The caller has checked p and grown the array. */
static void lt_place(aalt_data* d, lt_node** blk, LONG n, lt_node* p, APTR prev) {
    LONG a, b, pos, j, dd = (p != NULL ? p->depth + 1 : 0) - blk[0]->depth;
    lt_kids(d, p, &a, &b);
    pos = lt_pos(d, blk[0], a, b, prev);
    for (j = 0; j < n; j++) blk[j]->depth += dd;
    blk[0]->parent = p;
    memmove(&d->node[pos + n], &d->node[pos], (size_t)(d->nn - pos) * sizeof(lt_node*));
    memcpy(&d->node[pos], blk, (size_t)n * sizeof(lt_node*));
    d->nn += n;
}

/* KeepStructure: the list nodes from the root down to a are found by name under *p, or made there (user data through the
 * ConstructHook, as InsertStruct does); *p ends on the copy of a. FALSE when a list node cannot be made. */
static int nlt_keep(Object* obj, aalt_data* d, lt_node* a, lt_node** p) {
    lt_node* f;
    if (a == NULL) return 1;
    if (!nlt_keep(obj, d, a->parent, p)) return 0;
    {
        struct MUIP_Listtree_FindName fm = {MUIM_Listtree_FindName, *p, (STRPTR)lt_name(a), MUIV_NListtree_FindName_Flag_SameLevel};
        f = (lt_node*)(uintptr_t)lt_findname(d, &fm, MUIA_NListtree_FindNameHook);
    }
    if (f == NULL) {
        struct MUIP_Listtree_Insert im = {MUIM_Listtree_Insert, (STRPTR)lt_name(a), a->tn.tn_User, *p,
                                          (APTR)(intptr_t)MUIV_Listtree_Insert_PrevNode_Tail, TNF_LIST | (a->tn.tn_Flags & TNF_OPEN)};
        f = (lt_node*)(uintptr_t)lt_insert(obj, d, &im);
    }
    *p = f;
    return f != NULL;
}

/* MUIM_NListtree_Move and _Copy (same layout): the subtree of the old node goes, or a copy of it with user data through the
 * ConstructHook, into the new list; with KeepStructure under its parent path rebuilt there (nlt_keep), at the tail. Returns the
 * moved node or the copy. */
static ULONG nlt_move(Object* obj, aalt_data* d, struct MUIP_NListtree_Move* m, int copy) {
    lt_node *x = nlt_node(d, m->OldListNode, m->OldTreeNode), *p = lt_listnode(d, m->NewListNode), *q, **blk;
    APTR prev = m->NewTreeNode;
    LONG i, n, j, k;
    if (x == NULL || (p != NULL && lt_index(d, p) < 0)) return 0;
    for (q = p; !copy && q != NULL; q = q->parent) {
        if (q == x) return 0; /* into its own subtree */
    }
    if (m->Flags & MUIV_NListtree_Move_Flag_KeepStructure) { /* same bit as Copy_Flag_KeepStructure */
        if (!nlt_keep(obj, d, x->parent, &p)) return 0;
        prev = (APTR)(intptr_t)MUIV_Listtree_Insert_PrevNode_Tail;
    }
    i = lt_index(d, x), n = lt_end(d, i) - i;
    if (!aa_grow((void**)&d->node, &d->ncap, d->nn + (copy ? n : 0), sizeof(lt_node*))) return 0;
    blk = AllocVec((ULONG)n * sizeof *blk, MEMF_ANY);
    if (blk == NULL) return 0;
    for (j = 0; j < n; j++) {
        lt_node* s = d->node[i + j];
        if (!copy) {
            blk[j] = s;
            continue;
        }
        if ((blk[j] = lt_new(d, lt_name(s), s->tn.tn_User, s->tn.tn_Flags)) == NULL) {
            while (j > 0) lt_free(d, blk[--j]);
            FreeVec(blk);
            return 0;
        }
        blk[j]->depth = s->depth;
        for (k = j - 1; j > 0 && d->node[i + k] != s->parent; k--) {
        }
        blk[j]->parent = j > 0 ? blk[k] : NULL;
    }
    if (!copy) {
        memmove(&d->node[i], &d->node[i + n], (size_t)(d->nn - i - n) * sizeof(lt_node*));
        d->nn -= n;
    }
    lt_place(d, blk, n, p, prev);
    x = blk[0];
    FreeVec(blk);
    lt_refresh(d);
    return (ULONG)(uintptr_t)x;
}

/* MUIM_NListtree_Exchange: two nodes, neither inside the other's subtree, swap places with their subtrees. TreeNode2 Up or Down
 * is the sibling before or after node 1. */
static ULONG nlt_exchange(aalt_data* d, struct MUIP_NListtree_Exchange* m) {
    lt_node *x = nlt_node(d, m->ListNode1, m->TreeNode1), *y = NULL, *q, **tmp;
    LONG t2 = (LONG)(intptr_t)m->TreeNode2, a, b, c, e, k, n1, n2, nm, dx;
    if (x == NULL) return 0;
    a = lt_index(d, x), b = lt_end(d, a);
    if (t2 == MUIV_NListtree_Exchange_TreeNode2_Down) y = b < d->nn && d->node[b]->parent == x->parent ? d->node[b] : NULL;
    else if (t2 == MUIV_NListtree_Exchange_TreeNode2_Up) {
        lt_kids(d, x->parent, &c, &e);
        for (k = c; k < a; k = lt_end(d, k)) y = d->node[k];
    } else y = nlt_node(d, m->ListNode2, m->TreeNode2);
    if (y == NULL || y == x) return 0;
    for (q = y->parent; q != NULL; q = q->parent) {
        if (q == x) return 0;
    }
    for (q = x->parent; q != NULL; q = q->parent) {
        if (q == y) return 0;
    }
    c = lt_index(d, y), e = lt_end(d, c);
    if (c < a) { /* x's block first */
        q = x, x = y, y = q;
        k = a, a = c, c = k;
        k = b, b = e, e = k;
    }
    n1 = b - a, nm = c - b, n2 = e - c;
    if ((tmp = AllocVec((ULONG)(e - a) * sizeof *tmp, MEMF_ANY)) == NULL) return 0;
    memcpy(tmp, &d->node[c], (size_t)n2 * sizeof *tmp); /* [x][middle][y] -> [y][middle][x] */
    memcpy(tmp + n2, &d->node[b], (size_t)nm * sizeof *tmp);
    memcpy(tmp + n2 + nm, &d->node[a], (size_t)n1 * sizeof *tmp);
    memcpy(&d->node[a], tmp, (size_t)(e - a) * sizeof *tmp);
    FreeVec(tmp);
    dx = y->depth - x->depth;
    for (k = a; k < a + n2; k++) d->node[k]->depth -= dx;
    for (k = e - n1; k < e; k++) d->node[k]->depth += dx;
    q = x->parent, x->parent = y->parent, y->parent = q;
    lt_refresh(d);
    return 0;
}

/* MUIM_NListtree_InsertStruct: Name is a path split at any Delimiter character; missing list nodes are made on the way (each with
 * User, as NListtree does), the last part is the leaf. Returns the leaf. */
static ULONG nlt_insertstruct(Object* obj, aalt_data* d, struct MUIP_NListtree_InsertStruct* m) {
    const char *s = m->Name != NULL ? (const char*)m->Name : "", *dl = m->Delimiter != NULL ? (const char*)m->Delimiter : "/";
    lt_node* last = NULL;
    char tok[128];
    for (;;) {
        size_t n = strcspn(s, dl), c = n < sizeof tok - 1 ? n : sizeof tok - 1;
        int leaf = s[n] == '\0';
        lt_node* f = NULL;
        memcpy(tok, s, c), tok[c] = '\0';
        if (!(leaf && (m->Flags & NLT_INSERTSTRUCT_DUPS))) {
            struct MUIP_Listtree_FindName fm = {MUIM_Listtree_FindName, last, (STRPTR)tok, MUIV_NListtree_FindName_Flag_SameLevel};
            f = (lt_node*)(uintptr_t)lt_findname(d, &fm, MUIA_NListtree_FindNameHook);
        }
        if (f == NULL) {
            struct MUIP_Listtree_Insert im = {MUIM_Listtree_Insert, (STRPTR)tok, m->User, last, (APTR)(intptr_t)MUIV_Listtree_Insert_PrevNode_Tail,
                                              (m->Flags & ~(ULONG)NLT_INSERTSTRUCT_DUPS) | (leaf ? 0 : TNF_LIST)};
            if ((f = (lt_node*)(uintptr_t)lt_insert(obj, d, &im)) == NULL) return 0;
        }
        last = f;
        if (leaf) break;
        s += n + 1;
    }
    return (ULONG)(uintptr_t)last;
}

/* MUIM_NListtree_CopyToClip: the CopyToClipHook's string, else the node name (shortcut: not every display column; add when an
 * app needs the columns), onto clipboard unit 0. */
static ULONG nlt_copytoclip(aalt_data* d, struct MUIP_NListtree_CopyToClip* m) {
    lt_node* x = (LONG)(intptr_t)m->TreeNode == MUIV_NListtree_CopyToClip_Active ? d->active : nlt_node(d, NULL, m->TreeNode);
    struct Hook* h = nlt_hook(d, MUIA_NListtree_CopyToClipHook);
    const char* s;
    if (x == NULL || m->TreeNode == NULL) return 0;
    if (h != NULL) {
        struct MUIP_NListtree_CopyToClipMessage cm = {MUIA_NListtree_CopyToClipHook, &x->tn, m->Pos, m->Unit};
        s = (const char*)CallHookPkt(h, d->self, &cm);
    } else s = lt_name(x);
    if (s != NULL) aaedit_clip_put(s, (int)strlen(s));
    return 0;
}

/* MultiTestHook: TRUE when node x may be selected (no hook: always). */
static int nlt_multitest(aalt_data* d, lt_node* x, LONG seltype, LONG selflags) {
    struct Hook* h = nlt_hook(d, MUIA_NListtree_MultiTestHook);
    struct MUIP_NListtree_MultiTestMessage mm = {MUIA_NListtree_MultiTestHook, &x->tn, seltype, selflags,
                                                (x->tn.tn_Flags & TNF_SELECTED) ? MUIV_NListtree_Select_On : MUIV_NListtree_Select_Off};
    return h == NULL || CallHookPkt(h, d->self, &mm) != 0;
}

static const ULONG nlt_attrs[][2] = {
    {MUIA_NListtree_DragDropSort, MUIA_Listtree_DragDropSort},
    {MUIA_NListtree_Active, MUIA_Listtree_Active},
    {MUIA_NListtree_CompareHook, MUIA_Listtree_SortHook},
    {MUIA_NListtree_ConstructHook, MUIA_Listtree_ConstructHook},
    {MUIA_NListtree_DestructHook, MUIA_Listtree_DestructHook},
    {MUIA_NListtree_DisplayHook, MUIA_Listtree_DisplayHook},
    {MUIA_NListtree_DoubleClick, MUIA_Listtree_DoubleClick},
    {MUIA_NListtree_Format, MUIA_Listtree_Format},
    {MUIA_NListtree_Quiet, MUIA_Listtree_Quiet},
    {MUIA_NListtree_Title, MUIA_Listtree_Title},
};

/* NListtree method, Listtree method, message size in ULONGs. */
static const ULONG nlt_methods[][3] = {
    {MUIM_NListtree_Close, MUIM_Listtree_Close, 4},
    {MUIM_NListtree_FindName, MUIM_Listtree_FindName, 4},
    {MUIM_NListtree_GetEntry, MUIM_Listtree_GetEntry, 4},
    {MUIM_NListtree_GetNr, MUIM_Listtree_GetNr, 3},
    {MUIM_NListtree_Insert, MUIM_Listtree_Insert, 6},
    {MUIM_NListtree_Open, MUIM_Listtree_Open, 4},
    {MUIM_NListtree_Remove, MUIM_Listtree_Remove, 4},
    {MUIM_NListtree_Rename, MUIM_Listtree_Rename, 4},
    {MUIM_NListtree_Sort, MUIM_Listtree_Sort, 3},
};

static ULONG __attribute__((used)) aanltree_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    ULONG w[6] = {0}, r, i;
    aalt_data* d;
    if ((msg->MethodID >> 8) == 0xfec811UL) lt_pull_sel(INST_DATA(cl, obj)); /* user clicks into TNF_SELECTED before nodes move */
    switch (msg->MethodID) {
    case OM_NEW:
    case OM_SET: { /* the tags with NListtree ids as Listtree ids; the Group's own tags stay */
        struct opSet s = *(struct opSet*)msg;
        struct TagItem* xl = aalt_xlat(s.ops_AttrList, nlt_attrs[0], NL_COUNT(nlt_attrs), 1);
        if (xl == NULL) return 0;
        s.ops_AttrList = xl;
        r = aalt_dispatch_c(cl, obj, (Msg)&s, AALT_K_TREE);
        FreeVec(xl);
        if (r == 0) return 0;
        d = INST_DATA(cl, msg->MethodID == OM_NEW ? (Object*)r : obj);
        if (msg->MethodID == OM_NEW) {
            d->kind = AALT_K_NLTREE;
            d->nlt[nlt_slot(MUIA_NListtree_ShowTree)] = TRUE;
            d->nlt[nlt_slot(MUIA_NListtree_DupNodeName)] = TRUE;
            /* real NListtree sorts with its built-in LeavesBottom CompareHook unless the app passes one */
            if (!FindTagItem(MUIA_NListtree_CompareHook, ((struct opSet*)msg)->ops_AttrList)) d->sortv = (ULONG)MUIV_Listtree_SortHook_LeavesBottom;
        }
        { /* kept NListtree attributes: stored and returned by OM_GET; MultiSelect, DragDropSort and the drop ones are stored only */
            struct TagItem *tl = ((struct opSet*)msg)->ops_AttrList, *t;
            int k;
            while ((t = NextTagItem(&tl)) != NULL) {
                if ((k = nlt_slot(t->ti_Tag)) < 0) continue;
                d->nlt[k] = t->ti_Tag == MUIA_NListtree_ShowTree && (LONG)t->ti_Data == MUIV_NListtree_ShowTree_Toggle ? !d->nlt[k] : t->ti_Data;
                if (t->ti_Tag == MUIA_NListtree_ShowTree || t->ti_Tag == MUIA_NListtree_TreeColumn) lt_refresh(d);
            }
        }
        return r;
    }
    case OM_GET: {
        struct opGet g = *(struct opGet*)msg;
        d = INST_DATA(cl, obj);
        if (g.opg_AttrID == MUIA_NListtree_ActiveList) {
            *g.opg_Storage = (ULONG)(uintptr_t)lt_listnode(d, (APTR)(intptr_t)-2); /* NULL (ActiveList_Off) for the root */
            return TRUE;
        }
        if (nlt_slot(g.opg_AttrID) >= 0) {
            *g.opg_Storage = d->nlt[nlt_slot(g.opg_AttrID)];
            return TRUE;
        }
        g.opg_AttrID = up_ent_idmap((const unsigned long*)nlt_attrs[0], NL_COUNT(nlt_attrs), 2, g.opg_AttrID, 1);
        if (g.opg_AttrID != 0) return aalt_dispatch_c(cl, obj, (Msg)&g, AALT_K_TREE);
        break;
    }
    case MUIM_NListtree_Clear:
        d = INST_DATA(cl, obj);
        aalt_clear(d);
        lt_refresh(d);
        return 0;
    case MUIM_NListtree_FindUserData: /* same layout as Listtree FindName */
        d = INST_DATA(cl, obj);
        return lt_findname(d, (struct MUIP_Listtree_FindName*)msg, MUIA_NListtree_FindUserDataHook);
    case MUIM_NListtree_Redraw:
        lt_refresh(INST_DATA(cl, obj));
        return 0;
    case MUIM_NListtree_Select: { /* selection is TNF_SELECTED, drawn by the list rows under MultiSelect; turning a node on asks
                                   * the MultiTestHook unless Flag_Force; any change sets SelectChange (notify) */
        struct MUIP_NListtree_Select* m = (struct MUIP_NListtree_Select*)msg;
        LONG t = (LONG)(intptr_t)m->TreeNode, st = 0;
        int changed = 0;
        d = INST_DATA(cl, obj);
        for (i = 0; i < (ULONG)d->nn; i++) {
            lt_node* x = d->node[i];
            UWORD was = x->tn.tn_Flags;
            if (t == MUIV_NListtree_Select_Active ? x != d->active : t >= 0 || t < MUIV_NListtree_Select_Visible ? &x->tn != m->TreeNode : 0) continue;
            if (m->SelType == MUIV_NListtree_Select_On || (m->SelType == MUIV_NListtree_Select_Toggle && !(x->tn.tn_Flags & TNF_SELECTED))) {
                if ((m->SelFlags & MUIV_NListtree_Select_Flag_Force) || nlt_multitest(d, x, m->SelType, m->SelFlags)) x->tn.tn_Flags |= TNF_SELECTED;
            } else if (m->SelType != MUIV_NListtree_Select_Ask) x->tn.tn_Flags &= (UWORD)~TNF_SELECTED;
            changed |= was != x->tn.tn_Flags;
            st = (x->tn.tn_Flags & TNF_SELECTED) ? MUIV_NListtree_Select_On : MUIV_NListtree_Select_Off;
        }
        if (m->State != NULL) *m->State = st;
        if (m->SelType != MUIV_NListtree_Select_Ask) lt_push_sel(d);
        if (changed) {
            d->nlt[nlt_slot(MUIA_NListtree_SelectChange)] = TRUE;
            SetSuperAttrs(cl, obj, MUIA_NListtree_SelectChange, TRUE, TAG_DONE);
        }
        return 0;
    }
    case MUIM_NListtree_Move:
    case MUIM_NListtree_Copy:
        return nlt_move(obj, INST_DATA(cl, obj), (struct MUIP_NListtree_Move*)msg, msg->MethodID == MUIM_NListtree_Copy);
    case MUIM_NListtree_Exchange:
        return nlt_exchange(INST_DATA(cl, obj), (struct MUIP_NListtree_Exchange*)msg);
    case MUIM_NListtree_InsertStruct:
        return nlt_insertstruct(obj, INST_DATA(cl, obj), (struct MUIP_NListtree_InsertStruct*)msg);
    case MUIM_NListtree_CopyToClip:
        return nlt_copytoclip(INST_DATA(cl, obj), (struct MUIP_NListtree_CopyToClip*)msg);
    case MUIM_NListtree_NextSelected:
    case MUIM_NListtree_PrevSelected: { /* with no TNF_SELECTED node the active node counts as selected */
        struct MUIS_Listtree_TreeNode** tp = ((struct MUIP_NListtree_NextSelected*)msg)->TreeNode;
        int prev = msg->MethodID == MUIM_NListtree_PrevSelected, any = 0;
        LONG j, from;
        d = INST_DATA(cl, obj);
        for (j = 0; j < d->nn; j++) any |= d->node[j]->tn.tn_Flags & TNF_SELECTED;
        for (from = -1, j = 0; (LONG)(intptr_t)*tp != -1 && j < d->nn; j++) if (&d->node[j]->tn == *tp) from = j;
        if ((LONG)(intptr_t)*tp == -1) from = prev ? d->nn : -1;
        for (j = from + (prev ? -1 : 1); j >= 0 && j < d->nn; j += prev ? -1 : 1) {
            if (any ? (d->node[j]->tn.tn_Flags & TNF_SELECTED) != 0 : d->node[j] == d->active) {
                *tp = &d->node[j]->tn;
                return 0;
            }
        }
        *tp = (struct MUIS_Listtree_TreeNode*)(intptr_t)-1; /* NextSelected_End and PrevSelected_End */
        return 0;
    }
    case MUIM_NListtree_MultiTest: {
        struct MUIP_NListtree_MultiTest* m = (struct MUIP_NListtree_MultiTest*)msg;
        d = INST_DATA(cl, obj);
        return lt_index(d, (lt_node*)m->TreeNode) < 0 || nlt_multitest(d, (lt_node*)m->TreeNode, m->SelType, m->SelFlags);
    }
    case MUIM_NListtree_TestPos: {
        struct MUIP_NListtree_TestPos* m = (struct MUIP_NListtree_TestPos*)msg;
        struct MUI_NListtree_TestPos_Result* q = m->Result;
        ULONG w;
        LONG row;
        d = INST_DATA(cl, obj);
        row = lt_testpos(d, m->X, m->Y, &w);
        if (q != NULL) {
            memset(q, 0, sizeof(*q));
            q->tpr_TreeNode = row >= 0 ? &d->node[d->vis[row]]->tn : NULL;
            q->tpr_Type = (UWORD)w, q->tpr_ListEntry = row, q->tpr_Column = row >= 0 ? 0 : -1;
        }
        return 0;
    }
    case MUIM_NListtree_DropType:
        *((struct MUIP_NListtree_DropType*)msg)->Type = 0; /* MUIV_NListtree_DropType_None */
        return 0;
    case MUIM_NListtree_DropDraw:
    case MUIM_NListtree_Active:
    case MUIM_NListtree_DoubleClick:
    case MUIM_NListtree_Display: /* shortcut: rows draw through lt_text; apps calling it get 0 */
    case MUIM_NListtree_Destruct:
        return 0;
    case MUIM_NListtree_Construct: {
        struct MUIP_NListtree_Construct* m = (struct MUIP_NListtree_Construct*)msg;
        return (ULONG)(uintptr_t)lt_construct(INST_DATA(cl, obj), m->Name, m->UserData);
    }
    case MUIM_NListtree_Compare: {
        struct MUIP_NListtree_Compare* m = (struct MUIP_NListtree_Compare*)msg;
        return (ULONG)lt_cmp(INST_DATA(cl, obj), (lt_node*)m->TreeNode1, (lt_node*)m->TreeNode2); /* tn is lt_node's first member */
    }
    }
    for (i = 0; i < NL_COUNT(nlt_methods); i++) {
        if (nlt_methods[i][0] == msg->MethodID) {
            memcpy(w, msg, nlt_methods[i][2] * sizeof(ULONG));
            w[0] = nlt_methods[i][1];
            return aalt_dispatch_c(cl, obj, (Msg)w, AALT_K_TREE);
        }
    }
    return aalt_dispatch_c(cl, obj, msg, AALT_K_TREE);
}

static ULONG __attribute__((used)) aalisttree_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aalt_dispatch_c(cl, obj, msg, AALT_K_TREE);
}
static ULONG __attribute__((used)) aanlist_dispatch_c(struct IClass* cl, Object* obj, Msg msg) {
    return aalt_dispatch_c(cl, obj, msg, AALT_K_NLIST);
}

extern ULONG aalisttree_dispatch(void);
extern ULONG aanlist_dispatch(void);
extern ULONG aanltree_dispatch(void);
const struct aa_class_desc aalisttree_class_desc = {MUIC_Group, sizeof(aalt_data), aalisttree_dispatch, &g_listtree_class};
const struct aa_class_desc aanlist_class_desc = {MUIC_Group, sizeof(aalt_data), aanlist_dispatch, &g_nlist_class};
const struct aa_class_desc aanltree_class_desc = {MUIC_Group, sizeof(aalt_data), aanltree_dispatch, &g_nltree_class};
__asm__(".section .text._aalisttree_dispatch,\"ax\"\n.even\n.globl _aalisttree_dispatch\n_aalisttree_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aalisttree_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aanlist_dispatch,\"ax\"\n.even\n.globl _aanlist_dispatch\n_aanlist_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aanlist_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n"
        ".section .text._aanltree_dispatch,\"ax\"\n.even\n.globl _aanltree_dispatch\n_aanltree_dispatch:\n"
        "\tmove.l a1,-(sp)\n\tmove.l a2,-(sp)\n\tmove.l a0,-(sp)\n"
        "\tjbsr _aanltree_dispatch_c\n\tlea 12(sp),sp\n\trts\n.text\n");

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

Object* UP_NewNListtree(const struct TagItem* tags) {
    return aalt_make(&g_nltree_class, &aanltree_class_desc, tags);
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
    if (g_nltree_class != NULL) {
        MUI_DeleteCustomClass(g_nltree_class);
        g_nltree_class = NULL;
    }
}
