/* platform_gdi.c - finestra e input su Windows (Win32/GDI, solo client ed editor). */
#include <windows.h>
#include <windowsx.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"

#define EVQ 256                                    /* coda circolare: la procedura della finestra scrive, poll legge */

struct plat_window {
    HWND       hwnd;
    int        w, h;                               /* buffer del gioco */
    int        win_w, win_h;                       /* area interna della finestra */
    int        ox, oy, dw, dh;                     /* rettangolo del disegno */
    uint32_t  *frame;                              /* ultimo fotogramma, per ridisegnare su WM_PAINT */
    int        fw, fh;
    plat_event q[EVQ];
    unsigned   head, tail;
    int        down[256];                          /* codice mandato per ogni tasto premuto: si rilascia lo stesso */
    int        buttons;
};

static void push(plat_window *pw, plat_event_type type, int key, int button, int x, int y)
{
    if (pw->tail - pw->head >= EVQ) return;
    plat_event *e = &pw->q[pw->tail++ % EVQ];
    e->type = type; e->key = key; e->button = button; e->x = x; e->y = y;
}

/* Rettangolo del disegno: il piu' grande con le proporzioni del buffer, centrato. */
static void fit(plat_window *pw)
{
    int64_t a = (int64_t)pw->win_w * pw->h, b = (int64_t)pw->win_h * pw->w;
    if (a <= b) { pw->dw = pw->win_w; pw->dh = (int)((int64_t)pw->win_w * pw->h / pw->w); }
    else { pw->dh = pw->win_h; pw->dw = (int)((int64_t)pw->win_h * pw->w / pw->h); }
    if (pw->dw < 1) pw->dw = 1;
    if (pw->dh < 1) pw->dh = 1;
    pw->ox = (pw->win_w - pw->dw) / 2; pw->oy = (pw->win_h - pw->dh) / 2;
}

static void push_mouse(plat_window *pw, plat_event_type type, int button, int x, int y)
{
    int64_t u = (int64_t)(x - pw->ox) * pw->w / (pw->dw > 0 ? pw->dw : 1);
    int64_t v = (int64_t)(y - pw->oy) * pw->h / (pw->dh > 0 ? pw->dh : 1);
    push(pw, type, 0, button, (int)(u < 0 ? 0 : u >= pw->w ? pw->w - 1 : u), (int)(v < 0 ? 0 : v >= pw->h ? pw->h - 1 : v));
}

/* Tasto virtuale -> codice portabile (keysym X11): il carattere senza maiuscole, come fa il backend X11. */
static int key_code(WPARAM vk, LPARAM lp)
{
    switch (vk) {
    case VK_UP: return PLAT_KEY_UP;       case VK_DOWN: return PLAT_KEY_DOWN;
    case VK_LEFT: return PLAT_KEY_LEFT;   case VK_RIGHT: return PLAT_KEY_RIGHT;
    case VK_ESCAPE: return PLAT_KEY_ESC;  case VK_RETURN: return PLAT_KEY_RETURN;
    case VK_SPACE: return PLAT_KEY_SPACE; case VK_BACK: return PLAT_KEY_BACKSPACE;
    case VK_TAB: return PLAT_KEY_TAB;
    case VK_SHIFT:
        return MapVirtualKeyW((UINT)(lp >> 16) & 0xff, MAPVK_VSC_TO_VK_EX) == VK_RSHIFT ? PLAT_KEY_SHIFT_R : PLAT_KEY_SHIFT;
    default: break;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return 0xffb0 + (int)(vk - VK_NUMPAD0);      /* XK_KP_0.. */
    if (vk >= VK_F1 && vk <= VK_F12) return 0xffbe + (int)(vk - VK_F1);                    /* XK_F1.. */
    UINT c = MapVirtualKeyW((UINT)vk, MAPVK_VK_TO_CHAR) & 0xffff;                          /* bit alto = tasto morto */
    if (c >= 'A' && c <= 'Z') return tolower((int)c);
    if (c > 32 && c < 0x100) return (int)c;
    return 0xff0000 + (int)vk;                     /* altri tasti: codice proprio, fuori dai caratteri */
}

static void draw(plat_window *pw, HDC dc)
{
    RECT r[4] = {                                  /* bande nere attorno al disegno */
        { 0, 0, pw->win_w, pw->oy }, { 0, pw->oy + pw->dh, pw->win_w, pw->win_h },
        { 0, pw->oy, pw->ox, pw->oy + pw->dh }, { pw->ox + pw->dw, pw->oy, pw->win_w, pw->oy + pw->dh } };
    for (int i = 0; i < 4; i++)
        if (r[i].right > r[i].left && r[i].bottom > r[i].top) FillRect(dc, &r[i], GetStockObject(BLACK_BRUSH));
    if (!pw->frame) return;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = pw->fw; bi.bmiHeader.biHeight = -pw->fh;          /* negativa: prima riga in alto */
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, COLORONCOLOR);           /* pixel nitidi, senza sfumature */
    StretchDIBits(dc, pw->ox, pw->oy, pw->dw, pw->dh, 0, 0, pw->fw, pw->fh, pw->frame, &bi, DIB_RGB_COLORS, SRCCOPY);
}

