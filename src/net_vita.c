/* Networking for radio: sceNet + sceHttp (HTTP and HTTPS). Certificates are not
 * checked, because the Vita has no certificate store for most radio hosts. */
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/net/http.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#define POOL (1024 * 1024)
#define TIMEOUT (10 * 1000 * 1000)

static int g_up, g_tmpl = -1, g_err;

int net_error(void) { return g_err; }

int net_init(void) {
    if (g_up) return 0;
    sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    sceSysmoduleLoadModule(SCE_SYSMODULE_SSL);
    sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP);
    sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
    SceNetInitParam np;
    np.memory = malloc(POOL);
    np.size = POOL;
    np.flags = 0;
    int r = np.memory ? sceNetInit(&np) : -1;
    if (r < 0) {
        g_err = r;
        return -1;
    }
    sceNetCtlInit();
    r = sceHttpInit(POOL);
    if (r < 0) {
        g_err = r;
        return -1;
    }
    /* radio servers often use certificates or TLS settings the Vita rejects, so
     * every certificate check is switched off */
    sceHttpsDisableOption(SCE_HTTPS_FLAG_SERVER_VERIFY | SCE_HTTPS_FLAG_CLIENT_VERIFY | SCE_HTTPS_FLAG_CN_CHECK |
                          SCE_HTTPS_FLAG_NOT_AFTER_CHECK | SCE_HTTPS_FLAG_NOT_BEFORE_CHECK |
                          SCE_HTTPS_FLAG_KNOWN_CA_CHECK);
    g_tmpl = sceHttpCreateTemplate("Vibe/1.1 (PS Vita)", SCE_HTTP_VERSION_1_1, 1);
    if (g_tmpl < 0) {
        g_err = g_tmpl;
        return -1;
    }
    g_up = 1;
    return 0;
}

int net_online(void) {
    if (net_init() != 0) return 0;
    int st = 0;
    if (sceNetCtlInetGetState(&st) < 0) return 0;
    return st == SCE_NETCTL_STATE_CONNECTED;
}

static int open_req(int *conn, int *req, const char *url) {
    *conn = sceHttpCreateConnectionWithURL(g_tmpl, url, 1);
    if (*conn < 0) {
        g_err = *conn;
        return *conn;
    }
    *req = sceHttpCreateRequestWithURL(*conn, SCE_HTTP_METHOD_GET, url, 0);
    if (*req < 0) {
        g_err = *req;
        sceHttpDeleteConnection(*conn);
        return *req;
    }
    sceHttpSetAutoRedirect(*req, 1);
    sceHttpSetConnectTimeOut(*conn, TIMEOUT);
    sceHttpSetRecvTimeOut(*conn, TIMEOUT);
    return 0;
}

static int send_req(int req, int *status) {
    int r = sceHttpSendRequest(req, NULL, 0);
    if (r < 0) {
        g_err = r;
        return r;
    }
    int code = 0;
    r = sceHttpGetStatusCode(req, &code);
    if (status) *status = code;
    if (r < 0) {
        g_err = r;
        return r;
    }
    if (code == SCE_HTTP_STATUS_CODE_OK) return 0;
    g_err = code;
    return -1;
}

static void close_ids(int conn, int req) {
    if (req > 0) sceHttpDeleteRequest(req);
    if (conn > 0) sceHttpDeleteConnection(conn);
}

int net_get(const char *url, char *buf, int max, int *status) {
    if (net_init() != 0) return -1;
    int conn = 0, req = 0;
    if (open_req(&conn, &req, url) < 0) return -1;
    if (send_req(req, status) < 0) {
        close_ids(conn, req);
        return -1;
    }
    int len = 0;
    while (len < max - 1) {
        int n = sceHttpReadData(req, buf + len, max - 1 - len);
        if (n <= 0) break;
        len += n;
    }
    buf[len] = 0;
    close_ids(conn, req);
    return len;
}

void net_stream_close(NetStream *s) {
    close_ids(s->conn, s->req);
    s->conn = s->req = 0;
}

int net_stream_open(NetStream *s, const char *url, int *status) {
    memset(s, 0, sizeof *s);
    if (net_init() != 0) return -1;
    if (open_req(&s->conn, &s->req, url) < 0) return -1;
    sceHttpAddRequestHeader(s->req, "Icy-MetaData", "1", SCE_HTTP_HEADER_OVERWRITE);
    if (send_req(s->req, status) < 0) {
        net_stream_close(s);
        return -1;
    }
    char *hdr = NULL;
    unsigned hl = 0;
    if (sceHttpGetAllResponseHeaders(s->req, &hdr, &hl) >= 0 && hdr) {
        const char *v = NULL;
        unsigned vl = 0;
        if (sceHttpParseResponseHeader(hdr, hl, "icy-metaint", &v, &vl) >= 0 && v && vl > 0 && vl < 16) {
            char tmp[16];
            memcpy(tmp, v, vl);
            tmp[vl] = 0;
            s->metaint = atoi(tmp);
        }
    }
    s->to_meta = s->metaint;
    return 0;
}

static int read_full(int req, uint8_t *b, int n) {
    int got = 0;
    while (got < n) {
        int r = sceHttpReadData(req, b + got, n - got);
        if (r <= 0) return got > 0 ? got : r;
        got += r;
    }
    return got;
}

int net_stream_read(NetStream *s, uint8_t *buf, int n) {
    if (s->metaint <= 0) return sceHttpReadData(s->req, buf, n);
    if (s->to_meta == 0) {
        uint8_t len = 0;
        if (read_full(s->req, &len, 1) <= 0) return 0;
        int ml = len * 16;
        if (ml > 0) {
            uint8_t mb[256 * 16];
            if (read_full(s->req, mb, ml) < ml) return 0;
            memcpy(s->meta, mb, ml);
            s->meta[ml] = 0;
            s->meta_len = ml;
            s->meta_new = 1;
        }
        s->to_meta = s->metaint;
    }
    int want = n < s->to_meta ? n : s->to_meta;
    int r = sceHttpReadData(s->req, buf, want);
    if (r > 0) s->to_meta -= r;
    return r;
}
