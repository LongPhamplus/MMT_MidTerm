#ifndef DEVICE_H
#define DEVICE_H


typedef struct {
    char   id[16];
    int    type;
    char   name[32];
    char   password[33];
    int    power; /* 1 = bật nguồn */
    int    manual; /* 0 = AUTO, 1 = MANUAL */
    double param[3]; /* thông số đặt được, tên theo param_name() */

    /* lịch ăn/uống (FEEDER, WATERER): giờ tính bằng phút trong ngày */
    int    times[MAX_TIMES];
    int    ntimes;
    int    done_day[MAX_TIMES]; /* ngày gần nhất mốc này đã chạy */

    /* số liệu khi chạy */
    int    running; /* quạt / đèn / phun sương đang chạy */
    int    run_minutes;
    double eggs; /* trứng trong máng */
    int    collected; /* trứng đã thu */
    double today; /* đã cho ăn (kg) / uống (lít) hôm nay */
    double water_used; /* nước phun sương đã dùng (lít) */

    /* xác thực */
    char   tokens[MAX_TOKENS][TOKEN_LEN + 1]; /* "" = ô trống */
    int    fails; /* số lần sai mật khẩu liên tiếp */
    time_t lock_until;
    FILE  *log;
} device_t;

extern device_t g_devices[MAX_DEVICES];
extern int g_ndevices;
extern int g_tcp_port;
extern int g_speed;

void print_status(void);
int load_devices(const char *config_path);

int  handle_command(int fd, char *line);

#endif