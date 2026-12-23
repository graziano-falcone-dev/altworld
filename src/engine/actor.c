#include "actor.h"

static const int DX[4] = { 0, 0, 1, -1 };
static const int DY[4] = { -1, 1, 0, 0 };

void actor_init(actor *a, int gx, int gy, int tile)
{
    (void)tile;
    *a = (actor){ .gx = gx, .gy = gy, .dir = DIR_DOWN, .step_px = 4 };
}

int actor_move(actor *a, int dir, walkable_fn ok, void *ctx)
{
    if (a->moving || dir < 0 || dir > 3) return 0;
    a->dir = dir;                       /* ci si gira anche se il passo e' bloccato */
    if (ok && !ok(ctx, a->gx + DX[dir], a->gy + DY[dir])) return 0;
    a->moving = 1;
    a->progress = 0;
    return 1;
}

int actor_update(actor *a, int tile)
{
    if (!a->moving) { a->frame = 0; return 0; }
    a->progress += a->step_px;
    a->anim_ticks++;
    a->frame = 1 + (int)((a->anim_ticks / 3) & 1);   /* alterna frame 1 e 2 */
    if (a->progress >= tile) {
        a->gx += DX[a->dir];
        a->gy += DY[a->dir];
        a->moving = 0;
        a->progress = 0;
        a->frame = 0;
        return 1;
    }
    return 0;
}

void actor_pixel_pos(const actor *a, int tile, int *px, int *py)
{
    if (a->has_pix) { *px = a->pix_x; *py = a->pix_y; return; }
    int off = a->moving ? a->progress : 0;
    *px = a->gx * tile + DX[a->dir] * off;
    *py = a->gy * tile + DY[a->dir] * off;
}
