/* platform.h - unico punto di accesso al sistema (Linux, Windows con MSYS2, EX-OS poi). */
#ifndef ALTW_PLATFORM_H
#define ALTW_PLATFORM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Funzioni esportate dalle librerie. Su Windows dllexport va bene anche in chi le usa: dichiara soltanto. */
#ifdef _WIN32
#define PLAT_EXPORT __declspec(dllexport)
#else
#define PLAT_EXPORT __attribute__((visibility("default")))
#endif
#define PLAT_API PLAT_EXPORT

/* Controllo dei formati alla printf: MinGW usa la printf C99 (__USE_MINGW_ANSI_STDIO), non quella di msvcrt. */
#ifdef __MINGW_PRINTF_FORMAT
#define PLAT_PRINTF(f, a) __attribute__((format(__MINGW_PRINTF_FORMAT, f, a)))
#else
#define PLAT_PRINTF(f, a) __attribute__((format(printf, f, a)))
#endif

/* ---- memoria e file ---- */
PLAT_API void    *plat_alloc(size_t n);
PLAT_API void    *plat_calloc(size_t n);
PLAT_API void     plat_free(void *p);
/* Legge un file intero; ritorna buffer da liberare con plat_free, NULL se errore. */
PLAT_API uint8_t *plat_file_read(const char *path, size_t *size);
/* Crea una cartella leggibile solo dall'utente; 0 anche se c'e' gia'. */
PLAT_API int      plat_mkdir(const char *path);
/* Crea in scrittura un file che non esiste ancora, leggibile solo dall'utente; NULL se c'e' gia' o in errore. */
PLAT_API FILE    *plat_file_create_private(const char *path);

/* ---- tempo ---- */
/* Se 'marker' (es. "data/maps") non c'e' nella cartella corrente, entra nella cartella del programma o in quella
 * sopra (bin/..) se lo contiene: cosi' i percorsi relativi funzionano anche lanciando da altrove. 0 = trovato. */
PLAT_API int      plat_chdir_app_root(const char *argv0, const char *marker);
PLAT_API uint64_t plat_time_ms(void);
PLAT_API void     plat_sleep_ms(unsigned ms);
/* Orologio reale (secondi Unix UTC): base di stagioni, piante e timer persistenti. */
PLAT_API int64_t  plat_time_unix(void);

/* Byte casuali crittograficamente sicuri (chiavi, sale, codici). 0 ok, -1 errore. */
PLAT_API int      plat_random(void *buf, size_t n);

/* ---- thread e sincronizzazione ---- */
typedef struct plat_thread plat_thread;
typedef struct plat_mutex  plat_mutex;
PLAT_API plat_thread *plat_thread_create(void *(*fn)(void *), void *arg);
PLAT_API void        *plat_thread_join(plat_thread *t);
PLAT_API plat_mutex  *plat_mutex_create(void);
PLAT_API void         plat_mutex_destroy(plat_mutex *m);
PLAT_API void         plat_mutex_lock(plat_mutex *m);
PLAT_API void         plat_mutex_unlock(plat_mutex *m);

/* ---- rete TCP (non bloccante) ---- */
typedef struct plat_sock plat_sock;
/* Ascolto su porta (0 = scelta dal sistema); *bound_port riceve la porta effettiva. */
PLAT_API plat_sock *plat_tcp_listen(int port, int *bound_port);
/* Accetta una connessione in attesa, NULL se nessuna. */
/* Come plat_tcp_listen ma su un indirizzo preciso (es. "127.0.0.1"); NULL o "" = tutte le interfacce. */
PLAT_API plat_sock *plat_tcp_listen_on(const char *addr, int port, int *bound_port);
PLAT_API plat_sock *plat_tcp_accept(plat_sock *listener);
PLAT_API plat_sock *plat_tcp_connect(const char *host, int port);
/* Ritorna byte letti, 0 se nulla disponibile, -1 se la connessione e' chiusa o in errore. */
PLAT_API int        plat_tcp_recv(plat_sock *s, void *buf, size_t n);
/* Invia tutto o fallisce (-1). */
PLAT_API int        plat_tcp_send(plat_sock *s, const void *buf, size_t n);
PLAT_API void       plat_tcp_close(plat_sock *s);
/* Attende fino a timeout_ms che uno dei socket abbia dati (o connessioni da accettare).
 * ready[i] = 1 per i socket pronti. Ritorna il numero di socket pronti. */
PLAT_API int        plat_tcp_wait(plat_sock **socks, int n, int timeout_ms, int *ready);

/* ---- codici tasto portabili (valori keysym X11, mappati dai backend) ---- */
enum {
    PLAT_KEY_UP = 0xff52, PLAT_KEY_DOWN = 0xff54, PLAT_KEY_LEFT = 0xff51, PLAT_KEY_RIGHT = 0xff53,
    PLAT_KEY_ESC = 0xff1b, PLAT_KEY_RETURN = 0xff0d, PLAT_KEY_SPACE = 0x20, PLAT_KEY_BACKSPACE = 0xff08,
    PLAT_KEY_TAB = 0xff09, PLAT_KEY_SHIFT = 0xffe1, PLAT_KEY_SHIFT_R = 0xffe2
    /* lettere e cifre: codice ASCII minuscolo */
};

/* ---- finestra e input ---- */
typedef enum {
    PLAT_EV_NONE = 0,
    PLAT_EV_CLOSE,
    PLAT_EV_KEY_DOWN,
    PLAT_EV_KEY_UP,
    PLAT_EV_MOUSE_DOWN,
    PLAT_EV_MOUSE_UP,
    PLAT_EV_MOUSE_MOVE,
    PLAT_EV_CHAR            /* carattere digitato (ASCII stampabile) in .key, per i campi di testo */
} plat_event_type;

typedef struct {
    plat_event_type type;
    int key;      /* codice tasto (keysym) per KEY_*      */
    int button;   /* 1 sx, 2 centro, 3 dx per MOUSE_*     */
    int x, y;     /* posizione mouse nella finestra       */
} plat_event;

typedef struct plat_window plat_window;
PLAT_API plat_window *plat_window_open(int w, int h, const char *title);
/* Come plat_window_open, ma la finestra mostra il buffer w*h ingrandito di un fattore intero (pixel nitidi).
 * scale <= 0: il fattore piu' grande che entra nello schermo. Gli eventi del mouse restano in coordinate w*h. */
PLAT_API plat_window *plat_window_open_scaled(int w, int h, int scale, const char *title);
PLAT_API void         plat_window_close(plat_window *win);
/* Cambia la risoluzione del buffer (w*h) senza riaprire la finestra; la finestra resta della sua misura e il
 * disegno si adatta. La finestra si puo' ridimensionare: il buffer viene ingrandito o ridotto per riempirla
 * mantenendo le proporzioni (bande nere ai lati), e gli eventi del mouse restano in coordinate del buffer. */
PLAT_API void         plat_window_set_buffer(plat_window *win, int w, int h);
/* Mostra un buffer 0x00RRGGBB di w*h pixel. */
PLAT_API void         plat_window_present(plat_window *win, const uint32_t *pixels);
/* Ritorna 1 se ha riempito *ev, 0 se la coda e' vuota. */
PLAT_API int          plat_window_poll(plat_window *win, plat_event *ev);

#ifdef __cplusplus
}
#endif
#endif
