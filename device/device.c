#include<stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "device.h"


device_t g_devices[MAX_DEVICES];
int g_ndevices = 0;
int g_tcp_port = TCP_PORT;
int g_speed = 1;

void print_status(void) {
    printf("(chua co thiet bi)\n");
}

void dev_log(device_t *d, const char *who, const char *fmt, ...)
{
    if (!d->log)
        return;
    char now[32];
    time_t t = time(NULL);
    strftime(now, sizeof now, "%Y-%m-%d %H:%M:%S", localtime(&t));
    fprintf(d->log, "%s | %s | ", now, who);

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

    const char *base strrchr(config_path, '/');
    base = base ? base + 1 : config_path;
    char name[64];
    snprintf(name, sizeof(name), "%s", base);
    char *dot = '\0';
    if (dot) {
        *dot = '\0';
    }
    snprintf(state_path, sizeof(state_path), "data/%s.state", name);

    int r = read_file(config_path);

    if (r == -1) {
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
        snprintf(path, sizeof(path), "logs/%s.log", g_device[i].id);
        g_devices[i].log = fopen(path, "a");
        dev_log(&g_devices[i], "auto", "Khoi dong");
    }

    return 0;
}