/* wxfetch.h - meteo reale da un servizio HTTP (Open-Meteo: current=weather_code, codici WMO). */
#ifndef ALTW_WXFETCH_H
#define ALTW_WXFETCH_H

#include <stddef.h>
#include "../logic/logic.h"

/* GET http://host:port/path (HTTP/1.0, niente TLS). Copia il corpo della risposta in out (terminato).
 * Ritorna il codice di stato HTTP (200...) o -1 se la connessione fallisce o scade timeout_ms. */
LG_API int wx_http_get(const char *host, int port, const char *path, int timeout_ms, char *out, size_t n);
/* Codice WMO corrente dal servizio, -1 se non disponibile. */
LG_API int wx_fetch_code(const char *host, int port, const char *path, int timeout_ms);
/* Percorso Open-Meteo per una localita' (latitudine e longitudine come testo, es. "45.46"). */
LG_API void wx_openmeteo_path(const char *lat, const char *lon, char *out, size_t n);

#endif
