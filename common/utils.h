#include <stddef.h>

#ifndef UTIL_H
#define UTIL_H

#define MAX_LINE 1024
#define TCP_PORT 7000
#define UDP_PORT 9999
#define MAX_WORDS 32
#define TOKEN_LEN 32
#define TIMEOUT_MS 3000

typedef struct {
    char data[MAX_LINE];
    int len;
    int skip;
} linebuf_t;

int send_line(int fd, const char *fmt, ...);               
int recv_to_buf(int fd, linebuf_t *lb);                   
int next_line(linebuf_t *lb, char *out, int size);

void random_hex(char *out, int len);
void trim(char *s);
int split_words(char *s, char *words[], int max);
const char *find_value(int n, char *words[], const char *key);
#endif