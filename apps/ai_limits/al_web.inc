// AI LIMITS: the setup page of the board, http://<board>:8349/ (only while the app is open; the worker task
// serves it). The two logins: get a login link (the board makes it with PKCE), sign in on the phone or the
// PC, paste the result. The page never gets a token: GET /s gives only the states.
//   GET  /         the page            GET  /s        {"c":{"conn":0|1|2,"plan":"PRO"},"o":{...}}
//   POST /c/start  {"url": the login link of Claude}    POST /o/start   the same for ChatGPT
//   POST /c/code   the paste (text) -> {"ok":true|false,"msg":"..."}    POST /o/code
//   POST /c/off    the board forgets the login          POST /o/off

#define WEB_PORT 8349

// (single quotes only: the page is a C string)
static const char AL_PAGE[] =
        "<!doctype html><html><head><meta charset=utf-8><meta name=viewport "
        "content='width=device-width,initial-scale=1'>"
        "<title>AI LIMITS</title><style>"
        "body{margin:0;background:#04060c;color:#f6f7fb;font:16px/1.45 system-ui,-apple-system,'Segoe "
        "UI',Roboto,sans-serif}"
        "main{max-width:560px;margin:0 auto;padding:18px 16px 40px}h1{font-size:24px;margin:6px 0 "
        "2px;letter-spacing:.5px}"
        ".sub{color:#9299b0;font-size:14px;margin:0 0 "
        "6px}.card{background:#10141f;border-radius:16px;padding:16px;margin:16px 0}"
        ".hd{display:flex;align-items:center;gap:10px}.dot{width:12px;height:12px;border-radius:6px;flex:none}"
        ".nm{font-size:19px;font-weight:700}.st{margin-left:auto;font-size:13px;padding:4px "
        "10px;border-radius:12px;"
        "background:#1e2436;color:#c9cede;white-space:nowrap}.st.ok{background:#14361f;color:#7ee2a0}"
        ".st.bad{background:#3a1717;color:#ff9b9b}ol{padding-left:22px;margin:12px 0 "
        "4px;color:#c9cede;font-size:15px}"
        "li{margin:10px 0}button{background:#2a3350;color:#fff;border:0;border-radius:10px;padding:11px "
        "16px;font-size:15px;"
        "cursor:pointer;margin-top:8px}a.lk{display:inline-block;margin-top:10px;color:#8fb4ff;font-size:16px;"
        "font-weight:600}"
        "textarea{width:100%;box-sizing:border-box;min-height:84px;margin-top:8px;background:#0a0d16;color:#"
        "f6f7fb;"
        "border:1px solid #2a3350;border-radius:10px;padding:10px;font:13px ui-monospace,monospace}"
        ".msg{font-size:14px;margin-top:8px;min-height:18px}.msg.ok{color:#7ee2a0}.msg.bad{color:#ff9b9b}"
        ".off{background:none;color:#9299b0;padding:6px 0;font-size:13px;text-decoration:underline}"
        ".note{color:#6b7391;font-size:13px}</style></head><body><main><h1>AI LIMITS</h1>"
        "<p class=sub>Connect this board to your plans. The board signs in with a login of its own and shows "
        "your usage "
        "limits. This page never sees your password or a token. Keep the app open on the board while you "
        "connect.</p>"
        "<div id=c class=card></div><div id=o class=card></div>"
        "<p class=note>The board keeps its logins in its own storage. Disconnect removes them from the board.</p>"
        "</main><script>"
        "const P={c:{n:'Claude',col:'#d97757',s:['Get the login link, open it, and sign in to Claude.',"
        "'At the end Claude shows a code. Copy it.','Paste the code here, then tap Connect.']},"
        "o:{n:'ChatGPT',col:'#2dbe96',s:['Get the login link, open it, and sign in to ChatGPT.',"
        "'At the end the browser opens a page that does not load (localhost:1455). That is correct: copy the "
        "whole "
        "address from the address bar.','Paste the address here, then tap Connect.']}};"
        "const $=i=>document.getElementById(i);"
        "function build(k){const a=P[k];$(k).innerHTML=`<div class=hd><span class=dot "
        "style='background:${a.col}'></span>"
        "<span class=nm>${a.n}</span><span class=st id=${k}s>...</span></div><ol><li>${a.s[0]}<br>"
        "<button onclick=link('${k}')>Get the login link</button><br><a class=lk id=${k}l target=_blank "
        "rel=noopener></a>"
        "</li><li>${a.s[1]}</li><li>${a.s[2]}<textarea id=${k}t placeholder='Paste here'></textarea>"
        "<button onclick=send('${k}')>Connect</button></li></ol><div class=msg id=${k}m></div>"
        "<button class=off id=${k}x onclick=off('${k}')>Disconnect this board</button>`}"
        "async function api(p,b){const r=await fetch(p,b===undefined?{}:{method:'POST',body:b});return r.json()}"
        "function msg(k,t,ok){const m=$(k+'m');m.textContent=t;m.className='msg '+(ok?'ok':'bad')}"
        "async function stat(){try{const s=await api('/s');for(const k of ['c','o']){const v=s[k],e=$(k+'s');"
        "e.textContent=v.conn==1?'Connected'+(v.plan?' - '+v.plan:''):v.conn==2?'Sign in again':'Not connected';"
        "e.className='st "
        "'+(v.conn==1?'ok':v.conn==2?'bad':'');$(k+'x').style.display=v.conn?'':'none'}}catch(e){}}"
        "async function link(k){msg(k,'');try{const j=await api('/'+k+'/start','');const l=$(k+'l');l.href=j.url;"
        "l.textContent='Open the '+P[k].n+' login'}catch(e){msg(k,'The board does not answer. Is the app "
        "open?',0)}}"
        "async function send(k){const v=$(k+'t').value.trim();if(!v){msg(k,'Paste it first.',0);return}"
        "msg(k,'Connecting...',1);try{const j=await api('/'+k+'/code',v);msg(k,j.msg,j.ok);"
        "if(j.ok){$(k+'t').value='';$(k+'l').textContent=''}stat()}"
        "catch(e){msg(k,'The board does not answer. Is the app open?',0)}}"
        "async function off(k){if(!confirm('Disconnect '+P[k].n+' from this board?'))return;"
        "await api('/'+k+'/off','');msg(k,'Disconnected.',1);stat()}"
        "build('c');build('o');stat();setInterval(stat,5000);"
        "</script></body></html>";

