#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <time.h>

#include "utils.h"
#include "device.h"

#define MAX_CLIENTS 32

typedef struct {
    int fd;
    char ip[32];
    linebuf_t lb;
} client_t;

static client_t clients[MAX_CLIENTS];

static int tcp_client(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0 || listen(fd, 5)) {
        perror("bind/listen");
        exit(1);
    }

    return fd;
}

static void accept_client(int listener) {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    int fd = accept(listener, (struct sockaddr*)&addr, &len);
    
    if (fd < 0) {
        return;
    }

    for (int i = 0 ; i < MAX_CLIENTS; i++) {
        if (clients[i].fd == -1) {
            clients[i].fd = fd;
            clients[i].lb.len = 0;
            clients[i].lb.skip = 0;
            inet_ntop(AF_INET, &addr.sin_addr, clients[i].ip, sizeof(clients[i].ip)); // Doi dia chi ip tu bin qua chuoi roi ghi vao clients[i].ip

            printf("Adu co ket noi moi tu %s:%d\n", clients[i].ip, ntohs(addr.sin_port));
            return;
        }
    }
    send_line(fd, "500 roi, nhieu clinent qua !!!");
    close(fd);
}

static void close_client(client_t *c) {
    printf("Adu client %s ngat ket noi\n", c->ip);
    close(c->fd);
    c->fd = -1;
}

void read_client(client_t *c) {
    if(recv_to_buf(c->fd, &c->lb) <= 0) {
        close_client(c); // Khong doc duoc thi dong ket noi
        return;
    }

    char line[MAX_LINE];
    int r;

    while((r = next_line(&c->lb, line, sizeof(line))) != 0) {
        if (r < 0) {
            send_line(c->fd, "400 Viet it thoi dai qua !!!");
            continue;
        }
        printf("%s co dieu muon noi: %s\n", c->ip, line);
        if (handle_command(c->fd, line) == 1) { // command 1 = BYE, dong ket noi
            close_client(c);
            return;
        }
    }
}

static int admin_line(char *line)
{
   double v;
    if (strncmp(line, "quit", 4) == 0)
        return 1;
    if (line[0] == '\0')
        ;
    else if (strncmp(line, "status", 6) == 0)
        print_status();
    else if (sscanf(line, "temp %lf", &v) == 1)         /* để demo: ép nhiệt độ */
        g_temp = v;
    else if (sscanf(line, "hum %lf", &v) == 1)
        g_humidity = v;
    else if (sscanf(line, "speed %lf", &v) == 1 && v >= 1)
        g_speed = (int)v;
    else
        printf("Lenh: status | temp <do C> | hum <%%> | speed <phut/giay> | quit\n");
    return 0;
}

static linebuf_t stdin_buf;

static int admin_command(void)
{
    if (recv_to_buf(STDIN_FILENO, &stdin_buf) <= 0)
        return 1;                       /* Ctrl+D: thoát */
    char line[128];
    while (next_line(&stdin_buf, line, sizeof line) == 1)
        if (admin_line(line))
            return 1;
    return 0;
}

int main(int argc, char *argv[]) {
    const char *config = argc > 1 ? argv[1] : "config/coop_A.conf";
    if (load_devices(config) < 0) return 1;

    for (int i = 0 ; i < MAX_CLIENTS ; i++) {
        clients[i].fd = -1;
    }

    int listener = tcp_client(g_tcp_port);
    int udp = udp_open(UDP_PORT);
    printf("device_sim dang chay: TCP %d, UDP %d\n", g_tcp_port, UDP_PORT);

    time_t last_tick = time(NULL);

    while (1) {
        fd_set rs;
        FD_ZERO(&rs);
        FD_SET(listener, &rs);
        FD_SET(STDIN_FILENO, &rs);

        /* Mỗi giây thật chạy mô phỏng một lần (kể cả khi đang bận nhận lệnh) */
        if (time(NULL) != last_tick) {
            last_tick = time(NULL);
            sim_tick();
        }
        
        int maxfd = listener;
        if (udp >= 0) {
            FD_SET(udp, &rs);
            if (udp > maxfd)
                maxfd = udp;
        }

        for(int i = 0 ; i < MAX_CLIENTS ; i++) {
            if (clients[i].fd != -1) FD_SET(clients[i].fd, &rs);
        }

        struct timeval tv = {1, 0};
        if (select(FD_SETSIZE, &rs, NULL, NULL, &tv) < 0) break; // select chan chuong trinh cho toi khi it nhat 1 fd trong rs san sang doc. Het 1s (timeval) ma khong co thi tra ve 0. Neu < 0 thi la loi
        if (FD_ISSET(listener, &rs)) accept_client(listener);
        if (udp >= 0 && FD_ISSET(udp, &rs))
            handle_scan(udp);
        if (FD_ISSET(STDIN_FILENO, &rs) && admin_command()) break;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i].fd != -1 && FD_ISSET(clients[i].fd, &rs)) {
                read_client(&clients[i]);
            }
        }
    }

    for (int i = 0 ; i < MAX_CLIENTS ; i++) {
        if (clients[i].fd != -1) close_client(&clients[i]);
    }

    save_devices();
    close(listener);
    if (udp >= 0)
        close(udp);
    return 0;
}