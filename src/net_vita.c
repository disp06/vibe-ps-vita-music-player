/* Networking for radio: HTTP and HTTPS. Plain http:// streams use a raw socket
 * with a hand-parsed response, so ICY 200 OK status lines, missing Content-Length
 * and other quirks of radio servers do not matter — sceHttp rejects those, which
 * is why streams that play fine on a PC were silent here. https:// streams go
 * through sceHttp (SSL) with every certificate check switched off, because the
 * Vita has no certificate store for most radio hosts. */
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/net/http.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <unistd.h>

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
    g_tmpl = sceHttpCreateTemplate("Vibe/1.2 (PS Vita)", SCE_HTTP_VERSION_1_1, 1);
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

/* ------------------------- raw socket stream ------------------------- */

/* scheme://host[:port]/path into its parts; port defaults per scheme */
static void split_url(const char *url, char *host, int hmax, char *port, int pmax, char *path, int pmax2, int *https) {
    const char *p = strstr(url, "://");
    *https = p && (p - url) == 5;
    p = p ? p + 3 : url;
    const char *slash = strchr(p, '/');
    const char *end = slash ? slash : p + strlen(p);
    const char *colon = memchr(p, ':', end - p);
    int hn = colon ? (int)(colon - p) : (int)(end - p);
    if (hn > hmax - 1) hn = hmax - 1;
    memcpy(host, p, hn);
    host[hn] = 0;
    if (colon) {
        int pn = (int)(end - colon - 1);
        if (pn > pmax - 1) pn = pmax - 1;
        memcpy(port, colon + 1, pn);
        port[pn] = 0;
    } else snprintf(port, pmax, *https ? "443" : "80");
    snprintf(path, pmax2, "%s", slash ? slash : "/");
}

/* case-insensitive substring search (newlib has no strcasestr) */
static const char *istr(const char *hay, const char *needle) {
    for (; *hay; hay++)
        if (!strncasecmp(hay, needle, strlen(needle))) return hay;
    return NULL;
}

/* buffered socket reader */
static int rx_fill(NetStream *s) {
    s->rx_len = s->rx_pos = 0;
    int n = (int)recv(s->fd, s->rx, sizeof s->rx, 0);
    if (n > 0) s->rx_len = n;
    return n;
}

static int rx_byte(NetStream *s, uint8_t *b) {
    if (s->rx_pos >= s->rx_len && rx_fill(s) <= 0) return -1;
    *b = s->rx[s->rx_pos++];
    return 1;
}

/* one CRLF-terminated line into out */
static int rx_line(NetStream *s, char *out, int max) {
    int o = 0;
    for (;;) {
        uint8_t b;
        if (rx_byte(s, &b) < 0) return -1;
        if (b == '\n') break;
        if (b != '\r' && o < max - 1) out[o++] = b;
    }
    out[o] = 0;
    return o;
}

/* case-insensitive header lookup in the raw response header block */
static int hdr_val(const char *hdrs, const char *name, char *out, int max) {
    size_t nl = strlen(name);
    const char *p = hdrs;
    while (p && *p) {
        const char *e = strchr(p, '\n');
        if (!e) e = p + strlen(p);
        if ((size_t)(e - p) > nl && !strncasecmp(p, name, nl) && p[nl] == ':') {
            const char *v = p + nl + 1;
            while (*v == ' ' || *v == '\t') v++;
            int n = (int)(e - v);
            while (n > 0 && (v[n - 1] == '\r' || v[n - 1] == ' ')) n--;
            if (n > max - 1) n = max - 1;
            memcpy(out, v, n);
            out[n] = 0;
            return 1;
        }
        p = *e ? e + 1 : NULL;
    }
    return 0;
}

/* opens a plain HTTP stream on a raw socket; accepts ICY 200 OK, follows up to
 * three redirects; returns the socket fd or -1 (the caller falls back to sceHttp) */
