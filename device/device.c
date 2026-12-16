#include<stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <ctype.h>
#include <stdarg.h>

#include "device.h"


device_t g_devices[MAX_DEVICES];
int g_ndevices = 0;
int g_tcp_port = TCP_PORT;
int g_speed = 1;

static char state_path[128];

// Bang thong so cua thiet bi

static const char *TYPE_NAME[TYPE_COUNT] = {
    "ENV_SENSOR", "EGG_COUNTER", "FEEDER", "WATERER", "FAN", "HEATER", "MISTER"
};
static const char *ID_PREFIX[TYPE_COUNT] = { "ENV", "EGG", "FED", "WAT", "FAN", "HEA", "MIS" };

/* Mỗi loại có tối đa 3 thông số đặt được: tên, mặc định, nhỏ nhất, lớn nhất */
static const char *PARAM_NAME[TYPE_COUNT][3] = {
    {"interval"}, {"capacity", "rate"}, {"W", "stock"}, {"Vw", "tank"},
    {"Tmax", "Tp1"}, {"Tmin", "Tp2"}, {"Hmin", "Hp", "Vh"}
};
static const double PARAM_DEFAULT[TYPE_COUNT][3] = {
    {1}, {300, 12}, {5, 100}, {10, 500}, {32, 28}, {18, 22}, {55, 70, 2}
};
static const double PARAM_MIN[TYPE_COUNT][3] = {
    {1}, {1, 0}, {0.1, 0}, {0.1, 0}, {10, 10}, {5, 5}, {10, 10, 0.1}
};
static const double PARAM_MAX[TYPE_COUNT][3] = {
    {60}, {10000, 1000}, {50, 10000}, {200, 10000}, {45, 45}, {35, 35}, {95, 95, 20}
};

const char *type_name(int type)
{
    return type >= 0 && type < TYPE_COUNT ? TYPE_NAME[type] : "?";
}

static int type_from_name(const char *s)
{
    for (int t = 0; t < TYPE_COUNT; t++)
        if (strcmp(s, TYPE_NAME[t]) == 0)
            return t;
    return -1;
}

const char *param_name(int type, int i)
{
    return i < 3 ? PARAM_NAME[type][i] : NULL;
}

device_t *find_device(const char *id)
{
    for (int i = 0; i < g_ndevices; i++)
        if (strcmp(g_devices[i].id, id) == 0)
            return &g_devices[i];
    return NULL;
}

static int parse_device(char *line, int lineno) //"06:00,11:00,17:00" -> times[] (phut trong ngay, sap xep tang dan)
{
    char *w[MAX_WORDS];
    int n = split_words(line, w, MAX_WORDS);

    const char *type_s = find_value(n, w, "type");
    int type = type_s ? type_from_name(type_s) : -1;
    if (type < 0 || g_ndevices == MAX_DEVICES) {
        printf("Dong %d: thieu type= hoac qua nhieu thiet bi\n", lineno);
        return -1;
    }

    device_t *d = &g_devices[g_ndevices];
    memset(d, 0, sizeof *d);
    d->type = type;
    d->power = 1;
    strcpy(d->password, "123456");
    for (int i = 0; i < 3; i++)
        d->param[i] = PARAM_DEFAULT[type][i];
    memset(d->done_day, -1, sizeof d->done_day);

    for (int i = 1; i < n; i++) {
        char *eq = strchr(w[i], '=');
        if (!eq)
            continue;
        *eq = '\0';
        char *key = w[i], *val = eq + 1;
        int bad = 0;
        if (strcmp(key, "type") == 0)          continue;
        else if (strcmp(key, "id") == 0)       snprintf(d->id, sizeof d->id, "%s", val);
        else if (strcmp(key, "name") == 0)     snprintf(d->name, sizeof d->name, "%s", val);
        else if (strcmp(key, "password") == 0) snprintf(d->password, sizeof d->password, "%s", val);
        else if (strcmp(key, "power") == 0)    d->power = strcmp(val, "ON") == 0;
        else if (strcmp(key, "mode") == 0)     d->manual = strcmp(val, "MANUAL") == 0;
        else if (strcmp(key, "times") == 0)    bad = set_times(d, val);
        else                                   bad = set_param(d, key, val);
        if (bad) {
            printf("Dong %d: '%s=%s' khong hop le\n", lineno, key, val);
            return -1;
        }
    }
    if (check_params(d) != 0) {
        printf("Dong %d: thong so vi pham rang buoc\n", lineno);
        return -1;
    }
    if (d->name[0] == '\0')
        snprintf(d->name, sizeof d->name, "%s_%d", TYPE_NAME[type], g_ndevices + 1);

    while (d->id[0] == '\0') { //Neu khong co id thi sinh id moi, kiem tra trung voi cac thiet bi da co
        char hex[5];
        random_hex(hex, 4);
        for (int i = 0; hex[i]; i++)
            hex[i] = toupper((unsigned char)hex[i]);
        char id[16];
        snprintf(id, sizeof id, "%s-%s", ID_PREFIX[type], hex);
        if (!find_device(id))
            strcpy(d->id, id);
    }
    g_ndevices++;
    return 0;
}

