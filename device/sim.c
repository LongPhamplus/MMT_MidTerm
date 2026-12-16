#include <math.h>
#include <stdio.h>

#include "device.h"

double g_temp = 26.0;          
double g_humidity = 65.0;       
long   g_sim_minute = 6 * 60;  

/* Cho ăn/uống: lấy từ bồn (param[1]), không đủ thì nhả phần còn lại */
double dispense(device_t *d, double amount, const char *who)
{
    if (amount > d->param[1])
        amount = d->param[1];
    d->param[1] -= amount;
    d->today += amount;
    dev_log(d, who, "%s %.1f %s, con lai %.1f", d->type == FEEDER ? "cho an" : "cap nuoc",
            amount, d->type == FEEDER ? "kg" : "lit", d->param[1]);
    if (d->param[1] <= 0)
        dev_log(d, who, "CANH BAO: bon da het");
    return amount;
}

static void set_running(device_t *d, int on, const char *why)
{
    if (d->running == on)
        return;
    d->running = on;
    dev_log(d, "auto", "%s (%s)", on ? "BAT" : "TAT", why);
}

/* Một phút mô phỏng */
static void one_minute(void)
{
    g_sim_minute++;
    int day = g_sim_minute / 1440, minute = g_sim_minute % 1440;

    /* Nhiệt độ ngoài trời dao động 16..32 °C, nóng nhất lúc 14h.
     * Trong chuồng tiến dần về nhiệt độ ngoài, độ ẩm tự giảm dần. */
    double outside = 24 + 8 * sin((minute / 60.0 - 8) * M_PI / 12);
    g_temp += (outside - g_temp) * 0.02;
    g_humidity -= 0.1;

    for (int i = 0; i < g_ndevices; i++) {
        device_t *d = &g_devices[i];
        if (minute == 0)
            d->today = 0;                   /* sang ngày mới */
        if (!d->power)
            continue;

        char why[64];
        switch (d->type) {
        case FAN:
            snprintf(why, sizeof why, "temp=%.1f", g_temp);
            if (!d->manual && g_temp > d->param[0]) set_running(d, 1, why);
            if (!d->manual && g_temp <= d->param[1]) set_running(d, 0, why);
            if (d->running) {
                g_temp -= 0.3;
                g_humidity -= 0.1;
                d->run_minutes++;
            }
            break;
        case HEATER:
            snprintf(why, sizeof why, "temp=%.1f", g_temp);
            if (!d->manual && g_temp < d->param[0]) set_running(d, 1, why);
            if (!d->manual && g_temp >= d->param[1]) set_running(d, 0, why);
            if (d->running) {
                g_temp += 0.4;
                d->run_minutes++;
            }
            break;
        case MISTER:
            snprintf(why, sizeof why, "hum=%.1f", g_humidity);
            if (!d->manual && g_humidity < d->param[0]) set_running(d, 1, why);
            if (!d->manual && g_humidity >= d->param[1]) set_running(d, 0, why);
            if (d->running) {
                g_humidity += d->param[2] * 0.3;
                d->water_used += d->param[2] / 60;      /* Vh lít/giờ */
            }
            break;
        case FEEDER:
        case WATERER:
            for (int k = 0; !d->manual && k < d->ntimes; k++) {
                if (d->times[k] == minute && d->done_day[k] != day) {
                    d->done_day[k] = day;
                    dispense(d, d->param[0], "auto");
                }
            }
            break;
        case EGG_COUNTER:
            d->eggs += d->param[1] / 60;                /* rate trứng/giờ */
            if (d->eggs >= d->param[0]) {
                if (d->eggs - d->param[1] / 60 < d->param[0])
                    dev_log(d, "auto", "CANH BAO: may trung day (%d qua)", (int)d->param[0]);
                d->eggs = d->param[0];
            }
            break;
        }
    }

    if (g_humidity < 20) g_humidity = 20;
    if (g_humidity > 100) g_humidity = 100;
}

void sim_tick(void)
{
    for (int i = 0; i < g_speed; i++)
        one_minute();
}