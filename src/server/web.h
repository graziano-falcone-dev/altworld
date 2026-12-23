/* web.h - interfaccia web minimale: HTML senza script, sessione con cookie, stesse regole del client TCP. */
#ifndef ALTW_WEB_H
#define ALTW_WEB_H

#include "server_priv.h"

typedef struct web web;

/* Porta 0 = disattivata. Rifiuta 80 e 8080 (conflitti con Apache e simili). bind: "127.0.0.1" o "0.0.0.0". */
web *web_create(server *s, const char *bind, int port, int *bound_port, char *err, size_t errn);
void web_destroy(web *w);
/* Accetta connessioni, legge richieste e risponde; non blocca. Da chiamare spesso (ogni ciclo). */
void web_poll(web *w);

#endif