static int read_file(const char *path) // doc file cau hinh/trang thai, tra ve 0 neu thanh cong, -1 neu khong mo duoc file, -2 neu loi dinh dang (maybe :v)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    char line[MAX_LINE];
    int lineno = 0, err = 0;
    while (!err && fgets(line, sizeof line, f)) {
        lineno++;
        trim(line);
        if (line[0] == '#' || line[0] == '\0')
            continue;
        if (strncmp(line, "device ", 7) == 0)
            err = parse_device(line, lineno);
        else if (sscanf(line, "tcp_port=%d", &g_tcp_port) == 1 || sscanf(line, "speed=%d", &g_speed) == 1)
            ;
        else
            printf("%s:%d: bo qua dong khong hieu\n", path, lineno);
    }
    fclose(f);
    return err ? -2 : 0;
}


int check_params(device_t *d) //Check tham so cua thiet bi co hop le hay khong, tra ve 0 neu hop le, -1 neu khong hop le
{
    if (d->type == FAN && d->param[1] >= d->param[0])
        return -1;
    if ((d->type == HEATER || d->type == MISTER) && d->param[0] >= d->param[1])
        return -1;
    return 0;
}

int set_param(device_t *d, const char *key, const char *value)
{
    for (int i = 0; i < 3 && PARAM_NAME[d->type][i]; i++) {
        if (strcmp(key, PARAM_NAME[d->type][i]) != 0)
            continue;
        char *end;
        double v = strtod(value, &end);
        if (value[0] == '\0' || *end != '\0' || v < PARAM_MIN[d->type][i] || v > PARAM_MAX[d->type][i])
            return -2;
        d->param[i] = v;
        return 0;
    }
    return -1;
}

int set_times(device_t *d, const char *list)
{
    int t[MAX_TIMES], n = 0;
    char buf[128];
    snprintf(buf, sizeof buf, "%s", list);

    for (char *s = strtok(buf, ","); s; s = strtok(NULL, ",")) {
        int h, m;
        if (n == MAX_TIMES || strlen(s) != 5 || sscanf(s, "%d:%d", &h, &m) != 2 ||
            h < 0 || h > 23 || m < 0 || m > 59)
            return -1;
        int v = h * 60 + m, k = n;
        while (k > 0 && t[k - 1] > v) {
            t[k] = t[k - 1];
            k--;
        }
        if (k > 0 && t[k - 1] == v) //trung gio
            return -1;
        t[k] = v;
        n++;
    }
    memcpy(d->times, t, sizeof t);
    d->ntimes = n;
    memset(d->done_day, -1, sizeof d->done_day);
    return 0;
}

void times_to_str(device_t *d, char *buf, int size)
{
    buf[0] = '\0';
    for (int i = 0; i < d->ntimes; i++) {
        int len = strlen(buf);
        snprintf(buf + len, size - len, "%s%02d:%02d", i ? "," : "", d->times[i] / 60, d->times[i] % 60);
    }
}

