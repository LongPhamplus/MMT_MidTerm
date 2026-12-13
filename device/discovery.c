#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "device.h"

int udp_open(int port)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int yes = 1;

    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof yes);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        perror("bind udp");
        close(fd);
        return -1;
    }
    return fd;
}

void handle_scan(int fd)
{
    char buf[256];
    struct sockaddr_in from;
    socklen_t len = sizeof from;
    int n = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &len);
    if (n <= 0)
        return;
    buf[n] = '\0';
    trim(buf);

    char app_id[16];
    if (sscanf(buf, "SCAN %15s", app_id) != 1)
        return;                      

    char ip[32];
    inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
    printf("[scan] tu %s (app %s)\n", ip, app_id);

    for (int i = 0; i < g_ndevices; i++) {
        device_t *d = &g_devices[i];
        char msg[256];
        snprintf(msg, sizeof msg, "DEVICE id=%s type=%s port=%d name=%s power=%s",
                 d->id, type_name(d->type), g_tcp_port, d->name, d->power ? "ON" : "OFF");
        sendto(fd, msg, strlen(msg), 0, (struct sockaddr *)&from, len);
        dev_log(d, app_id, "duoc quet tu %s", ip);
    }
}