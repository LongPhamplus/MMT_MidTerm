#ifndef DEVICE_H
#define DEVICE_H

extern int g_tcp_port;

void print_status(void);
int load_devices(const char *config_path);

int  handle_command(int fd, char *line);

#endif