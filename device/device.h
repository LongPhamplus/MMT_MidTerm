#ifndef DEVICE_H
#define DEVICE_H

#include <stdio.h>
#include <time.h>

#include "utils.h"

#define MAX_DEVICES 16
#define MAX_TOKENS  8
#define MAX_TIMES   8

enum { ENV_SENSOR, EGG_COUNTER, FEEDER, WATERER, FAN, HEATER, MISTER, TYPE_COUNT };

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
void save_devices(void);
device_t *find_device(const char *id);
const char *type_name(int type);
const char *param_name(int type, int i);    /* NULL nếu loại này không có thông số thứ i */
int set_param(device_t *d, const char *key, const char *value);   /* 0 ok, -1 không có key, -2 sai giá trị */
int check_params(device_t *d);      /* 0 ok, -1 vi phạm ràng buộc (vd Tp1 >= Tmax) */
int set_times(device_t *d, const char *list);                      /* "06:00,11:00" */
void times_to_str(device_t *d, char *buf, int size);
void dev_log(device_t *d, const char *who, const char *fmt, ...);

extern double g_temp;
extern double g_humidity;
extern long   g_sim_minute;
void   sim_tick(void);
double dispense(device_t *d, double amount, const char *who);

int  udp_open(int port);
void handle_scan(int fd);

int  handle_command(int fd, char *line);

#endif