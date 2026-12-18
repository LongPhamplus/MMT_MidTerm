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

/* POWER <id> <token> ON|OFF */
static void cmd_power(int fd, device_t *d, int n, char *w[])
{
    if (n != 4 || (strcmp(w[3], "ON") != 0 && strcmp(w[3], "OFF") != 0)) {
        send_line(fd, "400 BAD_REQUEST usage: POWER <id> <token> ON|OFF");
        return;
    }
    d->power = strcmp(w[3], "ON") == 0;
    if (!d->power)
        d->running = 0;             /* tắt nguồn thì dừng hẳn */
    save_devices();
    dev_log(d, "app", "nguon %s", w[3]);
    send_line(fd, "200 OK power=%s", w[3]);
}

/* SET <id> <token> k1=v1 [k2=v2 ...]
 * Thử trên bản sao, hợp lệ hết mới áp dụng: một key sai thì không key nào bị đổi. */
static void cmd_set(int fd, device_t *d, int n, char *w[])
{
    if (n < 4) {
        send_line(fd, "400 BAD_REQUEST usage: SET <id> <token> key=value ...");
        return;
    }
    device_t copy = *d;
    char done[MAX_LINE - 16] = "";
    for (int i = 3; i < n; i++) {
        char *eq = strchr(w[i], '=');
        if (!eq) {
            send_line(fd, "400 BAD_REQUEST '%s' khong co dang key=value", w[i]);
            return;
        }
        *eq = '\0';
        int r;
        if (strcmp(w[i], "times") == 0 && (d->type == FEEDER || d->type == WATERER))
            r = set_times(&copy, eq + 1);
        else
            r = set_param(&copy, w[i], eq + 1);
        if (r == -1) {
            send_line(fd, "405 NOT_SUPPORTED %s", w[i]);
            return;
        }
        if (r == -2) {
            send_line(fd, "422 INVALID_PARAM %s gia tri '%s' khong hop le", w[i], eq + 1);
            return;
        }
        int len = strlen(done);
        snprintf(done + len, sizeof done - len, " %s=%s", w[i], eq + 1);
    }
    if (check_params(&copy) != 0) {
        send_line(fd, "422 INVALID_PARAM vi pham rang buoc (Tp1<Tmax, Tmin<Tp2, Hmin<Hp)");
        return;
    }
    *d = copy;
    save_devices();
    dev_log(d, "app", "SET%s", done);
    send_line(fd, "200 OK%s", done);
}

/* MODE <id> <token> AUTO|MANUAL */
static void cmd_mode(int fd, device_t *d, int n, char *w[])
{
    if (n != 4 || (strcmp(w[3], "AUTO") != 0 && strcmp(w[3], "MANUAL") != 0)) {
        send_line(fd, "400 BAD_REQUEST usage: MODE <id> <token> AUTO|MANUAL");
        return;
    }
    if (d->type == ENV_SENSOR || d->type == EGG_COUNTER) {
        send_line(fd, "405 NOT_SUPPORTED mode");
        return;
    }
    d->manual = strcmp(w[3], "MANUAL") == 0;
    save_devices();
    dev_log(d, "app", "che do %s", w[3]);
    send_line(fd, "200 OK mode=%s", w[3]);
}

/* ACT <id> <token> <hành động> [số lượng]
 *   FEEDER: FEED_NOW [kg]   WATERER: WATER_NOW [lit]
 *   FAN, HEATER, MISTER: RUN | STOP (tự chuyển sang MANUAL)
 *   EGG_COUNTER: COLLECT */
static void cmd_act(int fd, device_t *d, int n, char *w[])
{
    if (n < 4) {
        send_line(fd, "400 BAD_REQUEST usage: ACT <id> <token> <hanh_dong>");
        return;
    }
    const char *a = w[3];
    if (!d->power) {
        send_line(fd, "409 POWER_OFF");
        return;
    }

    if ((d->type == FEEDER && strcmp(a, "FEED_NOW") == 0) ||
        (d->type == WATERER && strcmp(a, "WATER_NOW") == 0)) {
        double amount = d->param[0];
        if (n >= 5 && (sscanf(w[4], "%lf", &amount) != 1 || amount <= 0)) {
            send_line(fd, "422 INVALID_PARAM amount");
            return;
        }
        double got = dispense(d, amount, "app");
        save_devices();
        send_line(fd, "200 OK given=%.1f left=%.1f", got, d->param[1]);
    } else if ((d->type == FAN || d->type == HEATER || d->type == MISTER) &&
               (strcmp(a, "RUN") == 0 || strcmp(a, "STOP") == 0)) {
        d->manual = 1;              /* nếu để AUTO, phút sau ngưỡng sẽ đảo lại */
        d->running = strcmp(a, "RUN") == 0;
        save_devices();
        dev_log(d, "app", "%s (MANUAL)", a);
        send_line(fd, "200 OK running=%d mode=MANUAL", d->running);
    } else if (d->type == EGG_COUNTER && strcmp(a, "COLLECT") == 0) {
        int got = (int)d->eggs;
        d->collected += got;
        d->eggs -= got;
        dev_log(d, "app", "thu %d trung", got);
        send_line(fd, "200 OK collected=%d total=%d", got, d->collected);
    } else {
        send_line(fd, "405 NOT_SUPPORTED %s", a);
    }
}

