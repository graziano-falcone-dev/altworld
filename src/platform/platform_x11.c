/* platform_x11.c - finestra e input su X11 (solo client). */
#define _POSIX_C_SOURCE 200809L
#include "platform.h"

#include <stdlib.h>
#include <string.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

/* ---- finestra X11 ---- */
struct plat_window {
    Display *dpy;
    Window   win;
    GC       gc;
    XImage  *img;                         /* immagine della misura della finestra */
    Visual  *vis;
    int      depth;
    Atom     wm_delete;
    int      w, h;                         /* buffer del gioco */
    int      scale;
    int      win_w, win_h;                 /* finestra attuale (ConfigureNotify) */
    int      ox, oy, dw, dh;               /* rettangolo del disegno nella finestra */
    int     *xmap;                         /* colonna del buffer per ogni colonna disegnata */
    int      map_w, map_h, map_dw;         /* misure per cui xmap e' valido */
    int      pending_char;
};

/* Rettangolo del disegno: il piu' grande con le proporzioni del buffer, centrato. */
static void fit(plat_window *pw)
{
    long a = (long)pw->win_w * pw->h, b = (long)pw->win_h * pw->w;
    if (a <= b) { pw->dw = pw->win_w; pw->dh = (int)((long)pw->win_w * pw->h / pw->w); }
    else { pw->dh = pw->win_h; pw->dw = (int)((long)pw->win_h * pw->w / pw->h); }
    if (pw->dw < 1) pw->dw = 1;
    if (pw->dh < 1) pw->dh = 1;
    pw->ox = (pw->win_w - pw->dw) / 2; pw->oy = (pw->win_h - pw->dh) / 2;
}

static int ensure_image(plat_window *pw)
{
    if (pw->img && pw->img->width == pw->win_w && pw->img->height == pw->win_h) return 0;
    if (pw->img) { XDestroyImage(pw->img); pw->img = NULL; }   /* libera anche i dati */
    char *data = malloc((size_t)pw->win_w * (size_t)pw->win_h * 4);
    if (!data) return -1;
    pw->img = XCreateImage(pw->dpy, pw->vis, (unsigned)pw->depth, ZPixmap, 0, data,
                           (unsigned)pw->win_w, (unsigned)pw->win_h, 32, 0);
    if (!pw->img) { free(data); return -1; }
    return 0;
}

/* Coordinate della finestra -> coordinate del buffer. */
static void to_buffer(const plat_window *pw, int x, int y, int *bx, int *by)
{
    long u = (long)(x - pw->ox) * pw->w / (pw->dw > 0 ? pw->dw : 1);
    long v = (long)(y - pw->oy) * pw->h / (pw->dh > 0 ? pw->dh : 1);
    *bx = (int)(u < 0 ? 0 : u >= pw->w ? pw->w - 1 : u);
    *by = (int)(v < 0 ? 0 : v >= pw->h ? pw->h - 1 : v);
}

plat_window *plat_window_open(int w, int h, const char *title) { return plat_window_open_scaled(w, h, 1, title); }

