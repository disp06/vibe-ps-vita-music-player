#ifndef VIBE_NET_H
#define VIBE_NET_H
#include <stdint.h>

#define NET_RXBUF 8192

/* one open HTTP stream; ICY metadata (song titles) is split out of the audio.
 * http:// streams use a raw socket (accepts ICY 200 OK and other non-standard
 * replies that sceHttp rejects); https:// streams go through sceHttp. */
typedef struct {
    int conn, req;           /* sceHttp request (https:// or fallback) */
    int fd;                  /* raw socket, -1 = not used */
    int metaint, to_meta;
    char meta[4096];
    int meta_len, meta_new;
    /* buffered reader for the raw socket */
    uint8_t rx[NET_RXBUF];
    int rx_len, rx_pos;
    /* chunked transfer decoding for the raw socket: -1 = need size line,
     * 0 = skip the CRLF after a body, > 0 = bytes left in the chunk */
    int chunk_left;
    int chunked, chunk_done;
} NetStream;

int net_init(void);                      /* 0 once networking and HTTP are up */
int net_error(void);                     /* last failure: SCE error or HTTP status, 0 = none */
int net_online(void);                    /* 1 when Wi-Fi is connected */
/* whole response body into buf (NUL terminated); returns bytes or < 0 */
int net_get(const char *url, char *buf, int max, int *status);
int net_stream_open(NetStream *s, const char *url, int *status);
int net_stream_read(NetStream *s, uint8_t *buf, int n); /* audio bytes; 0 = end */
void net_stream_close(NetStream *s);

#endif