/* SCHED <id> <token> LIST | ADD HH:MM | DEL HH:MM   (FEEDER, WATERER) */
static void cmd_sched(int fd, device_t *d, int n, char *w[])
{
    if (d->type != FEEDER && d->type != WATERER) {
        send_line(fd, "405 NOT_SUPPORTED SCHED");
        return;
    }
    char list[128];
    times_to_str(d, list, sizeof list);

    if (n == 4 && strcmp(w[3], "LIST") == 0) {
        send_line(fd, "200 OK times=%s", list);
        return;
    }
    if (n != 5 || (strcmp(w[3], "ADD") != 0 && strcmp(w[3], "DEL") != 0)) {
        send_line(fd, "400 BAD_REQUEST usage: SCHED <id> <token> LIST|ADD HH:MM|DEL HH:MM");
        return;
    }
    
     /* Sửa trên chuỗi "06:00,11:00" rồi đọc lại bằng set_times (tự kiểm tra, sắp xếp) */
    char newlist[160] = "";
    if (strcmp(w[3], "ADD") == 0) {
        snprintf(newlist, sizeof newlist, "%s%s%s", list, list[0] ? "," : "", w[4]);
    } else {
        int found = 0;
        for (char *t = strtok(list, ","); t; t = strtok(NULL, ",")) {
            if (strcmp(t, w[4]) == 0) {
                found = 1;
                continue;
            }
            int len = strlen(newlist);
            snprintf(newlist + len, sizeof newlist - len, "%s%s", len ? "," : "", t);
        }
        if (!found) {
            send_line(fd, "422 INVALID_PARAM time %s khong co trong lich", w[4]);
            return;
        }
    }
    device_t copy = *d;
    if (set_times(&copy, newlist) != 0) {
        send_line(fd, "422 INVALID_PARAM time sai dang HH:MM, trung gio hoac qua %d moc", MAX_TIMES);
        return;
    }
    *d = copy;
    save_devices();
    times_to_str(d, list, sizeof list);
    dev_log(d, "app", "lich %s %s -> %s", w[3], w[4], list);
    send_line(fd, "200 OK times=%s", list);
}

/* CHPASS <id> <token> <mk_cũ> <mk_mới>: đổi xong huỷ mọi token khác (app khác phải kết nối lại) */
static void cmd_chpass(int fd, device_t *d, int n, char *w[])
{
    if (n != 5) {
        send_line(fd, "400 BAD_REQUEST usage: CHPASS <id> <token> <old> <new>");
        return;
    }
    if (strcmp(w[3], d->password) != 0) {
        send_line(fd, "401 AUTH_FAILED");
        return;
    }
    int len = strlen(w[4]);
    if (len < 4 || len > 32) {
        send_line(fd, "422 INVALID_PARAM password phai dai 4-32 ky tu");
        return;
    }
    strcpy(d->password, w[4]);
    int revoked = 0;
    for (int i = 0; i < MAX_TOKENS; i++) {
        if (d->tokens[i][0] != '\0' && strcmp(d->tokens[i], w[2]) != 0) {
            d->tokens[i][0] = '\0';
            revoked++;
        }
    }
    save_devices();
    dev_log(d, "app", "doi mat khau, huy %d phien khac", revoked);
    send_line(fd, "200 OK revoked=%d", revoked);
}

/* LOG <id> <token> [n]: gửi n dòng log cuối, kết thúc bằng dòng "." */
static void cmd_log(int fd, device_t *d, int n, char *w[])
{
    int want = 10;
    if (n >= 4 && (sscanf(w[3], "%d", &want) != 1 || want < 1 || want > 50)) {
        send_line(fd, "422 INVALID_PARAM n (1-50)");
        return;
    }
    char path[64];
    snprintf(path, sizeof path, "logs/%s.log", d->id);
    FILE *f = fopen(path, "r");
    if (!f) {
        send_line(fd, "500 SERVER_ERROR khong doc duoc log");
        return;
    }

    /* Giữ 'want' dòng cuối trong một mảng vòng */
    static char lines[50][256];
    int count = 0;
    char buf[256];
    while (fgets(buf, sizeof buf, f)) {
        trim(buf);
        snprintf(lines[count % want], sizeof lines[0], "%s", buf);
        count++;
    }
    fclose(f);

    int k = count < want ? count : want;
    send_line(fd, "200 OK lines=%d", k);
    for (int i = count - k; i < count; i++)
        send_line(fd, "%s", lines[i % want]);
    send_line(fd, ".");
}

static struct {
    const char *name;
    cmd_fn      fn;
} COMMANDS[] = {
    { "INFO", cmd_info },
    { "POWER", cmd_power },
    { "SET", cmd_set },
    { "MODE", cmd_mode },
    { "ACT", cmd_act },
    { "SCHED", cmd_sched },
    { "CHPASS", cmd_chpass },
    { "LOG", cmd_log },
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