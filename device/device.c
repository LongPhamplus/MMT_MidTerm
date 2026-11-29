#include<stdio.h>
#include <string.h>

#include "device.h"

int g_tcp_port = 7000;

void print_status(void) {
    printf("(chua co thiet bi)\n");
}

int load_devices(const char *config_path) {
    FILE *f = fopen(config_path, "r");
    if (!f) {
        perror(config_path);
        return -1;
    }
    char line[256];
    while(fgets(line, sizeof(line), f)) {
        sscanf(line, "tcp_port=%d", &g_tcp_port);
    }
    fclose(f);
    return 0;
}