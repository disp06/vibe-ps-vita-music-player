/* host test for the raw radio stream path: compiles net_vita.c against fake
 * sceHttp stubs (raw socket path needs none of them) and plays a client against
 * a local ICY-style server. Run a server first:
 *   python3 tools/preview/icy_server.py 8099   */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "net.h"

/* fake sceHttp: only used by the https fallback, everything fails */
#include <psp2/net/http.h>
int sceSysmoduleLoadModule(int id) { (void)id; return 0; }
int sceNetInit(SceNetInitParam *p) { (void)p; return 0; }
int sceNetCtlInit(void) { return 0; }
int sceNetCtlInetGetState(int *st) { *st = SCE_NETCTL_STATE_CONNECTED; return 0; }
int sceHttpInit(SceSize pool) { (void)pool; return 0; }
int sceHttpCreateTemplate(const char *n, int v, int k) { (void)n; (void)v; (void)k; return 42; }
int sceHttpsDisableOption(unsigned f) { (void)f; return 0; }
SceUID sceHttpCreateConnectionWithURL(SceUID t, const char *u, int k) { (void)t; (void)u; (void)k; return -1; }
SceUID sceHttpCreateRequestWithURL(SceUID c, int m, const char *u, unsigned long long cl) { (void)c; (void)m; (void)u; (void)cl; return -1; }
int sceHttpSetAutoRedirect(SceUID r, int o) { (void)r; (void)o; return 0; }
int sceHttpSetConnectTimeOut(SceUID c, unsigned t) { (void)c; (void)t; return 0; }
int sceHttpSetRecvTimeOut(SceUID c, unsigned t) { (void)c; (void)t; return 0; }
int sceHttpSendRequest(SceUID r, const void *b, SceSize l) { (void)r; (void)b; (void)l; return -1; }
int sceHttpGetStatusCode(SceUID r, int *c) { (void)r; (void)c; return -1; }
int sceHttpReadData(SceUID r, void *b, SceSize l) { (void)r; (void)b; (void)l; return -1; }
int sceHttpDeleteRequest(SceUID r) { (void)r; return 0; }
int sceHttpDeleteConnection(SceUID c) { (void)c; return 0; }
int sceHttpAddRequestHeader(SceUID r, const char *n, const char *v, int m) { (void)r; (void)n; (void)v; (void)m; return 0; }
int sceHttpGetAllResponseHeaders(SceUID r, char **h, unsigned *hs) { (void)r; (void)h; (void)hs; return -1; }
int sceHttpParseResponseHeader(const char *h, unsigned s, const char *n, const char **v, unsigned *vs) { (void)h; (void)s; (void)n; (void)v; (void)vs; return -1; }

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    const char *url = argc > 1 ? argv[1] : "http://127.0.0.1:8099/stream";
    NetStream ns;
    int status = 0;
    if (net_stream_open(&ns, url, &status) != 0) {
        printf("FAIL: open (net_error=%d)\n", net_error());
        return 1;
    }
    printf("open ok, metaint=%d\n", ns.metaint);
    uint8_t buf[1024];
    long total = 0;
    int metas = 0;
    for (int rounds = 0; rounds < 400; rounds++) {
        int n = net_stream_read(&ns, buf, sizeof buf);
        if (n <= 0) break;
        total += n;
        if (ns.meta_new) { ns.meta_new = 0; metas++; printf("meta: %s\n", ns.meta); }
    }
    net_stream_close(&ns);
    printf("audio bytes=%ld metas=%d\n", total, metas);
    if (total > 10000 && metas >= 1) { printf("PASS\n"); return 0; }
    printf("FAIL\n");
    return 1;
}
