#ifndef VIBE_NET_H
#define VIBE_NET_H
#include <stdint.h>

/* one open HTTP stream; ICY metadata (song titles) is split out of the audio */
typedef struct {
    int conn, req;
    int metaint, to_meta;
    char meta[4096];
    int meta_len, meta_new;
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