static char s_wout[sizeof AL_PAGE + 64];

static int status_json(char *out, int cap)
{
    int o = snprintf(out, (size_t)cap, "{");
    for (int ac = 0; ac < AC_N; ac++) {
        const al_acct_t *a = &s_ac[ac];
        char pl[40];
        j_esc(a->plan, pl, sizeof pl);
        o += snprintf(out + o, (size_t)(cap - o), "%s\"%c\":{\"conn\":%d,\"plan\":\"%s\"}", ac ? "," : "",
                      ac == AC_CLAUDE ? 'c' : 'o', a->rt[0] ? (a->rejected ? 2 : 1) : 0, pl);
    }
    return o + snprintf(out + o, (size_t)(cap - o), "}");
}

// One request (method 'G' or 'P'): the answer into s_wout. The HTTP status.
static int web_route(char m, const char *path, char *body, const char **ctype, int *olen)
{
    *ctype = "application/json";
    if (!device_guard_setup_allowed()) {
        *olen = snprintf(s_wout, sizeof s_wout, "{\"error\":\"Unlock admin access on the board\"}");
        return 403;
    }
    if (m == 'G' && (!strcmp(path, "/") || !strcmp(path, "/index.html"))) {
        *ctype = "text/html; charset=utf-8";
        memcpy(s_wout, AL_PAGE, sizeof AL_PAGE);
        *olen = (int)sizeof AL_PAGE - 1;
        return 200;
    }
    if (m == 'G' && !strcmp(path, "/s")) {
        *olen = status_json(s_wout, sizeof s_wout);
        return 200;
    }
    if (m == 'P' && path[0] == '/' && (path[1] == 'c' || path[1] == 'o') && path[2] == '/') {
        const int ac = path[1] == 'c' ? AC_CLAUDE : AC_OPENAI;
        const char *op = path + 3;
        if (!strcmp(op, "start")) {
            static char url[800], e[900];  // (static: the worker stack also holds TLS)
            if (!auth_link(ac, url, sizeof url)) {
                return 500;
            }
            j_esc(url, e, sizeof e);
            *olen = snprintf(s_wout, sizeof s_wout, "{\"url\":\"%s\"}", e);
            return 200;
        }
        if (!strcmp(op, "code")) {
            char msg[200], e[260];
            const bool ok = auth_finish(ac, body, msg, sizeof msg);
            if (ok) {
                al_run_t *u = &s_run[ac];
                memset(&u->src, 0, sizeof u->src);
                u->src.busy = 1;
                u->fails = 0;
                u->next_ms = 0;  // (the first round at once)
            }
            publish();
            j_esc(msg, e, sizeof e);
            *olen = snprintf(s_wout, sizeof s_wout, "{\"ok\":%s,\"msg\":\"%s\"}", ok ? "true" : "false", e);
            return 200;
        }
        if (!strcmp(op, "off")) {
            memset(&s_ac[ac], 0, sizeof s_ac[ac]);
            memset(&s_run[ac], 0, sizeof s_run[ac]);
            queue_save();
            publish();
            *olen = snprintf(s_wout, sizeof s_wout, "{\"ok\":true}");
            return 200;
        }
    }
    *olen = snprintf(s_wout, sizeof s_wout, "{\"error\":\"not found\"}");
    return 404;
}