static int raw_stream_open(NetStream *s, const char *url) {
    char host[128], port[16], path[400], cur[512];
    snprintf(cur, sizeof cur, "%s", url);
    for (int redir = 0; redir < 4; redir++) {
        int https = 0;
        split_url(cur, host, sizeof host, port, sizeof port, path, sizeof path, &https);
        if (https) return -1; /* no raw TLS; let sceHttp handle it */
        struct addrinfo hints = {0}, *res = NULL;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host, port, &hints, &res) != 0 || !res) {
            g_err = -1;
            return -1;
        }
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
            g_err = -1;
            freeaddrinfo(res);
            return -1;
        }
        s->fd = -1; /* not connected yet; set after connect() */
        if (connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
            g_err = -1;
            freeaddrinfo(res);
            close(fd);
            return -1;
        }
        freeaddrinfo(res);
        s->fd = fd; /* the buffered reader reads through s->fd */
        struct timeval tv = {10, 0};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        char req[800];
        int rl = snprintf(req, sizeof req,
                          "GET %s HTTP/1.1\r\n"
                          "Host: %s:%s\r\n"
                          "User-Agent: Vibe/1.2 (PS Vita)\r\n"
                          "Accept: */*\r\n"
                          "Icy-MetaData: 1\r\n"
                          "Connection: close\r\n"
                          "\r\n",
                          path, host, port);
        int sent = 0;
        while (sent < rl) {
            int k = (int)send(fd, req + sent, rl - sent, 0);
            if (k <= 0) break;
            sent += k;
        }
        if (sent < rl) {
            close(fd);
            s->fd = -1;
            g_err = -1;
            return -1;
        }

        /* read the header block */
        char hdrs[8192];
        int hl = 0;
        for (;;) {
            uint8_t b;
            if (rx_byte(s, &b) < 0) break;
            if (hl < (int)sizeof hdrs - 1) hdrs[hl++] = (char)b;
            if (hl >= 4 && !memcmp(hdrs + hl - 4, "\r\n\r\n", 4)) break;
            if (hl >= 2 && !memcmp(hdrs + hl - 2, "\n\n", 2)) break;
        }
        hdrs[hl] = 0;
        if (hl <= 0) {
            close(fd);
            s->fd = -1;
            g_err = -1;
            return -1;
        }

        /* status line: "HTTP/1.x 200 OK" or "ICY 200 OK" — anything with 200 */
        char line[256];
        const char *eol = strpbrk(hdrs, "\r\n");
        int sl = eol ? (int)(eol - hdrs) : (int)strlen(hdrs);
        if (sl > (int)sizeof line - 1) sl = (int)sizeof line - 1;
        memcpy(line, hdrs, sl);
        line[sl] = 0;
        char *sp = strchr(line, ' ');
        int code = sp ? atoi(sp + 1) : 0;
        if (code == 0) {
            close(fd);
            s->fd = -1;
            g_err = -1;
            return -1;
        }
        if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
            char loc[512];
            close(fd);
            s->fd = -1;
            if (!hdr_val(hdrs, "location", loc, sizeof loc)) {
                g_err = code;
                return -1;
            }
            if (!strncmp(loc, "https://", 8)) {
                g_err = code;
                return -1; /* redirect to https — fall back to sceHttp */
            }
            if (loc[0] == '/') snprintf(cur, sizeof cur, "http://%s:%s%s", host, port, loc);
            else if (!strncmp(loc, "http://", 7)) snprintf(cur, sizeof cur, "%s", loc);
            else {
                /* relative to the current directory */
                char *last = strrchr(path, '/');
                snprintf(cur, sizeof cur, "http://%s:%s%.*s%s", host, port,
                         last ? (int)(last - path + 1) : 1, path, loc);
            }
            continue;
        }
        if (code != 200 && code != 206) {
            close(fd);
            s->fd = -1;
            g_err = code;
            return -1;
        }

        char v[32];
        s->metaint = 0;
        if (hdr_val(hdrs, "icy-metaint", v, sizeof v)) s->metaint = atoi(v);
        s->chunked = 0;
        s->chunk_done = 0;
        s->chunk_left = -1;
        if (hdr_val(hdrs, "transfer-encoding", v, sizeof v)) s->chunked = istr(v, "chunked") != NULL;
        return fd;
    }
    g_err = -1;
    return -1;
}