plat_window *plat_window_open_scaled(int w, int h, int scale, const char *title)
{
    plat_window *pw = calloc(1, sizeof *pw);
    if (!pw) return NULL;
    pw->dpy = XOpenDisplay(NULL);
    if (!pw->dpy) { free(pw); return NULL; }
    int scr = DefaultScreen(pw->dpy);
    Visual *vis = DefaultVisual(pw->dpy, scr);
    int depth = DefaultDepth(pw->dpy, scr);
    if (depth != 24 && depth != 32) { XCloseDisplay(pw->dpy); free(pw); return NULL; }

    if (scale <= 0) {                     /* adatta: il fattore intero piu' grande entro il 90% dello schermo */
        int sw = DisplayWidth(pw->dpy, scr) * 9 / 10, sh = DisplayHeight(pw->dpy, scr) * 9 / 10;
        scale = 1;
        while (w * (scale + 1) <= sw && h * (scale + 1) <= sh) scale++;
    }
    if (scale > 8) scale = 8;
    pw->w = w; pw->h = h; pw->scale = scale;
    pw->vis = vis; pw->depth = depth;
    int ww = w * scale, wh = h * scale;
    pw->win_w = ww; pw->win_h = wh;
    pw->win = XCreateSimpleWindow(pw->dpy, RootWindow(pw->dpy, scr), 0, 0,
                                  (unsigned)ww, (unsigned)wh, 0,
                                  BlackPixel(pw->dpy, scr), BlackPixel(pw->dpy, scr));
    XStoreName(pw->dpy, pw->win, title ? title : "altworld");

    /* ridimensionabile: solo una misura minima */
    XSizeHints *sh = XAllocSizeHints();
    if (sh) {
        sh->flags = PMinSize;
        sh->min_width = 320; sh->min_height = 180;
        XSetWMNormalHints(pw->dpy, pw->win, sh);
        XFree(sh);
    }

    pw->wm_delete = XInternAtom(pw->dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(pw->dpy, pw->win, &pw->wm_delete, 1);
    XSelectInput(pw->dpy, pw->win, KeyPressMask | KeyReleaseMask | ButtonPressMask |
                 ButtonReleaseMask | PointerMotionMask | ExposureMask | StructureNotifyMask);
    pw->gc = XCreateGC(pw->dpy, pw->win, 0, NULL);
    if (ensure_image(pw) != 0) goto fail;
    fit(pw);
    XMapWindow(pw->dpy, pw->win);
    XFlush(pw->dpy);
    return pw;
fail:
    XFreeGC(pw->dpy, pw->gc);
    XDestroyWindow(pw->dpy, pw->win);
    XCloseDisplay(pw->dpy);
    free(pw);
    return NULL;
}

void plat_window_close(plat_window *pw)
{
    if (!pw) return;
    if (pw->img) XDestroyImage(pw->img);   /* libera anche data */
    free(pw->xmap);
    XFreeGC(pw->dpy, pw->gc);
    XDestroyWindow(pw->dpy, pw->win);
    XCloseDisplay(pw->dpy);
    free(pw);
}

void plat_window_set_buffer(plat_window *pw, int w, int h)
{
    if (!pw || w <= 0 || h <= 0) return;
    pw->w = w; pw->h = h;
    fit(pw);
}

void plat_window_present(plat_window *pw, const uint32_t *pixels)
{
    if (!pw || !pixels || ensure_image(pw) != 0) return;
    fit(pw);
    uint32_t *dst = (uint32_t *)pw->img->data;
    int stride = pw->img->bytes_per_line / 4;
    if (pw->dw == pw->w && pw->dh == pw->h && pw->ox == 0 && pw->oy == 0 && stride == pw->w) {
        memcpy(dst, pixels, (size_t)pw->w * (size_t)pw->h * 4);
    } else {
        if (!pw->xmap || pw->map_w != pw->w || pw->map_dw != pw->dw) {      /* colonne: pixel piu' vicino */
            free(pw->xmap);
            pw->xmap = malloc((size_t)pw->dw * sizeof *pw->xmap);
            if (!pw->xmap) return;
            for (int x = 0; x < pw->dw; x++) pw->xmap[x] = (int)((long)x * pw->w / pw->dw);
            pw->map_w = pw->w; pw->map_dw = pw->dw;
        }
        for (int y = 0; y < pw->win_h; y++) {
            uint32_t *row = dst + (size_t)y * stride;
            if (y < pw->oy || y >= pw->oy + pw->dh) { memset(row, 0, (size_t)pw->win_w * 4); continue; }
            int sy = (int)((long)(y - pw->oy) * pw->h / pw->dh);
            if (y > pw->oy && sy == (int)((long)(y - 1 - pw->oy) * pw->h / pw->dh)) {   /* stessa riga del buffer */
                memcpy(row, row - stride, (size_t)pw->win_w * 4);
                continue;
            }
            const uint32_t *src = pixels + (size_t)sy * pw->w;
            if (pw->ox > 0) memset(row, 0, (size_t)pw->ox * 4);
            for (int x = 0; x < pw->dw; x++) row[pw->ox + x] = src[pw->xmap[x]];
            int right = pw->win_w - pw->ox - pw->dw;
            if (right > 0) memset(row + pw->ox + pw->dw, 0, (size_t)right * 4);
        }
    }
    XPutImage(pw->dpy, pw->win, pw->gc, pw->img, 0, 0, 0, 0, (unsigned)pw->win_w, (unsigned)pw->win_h);
    XFlush(pw->dpy);
}

int plat_window_poll(plat_window *pw, plat_event *ev)
{
    XEvent xe;
    memset(ev, 0, sizeof *ev);
    if (pw->pending_char) {
        ev->type = PLAT_EV_CHAR; ev->key = pw->pending_char;
        pw->pending_char = 0;
        return 1;
    }
    while (XPending(pw->dpy)) {
        XNextEvent(pw->dpy, &xe);
        switch (xe.type) {
        case ClientMessage:
            if ((Atom)xe.xclient.data.l[0] == pw->wm_delete) { ev->type = PLAT_EV_CLOSE; return 1; }
            break;
        case KeyPress: {
            char txt[8];
            KeySym ks;
            ev->type = PLAT_EV_KEY_DOWN; ev->key = (int)XLookupKeysym(&xe.xkey, 0);
            /* il carattere (maiuscole, simboli) segue come evento separato alla chiamata successiva */
            int n = XLookupString(&xe.xkey, txt, sizeof txt, &ks, NULL);
            if (n == 1 && (unsigned char)txt[0] >= 32 && (unsigned char)txt[0] < 127) {
                pw->pending_char = (unsigned char)txt[0];
            }
            return 1;
        }
        case KeyRelease:
            ev->type = PLAT_EV_KEY_UP;   ev->key = (int)XLookupKeysym(&xe.xkey, 0); return 1;
        case ButtonPress:
            ev->type = PLAT_EV_MOUSE_DOWN; ev->button = (int)xe.xbutton.button;
            to_buffer(pw, xe.xbutton.x, xe.xbutton.y, &ev->x, &ev->y); return 1;
        case ButtonRelease:
            ev->type = PLAT_EV_MOUSE_UP; ev->button = (int)xe.xbutton.button;
            to_buffer(pw, xe.xbutton.x, xe.xbutton.y, &ev->x, &ev->y); return 1;
        case MotionNotify:
            ev->type = PLAT_EV_MOUSE_MOVE;
            to_buffer(pw, xe.xmotion.x, xe.xmotion.y, &ev->x, &ev->y); return 1;
        case ConfigureNotify:                     /* la finestra ha cambiato misura: il disegno si adatta */
            if (xe.xconfigure.width > 0 && xe.xconfigure.height > 0) {
                pw->win_w = xe.xconfigure.width; pw->win_h = xe.xconfigure.height;
                fit(pw);
            }
            break;
        default: break;
        }
    }
    return 0;
}
