/* UP-Flexgroup flow packing (see up_flex.h) */
#include "up_flex.h"

void up_flex_begin(up_flex* f, int W, int sp) {
    f->W = W > 0 ? W : 0x7fffffff, f->sp = sp, f->x = f->y = f->rowh = f->n = 0;
}

void up_flex_place(up_flex* f, int minw, int defw, int h, int* x, int* y, int* w) {
    int cw = defw < f->W ? defw : f->W;
    cw = cw < minw ? minw : cw;
    if (f->x > 0 && f->x + cw > f->W) {
        f->x = 0, f->y += f->rowh + f->sp, f->rowh = 0;
    }
    if (x != 0) *x = f->x;
    if (y != 0) *y = f->y;
    if (w != 0) *w = cw;
    f->x += cw + f->sp;
    f->rowh = h > f->rowh ? h : f->rowh;
    f->n++;
}

int up_flex_height(const up_flex* f) {
    return f->n > 0 ? f->y + f->rowh : 0;
}
