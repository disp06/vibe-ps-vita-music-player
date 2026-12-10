/* Host build (desktop preview): no network, every request fails. */
#include "net.h"

int net_init(void) { return -1; }
int net_error(void) { return 0; }
int net_online(void) { return 0; }
int net_get(const char *url, char *buf, int max, int *status) { return -1; }
int net_stream_open(NetStream *s, const char *url, int *status) { return -1; }
int net_stream_read(NetStream *s, uint8_t *buf, int n) { return -1; }
void net_stream_close(NetStream *s) {}
