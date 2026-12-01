#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <sys/socket.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>
#include "utils.h"

int recv_to_buf(int fd, linebuf_t *lb)
{
    int r = recv(fd, lb->data + lb->len, MAX_LINE - lb->len, 0);
    if (r > 0)
        lb->len += r;
    return r;           /* 0 = bên kia đã đóng, < 0 = lỗi */
}

int next_line(linebuf_t *lb, char *out, int size)
{
    char *nl = memchr(lb->data, '\n', lb->len);
    if (!nl) {
        if (lb->len == MAX_LINE) {      /* đầy bộ đệm mà chưa có '\n': dòng quá dài */
            lb->len = 0;
            if (!lb->skip) {            /* báo lỗi 1 lần, rồi bỏ tiếp tới '\n' */
                lb->skip = 1;
                return -1;
            }
        }
        return 0;                       /* chưa đủ một dòng, chờ recv tiếp */
    }

    int used = nl - lb->data + 1;       /* số byte của dòng này, tính cả '\n' */
    if (lb->skip) {                     /* đây là đuôi của dòng quá dài: bỏ */
        memmove(lb->data, lb->data + used, lb->len - used);
        lb->len -= used;
        lb->skip = 0;
        return next_line(lb, out, size);
    }

    int n = used - 1;                   /* độ dài dòng, không tính '\n' */
    if (n > 0 && lb->data[n - 1] == '\r')
        n--;                            /* chấp nhận "\r\n" của telnet */
    if (n >= size)
        n = size - 1;
    memcpy(out, lb->data, n);
    out[n] = '\0';

    memmove(lb->data, lb->data + used, lb->len - used);
    lb->len -= used;
    return 1;
}

int send_line(int fd, const char *fmt, ...)
{
    char buf[MAX_LINE + 1];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, MAX_LINE, fmt, ap);
    va_end(ap);
    if (n < 0 || n >= MAX_LINE)
        return -1;
    buf[n++] = '\n';

    /* send() có thể gửi thiếu, nên lặp tới khi gửi hết */
    int sent = 0;
    while (sent < n) {
        int r = send(fd, buf + sent, n - sent, MSG_NOSIGNAL);
        if (r <= 0)
            return -1;
        sent += r;
    }
    return 0;
}

void random_hex(char *out, int len) {
    static const char HEX[] = "0123456789abcdef";
    unsigned char bytes[64];
    int n = (len + 1) / 2;

    int fd = open("/dev/urandom", O_RDONLY); // Chay tren win thi hinh nhu khong co cai nay
    if (fd < 0 || read(fd, bytes, n) != n) { 
        srand(time(NULL) ^ getpid());
        for (int i = 0; i < n; i++)
            bytes[i] = rand() & 0xff;
    }
    if (fd >= 0)
        close(fd);

    for (int i = 0; i < len; i++)
        out[i] = HEX[i % 2 ? bytes[i / 2] & 0x0f : bytes[i / 2] >> 4];
    out[len] = '\0';
}

void trim(char *s) {
    int n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n-1])) {
        s[--n] = '\0';
    }
    int i = 0;
    while (isspace((unsigned char)s[i]))
        i++;
    memmove(s, s + i, n - i + 1);
}

int split_words(char *s, char *words[], int max)
{
    int n = 0;
    for (char *w = strtok(s, " \t"); w && n < max; w = strtok(NULL, " \t"))
        words[n++] = w;
    return n;
}

const char *find_value(int n, char *words[], const char *key)
{
    int len = strlen(key);
    for (int i = 0; i < n; i++)
        if (strncmp(words[i], key, len) == 0 && words[i][len] == '=')
            return words[i] + len + 1;
    return NULL;
}