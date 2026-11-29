#include<string.h>

#include "utils.h"
#include "device.h"

int handle_command(int fd, char *line) {
    if (strcmp(line, "HELLO") == 0) {
        send_line(fd, "200 OK server=device_sim");
    } else if (strcmp(line, "BYE") == 0) {
        send_line(fd, "200 OK");
        return 1;
    } else {
        send_line(fd, "400 BAD_REQUEST what are you talking about ?");
    }
    return 0;
}