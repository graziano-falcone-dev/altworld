/* platform_exos.c - finestra e input su EX-OS (ExWin). Il resto del layer (memoria, file, tempo,
 * thread, rete) e' platform_posix.c: la libc di EX-OS fornisce pthread, poll e socket BSD.
 *
 * Differenze dal backend X11:
 *  - ExWin consegna solo il tasto premuto (EXM_KEY), non il rilascio: il rilascio viene sintetizzato
 *    quando le ripetizioni cessano (KEY_RELEASE_MS senza nuovo EXM_KEY).
 *  - Il bottone sinistro e' EXM_MOUSE_DOWN/UP, il destro EXM_RIGHT_CLICK (senza rilascio: sintetico).
 *  - La finestra ha la barra del titolo del toolkit; l'immagine viene posata con ex_pixmap.
 * Compilazione: con i header di EX-OS (lib/exwin/exwin.h, drivers/kbd/kbd_proto.h). */
#include "platform.h"

#include <stdlib.h>
#include <string.h>

#include "exwin.h"
#include "kbd_proto.h"

#define KEY_RELEASE_MS 120
#define QMAX 16

struct plat_window {
    ExWindow     f;
    int          w, h;
    plat_event   q[QMAX];           /* eventi prodotti dalla procedura della finestra */
    int          qh, qn;
    int          close_requested;
    int          held_key;          /* ultimo tasto premuto, 0 = nessuno */
    uint64_t     held_at;
    int          right_down;
    uint64_t     right_at;
};

static plat_window *g_cur;          /* la procedura non porta contesto: una finestra per processo */

static int map_key(unsigned int wp)
{
    unsigned int c = wp & KBD_KEY_MASK;
    switch (c) {
    case KBD_K_UP:    return PLAT_KEY_UP;
    case KBD_K_DOWN:  return PLAT_KEY_DOWN;
    case KBD_K_LEFT:  return PLAT_KEY_LEFT;
    case KBD_K_RIGHT: return PLAT_KEY_RIGHT;
    case 27:          return PLAT_KEY_ESC;
    case '\r': case '\n': return PLAT_KEY_RETURN;
    case ' ':         return PLAT_KEY_SPACE;
    case 8: case 127: return PLAT_KEY_BACKSPACE;
    case '\t':        return PLAT_KEY_TAB;
    default:
        if (c >= 'A' && c <= 'Z') return (int)c + 32;      /* lettere sempre minuscole */
        if (c >= 32 && c < 127) return (int)c;
        return 0;
    }
}

static void push(plat_window *w, plat_event ev)
{
    if (w->qn < QMAX) w->q[(w->qh + w->qn++) % QMAX] = ev;
}

static long proc(ExWindow f, unsigned int msg, unsigned int wp, long lp)
{
    plat_window *w = g_cur;
    plat_event ev;
    memset(&ev, 0, sizeof ev);
    if (!w) return ex_default_proc(f, msg, wp, lp);
    switch (msg) {
    case EXM_CLOSE:
        w->close_requested = 1;
        return 0;
    case EXM_KEY: {
        int k = map_key(wp);
        if (!k) break;
        extern uint64_t plat_time_ms(void);
        if (k != w->held_key) {                       /* nuovo tasto: scatta il KEY_DOWN */
            if (w->held_key) { ev.type = PLAT_EV_KEY_UP; ev.key = w->held_key; push(w, ev); }
            ev.type = PLAT_EV_KEY_DOWN; ev.key = k;
            push(w, ev);
        }
        if ((wp & KBD_KEY_MASK) >= 32 && (wp & KBD_KEY_MASK) < 127) {   /* testo digitato (maiuscole incluse) */
            memset(&ev, 0, sizeof ev);
            ev.type = PLAT_EV_CHAR; ev.key = (int)(wp & KBD_KEY_MASK);
            push(w, ev);
        }
        w->held_key = k;
        w->held_at = plat_time_ms();                  /* una ripetizione rinfresca solo il timer */
        return 0;
    }
    case EXM_MOUSE_DOWN:
        ev.type = PLAT_EV_MOUSE_DOWN; ev.button = 1;
        ev.x = (int)(lp & 0xFFFF); ev.y = (int)((lp >> 16) & 0xFFFF);
        push(w, ev);
        return 0;
    case EXM_MOUSE_UP:
        ev.type = PLAT_EV_MOUSE_UP; ev.button = 1;
        ev.x = (int)(lp & 0xFFFF); ev.y = (int)((lp >> 16) & 0xFFFF);
        push(w, ev);
        return 0;
    case EXM_RIGHT_CLICK: {
        extern uint64_t plat_time_ms(void);
        ev.type = PLAT_EV_MOUSE_DOWN; ev.button = 3;
        ev.x = (int)(lp & 0xFFFF); ev.y = (int)((lp >> 16) & 0xFFFF);
        push(w, ev);
        w->right_down = 1; w->right_at = plat_time_ms();
        return 0;
    }
    case EXM_MOUSE_MOVE:
        ev.type = PLAT_EV_MOUSE_MOVE;
        ev.x = (int)(lp & 0xFFFF); ev.y = (int)((lp >> 16) & 0xFFFF);
        push(w, ev);
        return 0;
    }
    return ex_default_proc(f, msg, wp, lp);
}