#ifdef ESP_PLATFORM
static int s_lsock = -1;
static char s_wreq[6144];  // a request (the paste of ChatGPT: about 1 KB)

static void web_close(void)
{
    if (s_lsock >= 0) {
        lwip_close(s_lsock);
    }
    s_lsock = -1;
}

static bool web_open(void)
{
    if (s_lsock >= 0) {
        return true;
    }
    const int s = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) {
        return false;
    }
    int on = 1;
    lwip_setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    struct sockaddr_in a = {
            .sin_family = AF_INET, .sin_port = lwip_htons(WEB_PORT), .sin_addr.s_addr = lwip_htonl(INADDR_ANY)};
    if (lwip_bind(s, (struct sockaddr *)&a, sizeof a) < 0 || lwip_listen(s, 2) < 0) {
        lwip_close(s);
        return false;
    }
    s_lsock = s;
    return true;
}

static void web_send(int c, const char *p, int n)
{
    while (n > 0) {
        const int w = lwip_send(c, p, (size_t)n, 0);
        if (w <= 0) {
            return;
        }
        p += w;
        n -= w;
    }
}

// the value of a header in the head of a request (no case), or NULL
static const char *hdr_val(const char *head, const char *name)
{
    const size_t n = strlen(name);
    for (const char *l = strstr(head, "\r\n"); l && l[2]; l = strstr(l + 2, "\r\n")) {
        const char *k = l + 2;
        bool same = true;
        for (size_t i = 0; i < n && same; i++) {
            char x = k[i], y = name[i];
            if (x >= 'A' && x <= 'Z') {
                x += 32;
            }
            if (y >= 'A' && y <= 'Z') {
                y += 32;
            }
            same = x == y;
        }
        if (same && k[n] == ':') {
            return k + n + 1;
        }
    }
    return NULL;
}

static void web_handle(int c)
{
    struct timeval tv = {.tv_sec = 3, .tv_usec = 0};
    lwip_setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    int n = 0, head = -1, clen = 0;
    while (n < (int)sizeof s_wreq - 1) {
        const int r = lwip_recv(c, s_wreq + n, sizeof s_wreq - 1 - (size_t)n, 0);
        if (r <= 0) {
            break;
        }
        n += r;
        s_wreq[n] = 0;
        if (head < 0) {
            const char *e = strstr(s_wreq, "\r\n\r\n");
            if (e) {
                head = (int)(e - s_wreq) + 4;
                const char *cl = hdr_val(s_wreq, "Content-Length");
                clen = cl ? atoi(cl) : 0;
                if (clen < 0 || head + clen > (int)sizeof s_wreq - 1) {
                    clen = (int)sizeof s_wreq - 1 - head;
                }
            }
        }
        if (head >= 0 && n >= head + clen) {
            break;
        }
    }
    if (head < 0) {
        return;
    }
    char *body = s_wreq + head;
    body[n - head < clen ? n - head : clen] = 0;
    const char m = !strncmp(s_wreq, "GET ", 4) ? 'G' : !strncmp(s_wreq, "POST ", 5) ? 'P' : 0;
    char path[48] = "";
    const char *p = strchr(s_wreq, ' ');
    int k = 0;
    if (p) {
        for (p++; *p && *p != ' ' && *p != '?' && k < (int)sizeof path - 1; p++) {
            path[k++] = *p;
        }
    }
    path[k] = 0;
    const char *ctype;
    int olen = 0;
    const int st = m ? web_route(m, path, body, &ctype, &olen) : 405;
    if (!m) {
        olen = 0, ctype = "text/plain";
    }
    char h[200];
    const int hn = snprintf(h, sizeof h,
                            "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-store"
                            "\r\nConnection: close\r\n\r\n",
                            st,
                            st == 200   ? "OK"
                            : st == 404 ? "Not Found"
                                        : "Error",
                            ctype, olen);
    web_send(c, h, hn);
    web_send(c, s_wout, olen);
}

// wait for a request at most ms, and serve it
static void web_poll(int ms)
{
    if (s_lsock < 0 && !web_open()) {
        vTaskDelay(pdMS_TO_TICKS(ms));
        return;
    }
    fd_set rf;
    FD_ZERO(&rf);
    FD_SET(s_lsock, &rf);
    struct timeval tv = {.tv_sec = 0, .tv_usec = ms * 1000};
    if (lwip_select(s_lsock + 1, &rf, NULL, NULL, &tv) > 0 && FD_ISSET(s_lsock, &rf)) {
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        const int c = lwip_accept(s_lsock, (struct sockaddr *)&from, &fl);
        if (c >= 0) {
            web_handle(c);
            lwip_shutdown(c, SHUT_RDWR);
            lwip_close(c);
        }
    }
}
#endif
