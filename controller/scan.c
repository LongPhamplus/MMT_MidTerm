#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

#include "utils.h"
#include "controller.h"

#define SCAN_WAIT_SEC 2
#define MAX_FOUND     64

static int scan_devices(const char *target, coop_dev_t found[], int max)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes); 

    struct sockaddr_in to = {0};
    to.sin_family = AF_INET;
    to.sin_port = htons(UDP_PORT);
    inet_pton(AF_INET, target, &to.sin_addr);

    char msg[32];
    snprintf(msg, sizeof msg, "SCAN %s", g_app_id);
    if (sendto(fd, msg, strlen(msg), 0, (struct sockaddr *)&to, sizeof to) < 0) {
        perror("sendto");
        close(fd);
        return 0;
    }

    int n = 0;
    time_t end = time(NULL) + SCAN_WAIT_SEC;
    while (n < max && time(NULL) < end) {
        fd_set rs;
        FD_ZERO(&rs);
        FD_SET(fd, &rs);
        struct timeval tv = {end - time(NULL), 0};   
        if (select(fd + 1, &rs, NULL, NULL, &tv) <= 0)
            break;                             

        char buf[256];
        struct sockaddr_in from;
        socklen_t len = sizeof from;
        int r = recvfrom(fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &len);
        if (r <= 0)
            continue;
        buf[r] = '\0';

        char *w[MAX_WORDS];
        int nw = split_words(buf, w, MAX_WORDS);
        const char *id = find_value(nw, w, "id");
        if (nw == 0 || strcmp(w[0], "DEVICE") != 0 || !id)
            continue;

        int dup = 0;
        for (int i = 0; i < n; i++)
            if (strcmp(found[i].id, id) == 0)
                dup = 1;
        if (dup)
            continue;

        coop_dev_t *d = &found[n++];
        const char *type = find_value(nw, w, "type"), *name = find_value(nw, w, "name");
        const char *port = find_value(nw, w, "port");
        snprintf(d->id, sizeof d->id, "%s", id);
        snprintf(d->type, sizeof d->type, "%s", type ? type : "?");
        snprintf(d->name, sizeof d->name, "%s", name ? name : "?");
        inet_ntop(AF_INET, &from.sin_addr, d->ip, sizeof d->ip); 
        d->port = port ? atoi(port) : TCP_PORT;
    }
    close(fd);
    return n;
}

void scan_menu(void)
{
    char target[32];
    ask("Dia chi quet (Enter = 255.255.255.255): ", target, sizeof target);
    struct in_addr tmp;
    if (target[0] == '\0' || inet_pton(AF_INET, target, &tmp) != 1)
        strcpy(target, "255.255.255.255");

    printf("Dang quet %s trong %d giay...\n", target, SCAN_WAIT_SEC);
    coop_dev_t found[MAX_FOUND];
    int n = scan_devices(target, found, MAX_FOUND);
    if (n == 0) {
        printf("Khong tim thay thiet bi nao (device_sim da chay chua?)\n");
        return;
    }

    for (;;) {
        printf("\nTim thay %d thiet bi:\n", n);
        for (int i = 0; i < n; i++) {
            coop_t *c = find_coop_of(found[i].id);
            printf("%2d. %-9s %-12s %-12s %s:%d", i + 1, found[i].id, found[i].type,
                   found[i].name, found[i].ip, found[i].port);
            if (c)
                printf("  [da o chuong %s]", c->name);
            printf("\n");
        }
        int k = ask_int("Them thiet bi nao vao chuong (0 = xong): ", 0, n) - 1;
        if (k < 0)
            return;
        if (find_coop_of(found[k].id)) {
            printf("Thiet bi nay da thuoc mot chuong. Go ra truoc neu muon chuyen.\n");
            continue;
        }
        int ci = choose_coop();
        if (ci < 0)
            continue;
        coop_t *c = &g_coops[ci];
        if (c->ndevs == MAX_COOP_DEVS) {
            printf("Chuong da du thiet bi\n");
            continue;
        }
        c->devs[c->ndevs++] = found[k];
        coop_save();
        printf("Da them %s vao chuong %s\n", found[k].id, c->name);
    }
}