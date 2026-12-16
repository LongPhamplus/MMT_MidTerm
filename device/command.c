#include<string.h>
#include <time.h>

#include "utils.h"
#include "device.h"

#define LOCK_FAILS 5
#define LOCK_SEC   60

typedef void (*cmd_fn)(int fd, device_t *d, int n, char *w[]);

static void cmd_hello(int fd)
{
    send_line(fd, "200 OK devices=%d server=device_sim", g_ndevices);
}

static void cmd_connect(int fd, int n, char *w[]) {
    if (n != 4) {
        send_line(fd, "400 BAD_REQUEST connect <ip> <port> <password>");
        return;
    }
    device_t *d = find_device(w[1]);
    if (!d) {
        send_line(fd, "404 NOT_FOUND device %s", w[1]);
        return;
    }
    time_t now = time(NULL);
    if (d->lock_until > now) {
        send_line(fd, "423 LOCKED %d", (int)(d->lock_until - now));
        return;
    }
    if (strcmp(w[3], d->password) != 0) {
        d->fails++;
        dev_log(d, w[2], "CONNECT sai mat khau (lan %d)", d->fails);
        if (d->fails >= LOCK_FAILS) {
            d->fails = 0;
            d->lock_until = now + LOCK_SEC;
            dev_log(d, "auto", "khoa %d giay", LOCK_SEC);
            send_line(fd, "423 LOCKED %d", LOCK_SEC);
        } else {
            send_line(fd, "401 AUTH_FAILED left=%d", LOCK_FAILS - d->fails);
        }
        return;
    }

     /* Đúng mật khẩu: cấp token mới. Hết ô thì ghi đè ô 0. */
    d->fails = 0;
    int slot = 0;
    for (int i = 0; i < MAX_TOKENS; i++)
        if (d->tokens[i][0] == '\0') {
            slot = i;
            break;
        }
    random_hex(d->tokens[slot], TOKEN_LEN);
    dev_log(d, w[2], "CONNECT thanh cong");
    send_line(fd, "200 OK token=%s type=%s name=%s", d->tokens[slot], type_name(d->type), d->name);
}

// Các lệnh cần tới token
static device_t *check_token(int fd, int n, char *w[], int *slot)
{
    if (n < 3) {
        send_line(fd, "400 BAD_REQUEST usage: %s <id> <token> ...", w[0]);
        return NULL;
    }
    device_t *d = find_device(w[1]);
    if (!d) {
        send_line(fd, "404 NO_SUCH_DEVICE");
        return NULL;
    }
    for (int i = 0; i < MAX_TOKENS; i++) {
        if (d->tokens[i][0] != '\0' && strcmp(d->tokens[i], w[2]) == 0) {
            *slot = i;
            return d;
        }
    }
    send_line(fd, "403 INVALID_TOKEN");
    return NULL;
}

/* Ghép "key=value" của thiết bị vào buf (dùng cho INFO) */
static void device_info(device_t *d, char *buf, int size)
{
    int len = snprintf(buf, size, "id=%s type=%s name=%s power=%s mode=%s",
                       d->id, type_name(d->type), d->name,
                       d->power ? "ON" : "OFF", d->manual ? "MANUAL" : "AUTO");
    for (int k = 0; param_name(d->type, k); k++)
        len += snprintf(buf + len, size - len, " %s=%g", param_name(d->type, k), d->param[k]);

    char t[128];
    switch (d->type) {
    case ENV_SENSOR:
        snprintf(buf + len, size - len, " temp=%.1f humidity=%.1f", g_temp, g_humidity);
        break;
    case EGG_COUNTER:
        snprintf(buf + len, size - len, " eggs=%d collected=%d", (int)d->eggs, d->collected);
        break;
    case FEEDER:
    case WATERER:
        times_to_str(d, t, sizeof t);
        snprintf(buf + len, size - len, " times=%s today=%.1f", t, d->today);
        break;
    case FAN:
    case HEATER:
        snprintf(buf + len, size - len, " running=%d temp=%.1f run_minutes=%d", d->running, g_temp, d->run_minutes);
        break;
    case MISTER:
        snprintf(buf + len, size - len, " running=%d humidity=%.1f water_used=%.1f", d->running, g_humidity, d->water_used);
        break;
    }
}

static void cmd_info(int fd, device_t *d, int n, char *w[])
{
    (void)n; (void)w;
    char info[MAX_LINE - 16];
    device_info(d, info, sizeof info);
    send_line(fd, "200 OK %s", info);
}

static struct {
    const char *name;
    cmd_fn      fn;
} COMMANDS[] = {
    { "INFO", cmd_info },
};

int handle_command(int fd, char *line) {
    char *w[MAX_WORDS];
    int n = split_words(line, w, MAX_WORDS);
    if (n == 0) {
        send_line(fd, "400 BAD_REQUEST empty");
        return 0;
    }

    if (strcmp(w[0], "HELLO") == 0) {
        cmd_hello(fd);
        return 0;
    }
    if (strcmp(w[0], "BYE") == 0) {
        send_line(fd, "200 OK");
        return 1;
    }
    if (strcmp(w[0], "CONNECT") == 0) {
        cmd_connect(fd, n, w);
        return 0;
    }

    /* DISCONNECT: huỷ token đang dùng */
    int slot;
    if (strcmp(w[0], "DISCONNECT") == 0) {
        device_t *d = check_token(fd, n, w, &slot);
        if (d) {
            d->tokens[slot][0] = '\0';
            dev_log(d, "app", "DISCONNECT");
            send_line(fd, "200 OK");
        }
        return 0;
    }

    for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
        if (strcmp(w[0], COMMANDS[i].name) == 0) {
            device_t *d = check_token(fd, n, w, &slot);
            if (d)
                COMMANDS[i].fn(fd, d, n, w);
            return 0;
        }
    }
    send_line(fd, "400 BAD_REQUEST unknown_command");
    return 0;
}