void print_status(void) {
    printf("Gio mo phong %02ld:%02ld | nhiet do %.1f C | do am %.1f %% | toc do x%d\n",
           g_sim_minute % 1440 / 60, g_sim_minute % 60, g_temp, g_humidity, g_speed);
    printf("%-9s %-12s %-12s %-4s %-6s %s\n", "ID", "LOAI", "TEN", "NGUON", "CHEDO", "THONG SO");
    for (int i = 0; i < g_ndevices; i++) {
        device_t *d = &g_devices[i];
        printf("%-9s %-12s %-12s %-4s  %-6s", d->id, TYPE_NAME[d->type], d->name,
               d->power ? "ON" : "OFF", d->manual ? "MANUAL" : "AUTO");
        for (int k = 0; k < 3 && PARAM_NAME[d->type][k]; k++)
            printf(" %s=%g", PARAM_NAME[d->type][k], d->param[k]);
        if (d->type == FAN || d->type == HEATER || d->type == MISTER)
            printf(" | %s", d->running ? "DANG CHAY" : "dung");
        if (d->type == EGG_COUNTER)
            printf(" | %d trung", (int)d->eggs);
        printf("\n");
    }
}

void dev_log(device_t *d, const char *who, const char *fmt, ...)
{
    if (!d->log)
        return;
    char now[32];
    time_t t = time(NULL);
    strftime(now, sizeof now, "%Y-%m-%d %H:%M:%S", localtime(&t));
    fprintf(d->log, "%s | sim %02ld:%02ld | %s | ", now, g_sim_minute % 1440 / 60, g_sim_minute % 60, who);

    va_list ap;
    va_start(ap, fmt);
    vfprintf(d->log, fmt, ap);
    va_end(ap);
    fprintf(d->log, "\n");
    fflush(d->log);
}

int load_devices(const char *config_path) {
    
    mkdir("data", 0755);
    mkdir("logs", 0755);

    const char *base = strrchr(config_path, '/');
    base = base ? base + 1 : config_path;
    char name[64];
    snprintf(name, sizeof(name), "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) {
        *dot = '\0';
    }
    snprintf(state_path, sizeof(state_path), "data/%s.state", name);

    int r = read_file(config_path);

    if (r != 0) {
        return -1;
    }

    FILE *f = fopen(state_path, "r");
    if (f) {
        fclose(f);
        g_ndevices = 0;
        if (read_file(state_path) != 0) return -1;
        printf("Doc trang thai tu %s\n", state_path);
    } else {
        save_devices();
        printf("Chay lan dau: Da sinh ID, luwu vao %s\n", state_path);
    }
    if (g_ndevices == 0) {
        printf("Khong co thiet bi nao\n");
        return -1;
    }

    //Sinh file log cho moi thiet bi
    for (int i = 0 ; i < g_ndevices ; i++) {
        char path[64];
        snprintf(path, sizeof(path), "logs/%s.log", g_devices[i].id);
        g_devices[i].log = fopen(path, "a");
        dev_log(&g_devices[i], "auto", "Khoi dong");
    }

    return 0;
}

void save_devices(void) {
    FILE *f = fopen(state_path, "w");
    if (!f) {
        printf("Khong mo duoc %s de luu trang thai\n", state_path);
        return;
    }

    fprintf(f, "# Trang thai do device_sim tu ghi. Xoa file nay = khoi tao lai tu config.\n");
    for (int i = 0; i < g_ndevices; i++) {
        device_t *d = &g_devices[i];
        fprintf(f, "device id=%s type=%s name=%s password=%s power=%s mode=%s",
                d->id, TYPE_NAME[d->type], d->name, d->password,
                d->power ? "ON" : "OFF", d->manual ? "MANUAL" : "AUTO");
        for (int k = 0; k < 3 && PARAM_NAME[d->type][k]; k++)
            fprintf(f, " %s=%g", PARAM_NAME[d->type][k], d->param[k]);
        if (d->type == FEEDER || d->type == WATERER) {
            char t[128];
            times_to_str(d, t, sizeof t);
            fprintf(f, " times=%s", t);
        }
        fprintf(f, "\n");
    }
    fclose(f);
}

