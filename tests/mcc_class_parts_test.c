/* Source scan for two faults seen on the rig, where the look of MUI's own settings came through a UP class:
 * UP-Balance opened by name drew the prefs frame, as its default was only in UP_NewBalance, which a by-name open never runs;
 * UP-Thebar built its image buttons, labels and drag bar from stock MUI parts.
 * Also: a disabled UP-Thebar got MUI's pattern, and its disabled buttons stayed grey after the bar was enabled, and a selected one lost its selected picture. Usage: mcc_class_parts_test [package root] */
#include <stdio.h>
#include <string.h>

static char buf[300000];

static int load(const char* root, const char* file) {
    char path[1024];
    size_t n;
    FILE* f;
    snprintf(path, sizeof path, "%s%s", root, file);
    f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "FAIL cannot read %s\n", path);
        return 0;
    }
    n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = '\0';
    return 1;
}

int main(int argc, char** argv) {
    static const char* const knows[] = {"panel", "thebar", "text", "image", "btn", "checkmark", "cycle", "dial", "field", "menu", "numeric", "popstring", "radio", "slider"};
    static const char* const stock[] = {"MUIV_Frame_Button", "MUII_ButtonBack", "(char*)MUIC_Text", "MUIC_Rectangle, MUIA_Rectangle_VBar"};
    const char* root = argc > 1 ? argv[1] : MCC_DIR;
    const char *made, *next;
    int bad = 0;
    size_t i;
    if (!load(root, "/src/class/mui_aabalance_class.c")) return 1;
    made = strstr(buf, "static ULONG aabal_new(");
    next = made != NULL ? strstr(made, "\n}\n") : NULL;
    made = made != NULL ? strstr(made, "MUIV_Frame_None") : NULL;
    if (strstr(buf, "case OM_NEW:\n        return aabal_new(") == NULL || made == NULL || next == NULL || made > next) {
        fprintf(stderr, "FAIL UP-Balance: OM_NEW does not default MUIA_Frame to none\n");
        bad = 1;
    }
    if (!load(root, "/src/class/mui_aathebar_class.c")) return 1;
    for (i = 0; i < sizeof stock / sizeof stock[0]; i++) {
        if (strstr(buf, stock[i]) != NULL) {
            fprintf(stderr, "FAIL UP-Thebar: stock MUI part %s\n", stock[i]);
            bad = 1;
        }
    }
    made = strstr(buf, "static ULONG aatb_new(");
    next = made != NULL ? strstr(made, "\n}\n") : NULL;
    made = made != NULL ? strstr(made, "{MUIA_KnowsDisabled, TRUE}") : NULL;
    if (made == NULL || next == NULL || made > next) {
        fprintf(stderr, "FAIL UP-Thebar: the bar itself has no MUIA_KnowsDisabled\n");
        bad = 1;
    }
    made = strstr(buf, "SetAttrs(d->e[i].btn, MUIA_Disabled, FALSE");
    next = strstr(buf, "if (d->e[i].dis) SetAttrs(d->e[i].btn, MUIA_Disabled, TRUE");
    if (made == NULL || next == NULL || made > next) {
        fprintf(stderr, "FAIL UP-Thebar: a button is disabled again without an enable first\n");
        bad = 1;
    }
    made = strstr(buf, "static void aatb_page(");
    next = strstr(buf, "MUIA_Group_ActivePage");
    if (made == NULL || next == NULL || next < made || strstr(next + 1, "MUIA_Group_ActivePage") != NULL) {
        fprintf(stderr, "FAIL UP-Thebar: a button's picture is chosen outside aatb_page, which weighs selected and disabled together\n");
        bad = 1;
    }
    for (i = 0; i < sizeof knows / sizeof knows[0]; i++) { /* these draw their own disabled look: MUI's pattern over it hides it */
        char file[64];
        snprintf(file, sizeof file, "/src/class/mui_aa%s_class.c", knows[i]);
        if (!load(root, file)) return 1;
        if (strstr(buf, "MUIA_KnowsDisabled") == NULL) {
            fprintf(stderr, "FAIL %s: no MUIA_KnowsDisabled\n", file);
            bad = 1;
        }
    }
    return bad;
}