plat_window *plat_window_open(int w, int h, const char *title)
{
    plat_window *pw = calloc(1, sizeof *pw);
    if (!pw) return NULL;
    pw->w = w; pw->h = h;
    g_cur = pw;
    pw->f = ex_create("window", title ? title : "altworld", EX_CAPTION | EX_BORDER | EX_CLOSEBOX,
                      EX_AUTO, EX_AUTO, w, h, 0, 0, proc);
    if (!pw->f) { g_cur = NULL; free(pw); return NULL; }   /* il server a finestre non risponde */
    return pw;
}

/* EX-OS: finestra a dimensione fissa, l'ingrandimento non e' ancora gestito. */
plat_window *plat_window_open_scaled(int w, int h, int scale, const char *title)
{
    (void)scale;
    return plat_window_open(w, h, title);
}

/* EX-OS: il buffer cambia misura insieme alla finestra (niente ridimensionamento libero per ora). */
void plat_window_set_buffer(plat_window *pw, int w, int h)
{
    if (!pw || w <= 0 || h <= 0) return;
    pw->w = w; pw->h = h;
}

void plat_window_close(plat_window *pw)
{
    if (!pw) return;
    ex_destroy(pw->f);
    if (g_cur == pw) g_cur = NULL;
    free(pw);
}

void plat_window_present(plat_window *pw, const uint32_t *pixels)
{
    if (!pw || !pixels) return;
    ex_pixmap(pw->f, 0, 0, pw->w, pw->h, pixels, (unsigned int)pw->w);
    ex_update(pw->f);        /* il server viene avvisato al massimo ogni 50 ms: vedi la nota di exgioco */
}

int plat_window_poll(plat_window *pw, plat_event *ev)
{
    extern uint64_t plat_time_ms(void);
    ExMsg m;
    /* svuota la coda di sistema senza dormire: ex_peek_message smista alla procedura */
    while (pw->qn < QMAX && ex_peek_message(&m)) ex_dispatch(&m);

    uint64_t now = plat_time_ms();
    if (pw->held_key && now - pw->held_at > KEY_RELEASE_MS) {
        plat_event up = { PLAT_EV_KEY_UP, pw->held_key, 0, 0, 0 };
        pw->held_key = 0;
        push(pw, up);
    }
    if (pw->right_down && now - pw->right_at > KEY_RELEASE_MS) {
        plat_event up = { PLAT_EV_MOUSE_UP, 0, 3, 0, 0 };
        pw->right_down = 0;
        push(pw, up);
    }
    if (pw->close_requested) {
        pw->close_requested = 0;
        memset(ev, 0, sizeof *ev);
        ev->type = PLAT_EV_CLOSE;
        return 1;
    }
    if (pw->qn == 0) return 0;
    *ev = pw->q[pw->qh];
    pw->qh = (pw->qh + 1) % QMAX;
    pw->qn--;
    return 1;
}
