#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include "common.h"
#include "controller.h"

#define MAX_SESSIONS 32

typedef struct {
    int       used;
    char      id[16];
    int       fd;
    linebuf_t lb;
    char      token[TOKEN_LEN + 1];
} session_t;

static session_t sessions[MAX_SESSIONS];

static int tcp_connect(const char *ip, int port)
{
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1)
        return -1;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* Chờ đủ một dòng, tối đa timeout_ms. Trả 1 = có dòng, 0 = mất kết nối, -1 = hết giờ */
static int read_line(int fd, linebuf_t *lb, char *out, int size, int timeout_ms)
{
    for (;;) {
        if (next_line(lb, out, size) == 1)      /* có thể đã có sẵn trong bộ đệm */
            return 1;
        fd_set rs;
        FD_ZERO(&rs);
        FD_SET(fd, &rs);
        struct timeval tv = {timeout_ms / 1000, timeout_ms % 1000 * 1000};
        if (select(fd + 1, &rs, NULL, NULL, &tv) <= 0)
            return -1;
        if (recv_to_buf(fd, lb) <= 0)
            return 0;
    }
}

static void close_session(session_t *s)
{
    if (s->fd >= 0)
        close(s->fd);
    s->used = 0;
    s->fd = -1;
}

/* Gửi một dòng, nhận một dòng. Trả mã phản hồi (200, 404...) hoặc -1 nếu lỗi mạng. */
static int request(session_t *s, char *resp, int size, const char *line)
{
    resp[0] = '\0';
    if (send_line(s->fd, "%s", line) < 0) {
        printf("[LOI] Mat ket noi toi thiet bi\n");
        close_session(s);
        return -1;
    }
    int r = read_line(s->fd, &s->lb, resp, size, TIMEOUT_MS);
    if (r != 1) {
        /* Hết giờ cũng đóng kết nối: nếu phản hồi đến muộn, nó sẽ bị
         * đọc nhầm thành phản hồi của lệnh sau. */
        printf("[LOI] %s\n", r == 0 ? "Thiet bi da dong ket noi" : "Thiet bi khong phan hoi (qua 3 giay)");
        close_session(s);
        return -1;
    }
    return atoi(resp);
}

static session_t *find_session(const char *id)
{
    for (int i = 0; i < MAX_SESSIONS; i++)
        if (sessions[i].used && strcmp(sessions[i].id, id) == 0)
            return &sessions[i];
    return NULL;
}

int is_connected(const char *id)
{
    return find_session(id) != NULL;
}

/* Kết nối + đăng nhập (hỏi mật khẩu). Trả 0 nếu thành công. */
int dev_login(coop_dev_t *dev)
{
    if (find_session(dev->id))
        return 0; /* đã đăng nhập từ trước */

    session_t *s = NULL;
    for (int i = 0; i < MAX_SESSIONS && !s; i++)
        if (!sessions[i].used)
            s = &sessions[i];
    if (!s) {
        printf("[LOI] Qua nhieu phien\n");
        return -1;
    }

    int fd = tcp_connect(dev->ip, dev->port);
    if (fd < 0) {
        printf("[LOI] Khong ket noi duoc %s:%d (device_sim da chay chua?)\n", dev->ip, dev->port);
        return -1;
    }
    memset(s, 0, sizeof *s);
    s->used = 1;
    s->fd = fd;
    snprintf(s->id, sizeof s->id, "%s", dev->id);

    for (;;) {
        char pass[64], line[MAX_LINE], resp[MAX_LINE];
        ask("Mat khau (Enter = huy): ", pass, sizeof pass);
        if (pass[0] == '\0' || strchr(pass, ' ')) {
            close_session(s);
            return -1;
        }
        snprintf(line, sizeof line, "CONNECT %s %s %s", dev->id, g_app_id, pass);
        int code = request(s, resp, sizeof resp, line);
        if (code == 200) {
            char *w[MAX_WORDS];
            int n = split_words(resp, w, MAX_WORDS);
            const char *tok = find_value(n, w, "token");
            snprintf(s->token, sizeof s->token, "%s", tok ? tok : "");
            printf("[OK] Da ket noi %s\n", dev->id);
            return 0;
        }
        if (code < 0)
            return -1;  /* request đã đóng phiên */
        printf("[LOI] %s\n", resp);
        if (code != 401) {  /* 404, 423 LOCKED...: thôi không hỏi lại */
            close_session(s);
            return -1;
        }
    }
}

/* Gửi "<cmd> <id> <token> <args>". Trả mã phản hồi hoặc -1. */
int dev_cmd(coop_dev_t *dev, char *resp, int size, const char *cmd, const char *args)
{
    session_t *s = find_session(dev->id);
    if (!s) {
        printf("[LOI] Chua ket noi %s\n", dev->id);
        return -1;
    }
    char line[MAX_LINE];
    snprintf(line, sizeof line, "%s %s %s %s", cmd, dev->id, s->token, args ? args : "");
    trim(line);
    int code = request(s, resp, size, line);
    if (code == 403) {
        /* App khác đã đổi mật khẩu, hoặc token bị huỷ: phải đăng nhập lại */
        printf("[!] Phien lam viec khong con hieu luc (mat khau da bi doi?). Hay ket noi lai.\n");
        close_session(s);
    }
    return code;
}

/* Đọc thêm một dòng (cho phản hồi nhiều dòng của LOG). Trả 1 nếu có. */
int dev_read_line(coop_dev_t *dev, char *out, int size)
{
    session_t *s = find_session(dev->id);
    if (!s)
        return 0;
    if (read_line(s->fd, &s->lb, out, size, TIMEOUT_MS) != 1) {
        close_session(s);
        return 0;
    }
    return 1;
}

/* DISCONNECT: huỷ token rồi đóng kết nối */
void dev_logout(coop_dev_t *dev)
{
    char resp[MAX_LINE];
    if (dev_cmd(dev, resp, sizeof resp, "DISCONNECT", NULL) == 200)
        printf("[OK] Da ngat ket noi %s\n", dev->id);
    session_t *s = find_session(dev->id);
    if (s)
        close_session(s);
}

/* Khi thoát chương trình: gửi BYE cho mọi phiên */
void close_all_sessions(void)
{
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (sessions[i].used) {
            send_line(sessions[i].fd, "BYE");
            close_session(&sessions[i]);
        }
    }
}