static void mouse_button(plat_window *pw, int button, int down, LPARAM lp)
{
    if (down) { if (!pw->buttons) SetCapture(pw->hwnd); pw->buttons |= 1 << button; }
    else { pw->buttons &= ~(1 << button); if (!pw->buttons) ReleaseCapture(); }
    push_mouse(pw, down ? PLAT_EV_MOUSE_DOWN : PLAT_EV_MOUSE_UP, button, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
}

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    plat_window *pw = (plat_window *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!pw) return DefWindowProcW(h, msg, wp, lp);
    switch (msg) {
    case WM_CLOSE: push(pw, PLAT_EV_CLOSE, 0, 0, 0, 0); return 0;             /* decide il programma */
    case WM_ERASEBKGND: return 1;                                            /* niente sfarfallio */
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        draw(pw, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SIZE:
        if (LOWORD(lp) > 0 && HIWORD(lp) > 0) {
            pw->win_w = LOWORD(lp); pw->win_h = HIWORD(lp);
            fit(pw);
            InvalidateRect(h, NULL, FALSE);
        }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *m = (MINMAXINFO *)lp;
        RECT r = { 0, 0, 320, 180 };
        AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
        m->ptMinTrackSize.x = r.right - r.left; m->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    case WM_KEYDOWN: case WM_SYSKEYDOWN: {
        int k = key_code(wp, lp);
        if (wp == VK_SHIFT) pw->down[k == PLAT_KEY_SHIFT_R ? VK_RSHIFT : VK_LSHIFT] = k;
        else pw->down[wp & 255] = k;
        push(pw, PLAT_EV_KEY_DOWN, k, 0, 0, 0);
        if (msg == WM_SYSKEYDOWN) break;                                     /* Alt+F4 e simili */
        return 0;
    }
    case WM_KEYUP: case WM_SYSKEYUP: {
        int slot = (int)(wp & 255);
        if (wp == VK_SHIFT) slot = key_code(wp, lp) == PLAT_KEY_SHIFT_R ? VK_RSHIFT : VK_LSHIFT;
        int k = pw->down[slot] ? pw->down[slot] : key_code(wp, lp);
        pw->down[slot] = 0;
        push(pw, PLAT_EV_KEY_UP, k, 0, 0, 0);
        if (msg == WM_SYSKEYUP && wp != VK_MENU && wp != VK_F10) break;      /* Alt e F10 da soli aprirebbero il menu */
        return 0;
    }
    case WM_CHAR:
        if (wp >= 32 && wp < 127) push(pw, PLAT_EV_CHAR, (int)wp, 0, 0, 0);
        return 0;
    case WM_KILLFOCUS:                                                       /* il rilascio andra' a un'altra finestra */
        for (int i = 0; i < 256; i++)
            if (pw->down[i]) { push(pw, PLAT_EV_KEY_UP, pw->down[i], 0, 0, 0); pw->down[i] = 0; }
        return 0;
    case WM_LBUTTONDOWN: mouse_button(pw, 1, 1, lp); return 0;
    case WM_LBUTTONUP:   mouse_button(pw, 1, 0, lp); return 0;
    case WM_MBUTTONDOWN: mouse_button(pw, 2, 1, lp); return 0;
    case WM_MBUTTONUP:   mouse_button(pw, 2, 0, lp); return 0;
    case WM_RBUTTONDOWN: mouse_button(pw, 3, 1, lp); return 0;
    case WM_RBUTTONUP:   mouse_button(pw, 3, 0, lp); return 0;
    case WM_MOUSEMOVE:   push_mouse(pw, PLAT_EV_MOUSE_MOVE, 0, GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0;
    case WM_MOUSEWHEEL: {                                                    /* rotella: pulsanti 4 e 5, come X11 */
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        ScreenToClient(h, &p);
        int b = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 4 : 5;
        push_mouse(pw, PLAT_EV_MOUSE_DOWN, b, p.x, p.y);
        push_mouse(pw, PLAT_EV_MOUSE_UP, b, p.x, p.y);
        return 0;
    }
    default: break;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

plat_window *plat_window_open(int w, int h, const char *title) { return plat_window_open_scaled(w, h, 1, title); }

plat_window *plat_window_open_scaled(int w, int h, int scale, const char *title)
{
    static int registered;
    HINSTANCE inst = GetModuleHandleW(NULL);
    if (!registered) {
        SetProcessDPIAware();                      /* pixel veri: niente ingrandimento sfocato di Windows */
        WNDCLASSW wc;
        memset(&wc, 0, sizeof wc);
        wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"altworld";
        wc.hCursor = LoadCursor(NULL, IDC_ARROW);
        wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
        if (!RegisterClassW(&wc)) return NULL;
        registered = 1;
    }
    plat_window *pw = calloc(1, sizeof *pw);
    if (!pw) return NULL;
    if (scale <= 0) {                              /* adatta: il fattore intero piu' grande entro il 90% dello schermo */
        int sw = GetSystemMetrics(SM_CXSCREEN) * 9 / 10, sh = GetSystemMetrics(SM_CYSCREEN) * 9 / 10;
        scale = 1;
        while (w * (scale + 1) <= sw && h * (scale + 1) <= sh) scale++;
    }
    if (scale > 8) scale = 8;
    pw->w = w; pw->h = h;
    pw->win_w = w * scale; pw->win_h = h * scale;
    fit(pw);
    wchar_t wt[256];
    if (!MultiByteToWideChar(CP_UTF8, 0, title ? title : "altworld", -1, wt, 256)) wcscpy(wt, L"altworld");
    RECT r = { 0, 0, pw->win_w, pw->win_h };
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    pw->hwnd = CreateWindowExW(0, L"altworld", wt, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                               r.right - r.left, r.bottom - r.top, NULL, NULL, inst, NULL);
    if (!pw->hwnd) { free(pw); return NULL; }
    SetWindowLongPtrW(pw->hwnd, GWLP_USERDATA, (LONG_PTR)pw);
    ShowWindow(pw->hwnd, SW_SHOWNORMAL);
    if (GetClientRect(pw->hwnd, &r) && r.right > 0 && r.bottom > 0) { pw->win_w = r.right; pw->win_h = r.bottom; fit(pw); }
    return pw;
}

void plat_window_close(plat_window *pw)
{
    if (!pw) return;
    SetWindowLongPtrW(pw->hwnd, GWLP_USERDATA, 0);
    DestroyWindow(pw->hwnd);
    free(pw->frame);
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
    if (!pw || !pixels) return;
    size_t n = (size_t)pw->w * (size_t)pw->h * 4;
    if (!pw->frame || pw->fw != pw->w || pw->fh != pw->h) {
        uint32_t *f = realloc(pw->frame, n);
        if (!f) return;
        pw->frame = f; pw->fw = pw->w; pw->fh = pw->h;
    }
    memcpy(pw->frame, pixels, n);
    HDC dc = GetDC(pw->hwnd);
    draw(pw, dc);
    ReleaseDC(pw->hwnd, dc);
    GdiFlush();
}

int plat_window_poll(plat_window *pw, plat_event *ev)
{
    MSG m;
    memset(ev, 0, sizeof *ev);
    /* si leggono i messaggi solo a coda vuota: nessun evento va perso */
    while (pw->head == pw->tail && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (pw->head == pw->tail) return 0;
    *ev = pw->q[pw->head++ % EVQ];
    return 1;
}