/* one chunked read into buf; returns bytes or 0 at the end of the stream */
static int raw_read(NetStream *s, uint8_t *buf, int n) {
    int got = 0;
    while (got < n) {
        if (s->chunk_done) break;
        if (s->chunked) {
            if (s->chunk_left == -1) {
                char line[64];
                if (rx_line(s, line, sizeof line) <= 0) {
                    s->chunk_done = 1;
                    break;
                }
                char *semi = strchr(line, ';');
                if (semi) *semi = 0;
                s->chunk_left = (int)strtol(line, NULL, 16);
                if (s->chunk_left < 0) s->chunk_left = 0;
                if (s->chunk_left == 0) {
                    /* last chunk: swallow trailer lines up to the blank one */
                    while (rx_line(s, line, sizeof line) > 0) {
                    }
                    s->chunk_done = 1;
                    break;
                }
                continue;
            }
            if (s->chunk_left == 0) {
                /* the CRLF after a chunk body */
                char line[8];
                rx_line(s, line, sizeof line);
                s->chunk_left = -1;
                continue;
            }
        }
        if (s->rx_pos >= s->rx_len && rx_fill(s) <= 0) {
            /* a live stream just stops being served on errors; treat as end */
            s->chunk_done = 1;
            break;
        }
        int avail = s->rx_len - s->rx_pos, want = n - got;
        if (s->chunked && want > s->chunk_left) want = s->chunk_left;
        if (want > avail) want = avail;
        memcpy(buf + got, s->rx + s->rx_pos, want);
        s->rx_pos += want;
        got += want;
        if (s->chunked) {
            s->chunk_left -= want;
            if (s->chunk_left == 0) s->chunk_left = 0; /* next pass consumes the CRLF */
        }
    }
    return got;
}

/* ------------------------- stream interface ------------------------- */

void net_stream_close(NetStream *s) {
    if (s->fd >= 0) close(s->fd);
    s->fd = -1;
    close_ids(s->conn, s->req);
    s->conn = s->req = 0;
}

int net_stream_open(NetStream *s, const char *url, int *status) {
    memset(s, 0, sizeof *s);
    s->fd = -1;
    if (net_init() != 0) return -1;
    /* plain http: raw socket first — it tolerates ICY 200 OK and other radio
     * server quirks that sceHttp rejects */
    if (!strncmp(url, "http://", 7)) {
        int fd = raw_stream_open(s, url);
        if (fd >= 0) {
            s->fd = fd;
            s->to_meta = s->metaint;
            return 0;
        }
    }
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

/* one level below the ICY metadata handling: the raw socket or sceHttp */
static int stream_read(NetStream *s, uint8_t *buf, int n) {
    if (s->fd >= 0) return raw_read(s, buf, n);
    return sceHttpReadData(s->req, buf, n);
}

static int read_full(NetStream *s, uint8_t *b, int n) {
    int got = 0;
    while (got < n) {
        int r = stream_read(s, b + got, n - got);
        if (r <= 0) return got > 0 ? got : r;
        got += r;
    }
    return got;
}

int net_stream_read(NetStream *s, uint8_t *buf, int n) {
    if (s->metaint <= 0) return stream_read(s, buf, n);
    if (s->to_meta == 0) {
        uint8_t len = 0;
        if (read_full(s, &len, 1) <= 0) return 0;
        int ml = len * 16;
        if (ml > 0) {
            uint8_t mb[256 * 16];
            if (read_full(s, mb, ml) < ml) return 0;
            memcpy(s->meta, mb, ml);
            s->meta[ml] = 0;
            s->meta_len = ml;
            s->meta_new = 1;
        }
        s->to_meta = s->metaint;
    }
    int want = n < s->to_meta ? n : s->to_meta;
    int r = stream_read(s, buf, want);
    if (r > 0) s->to_meta -= r;
    return r;
}
