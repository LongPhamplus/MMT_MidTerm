#include <stdio.h>
#include <string.h>

#include "utils.h"
#include "controller.h"

static void print_kv(const char *resp)
{
    char buf[MAX_LINE];
    snprintf(buf, sizeof buf, "%s", resp);
    char *w[MAX_WORDS];
    int n = split_words(buf, w, MAX_WORDS);
    for (int i = 2; i < n; i++) {           /* bỏ "200" "OK" */
        char *eq = strchr(w[i], '=');
        if (eq) {
            *eq = '\0';
            printf("  %-12s %s\n", w[i], eq + 1);
        }
    }
}

static void show(int code, const char *resp)
{
    if (code == 200) {
        printf("[OK]\n");
        print_kv(resp);
    } else if (code > 0) {
        printf("[LOI] %s\n", resp);
    }
}

static const char *set_hint(const char *type)
{
    if (!strcmp(type, "ENV_SENSOR")) return "interval=<1-60 phut>";
    if (!strcmp(type, "EGG_COUNTER")) return "capacity=<1-10000> rate=<trung/gio>";
    if (!strcmp(type, "FEEDER")) return "W=<0.1-50 kg/lan> stock=<kg trong bon>";
    if (!strcmp(type, "WATERER")) return "Vw=<0.1-200 lit/lan> tank=<lit trong bon>";
    if (!strcmp(type, "FAN")) return "Tmax=<10-45> Tp1=<nho hon Tmax>  (quat bat khi > Tmax, tat khi <= Tp1)";
    if (!strcmp(type, "HEATER")) return "Tmin=<5-35> Tp2=<lon hon Tmin>  (den bat khi < Tmin, tat khi >= Tp2)";
    if (!strcmp(type, "MISTER")) return "Hmin=<10-95> Hp=<lon hon Hmin> Vh=<0.1-20 lit/gio>";
    return "";
}

static void do_action(coop_dev_t *dev)
{
    char resp[MAX_LINE], args[64];
    const char *t = dev->type;

    if (!strcmp(t, "FEEDER") || !strcmp(t, "WATERER")) {
        char amount[32];
        ask(!strcmp(t, "FEEDER") ? "So kg (Enter = mac dinh W): " : "So lit (Enter = mac dinh Vw): ",
            amount, sizeof amount);
        snprintf(args, sizeof args, "%s %s", !strcmp(t, "FEEDER") ? "FEED_NOW" : "WATER_NOW", amount);
    } else if (!strcmp(t, "FAN") || !strcmp(t, "HEATER") || !strcmp(t, "MISTER")) {
        printf("1. Chay ngay (RUN)\n2. Dung ngay (STOP)\n");
        int c = ask_int("Chon: ", 1, 2);
        snprintf(args, sizeof args, "%s", c == 1 ? "RUN" : "STOP");
        printf("(Thiet bi se chuyen sang MANUAL. Chon 'Che do' -> AUTO de chay lai theo nguong.)\n");
    } else if (!strcmp(t, "EGG_COUNTER")) {
        snprintf(args, sizeof args, "COLLECT");
    } else {
        printf("Cam bien khong co hanh dong dieu khien.\n");
        return;
    }
    show(dev_cmd(dev, resp, sizeof resp, "ACT", args), resp);
}

static void do_schedule(coop_dev_t *dev)
{
    char resp[MAX_LINE], args[32], hhmm[16];
    if (strcmp(dev->type, "FEEDER") && strcmp(dev->type, "WATERER")) {
        printf("Chi may an / may uong co lich.\n");
        return;
    }
    show(dev_cmd(dev, resp, sizeof resp, "SCHED", "LIST"), resp);
    printf("1. Them gio\n2. Xoa gio\n0. Quay lai\n");
    int c = ask_int("Chon: ", 0, 2);
    if (c == 0)
        return;
    ask("Gio (HH:MM, vd 06:30): ", hhmm, sizeof hhmm);
    snprintf(args, sizeof args, "%s %s", c == 1 ? "ADD" : "DEL", hhmm);
    show(dev_cmd(dev, resp, sizeof resp, "SCHED", args), resp);
}

static void do_log(coop_dev_t *dev)
{
    char resp[MAX_LINE], line[MAX_LINE];
    if (dev_cmd(dev, resp, sizeof resp, "LOG", "15") != 200) {
        printf("[LOI] %s\n", resp);
        return;
    }
    /* Phản hồi nhiều dòng: đọc tới dòng "." */
    while (dev_read_line(dev, line, sizeof line) && strcmp(line, ".") != 0)
        printf("  %s\n", line);
}

static void device_menu(coop_dev_t *dev)
{
    char resp[MAX_LINE], buf[MAX_LINE];
    while (is_connected(dev->id)) {         /* mất phiên (403, mất mạng) thì quay ra */
        printf("\n--- %s (%s, %s) ---\n", dev->name, dev->id, dev->type);
        printf("1. Xem thong tin\n2. Bat / tat nguon\n3. Dat thong so\n4. Che do AUTO / MANUAL\n");
        printf("5. Dieu khien truc tiep\n6. Lich an / uong\n7. Doi mat khau\n8. Xem log\n");
        printf("9. Ngat ket noi\n0. Quay lai (giu ket noi)\n");
        int c = ask_int("Chon: ", 0, 9);

        switch (c) {
        case 0:
            return;
        case 1:
            show(dev_cmd(dev, resp, sizeof resp, "INFO", NULL), resp);
            break;
        case 2:
            printf("1. Bat (ON)\n2. Tat (OFF)\n");
            show(dev_cmd(dev, resp, sizeof resp, "POWER", ask_int("Chon: ", 1, 2) == 1 ? "ON" : "OFF"), resp);
            break;
        case 3:
            printf("Nhap cac thong so dang key=value, cach nhau dau cach.\n  %s\n", set_hint(dev->type));
            ask("> ", buf, sizeof buf);
            if (buf[0])
                show(dev_cmd(dev, resp, sizeof resp, "SET", buf), resp);
            break;
        case 4:
            printf("1. AUTO (tu chay theo nguong / lich)\n2. MANUAL (dieu khien tay)\n");
            show(dev_cmd(dev, resp, sizeof resp, "MODE", ask_int("Chon: ", 1, 2) == 1 ? "AUTO" : "MANUAL"), resp);
            break;
        case 5:
            do_action(dev);
            break;
        case 6:
            do_schedule(dev);
            break;
        case 7: {
            char oldp[40], newp[40];
            ask("Mat khau cu: ", oldp, sizeof oldp);
            ask("Mat khau moi (4-32 ky tu, khong dau cach): ", newp, sizeof newp);
            if (!oldp[0] || !newp[0] || strchr(oldp, ' ') || strchr(newp, ' ')) {
                printf("[LOI] Mat khau khong hop le\n");
                break;
            }
            snprintf(buf, sizeof buf, "%s %s", oldp, newp);
            int code = dev_cmd(dev, resp, sizeof resp, "CHPASS", buf);
            show(code, resp);
            if (code == 200)
                printf("(Cac app khac dang ket noi thiet bi nay se phai dang nhap lai.)\n");
            break;
        }
        case 8:
            do_log(dev);
            break;
        case 9:
            dev_logout(dev);
            return;
        }
    }
}

/* Menu chính -> 3: chọn chuồng, chọn thiết bị, đăng nhập, điều khiển */
void control_menu(void)
{
    int ci = choose_coop();
    if (ci < 0)
        return;
    int di = choose_device(&g_coops[ci]);
    if (di < 0)
        return;
    coop_dev_t *dev = &g_coops[ci].devs[di];
    if (dev_login(dev) == 0)
        device_menu(dev);
}

/* Menu chính -> 4: trạng thái các thiết bị trong một chuồng */
void overview_menu(void)
{
    int ci = choose_coop();
    if (ci < 0)
        return;
    coop_t *c = &g_coops[ci];
    printf("\n=== CHUONG %s | vi tri %s | %d con ga ===\n", c->name, c->location, c->chickens);

    for (int k = 0; k < c->ndevs; k++) {
        coop_dev_t *dev = &c->devs[k];
        printf("\n* %s (%s, %s)\n", dev->name, dev->id, dev->type);
        if (!is_connected(dev->id)) {
            printf("  (chua ket noi - vao 'Dieu khien thiet bi' de dang nhap)\n");
            continue;
        }
        char resp[MAX_LINE];
        int code = dev_cmd(dev, resp, sizeof resp, "INFO", NULL);
        if (code == 200)
            print_kv(resp);
        else if (code > 0)
            printf("  [LOI] %s\n", resp);
    }
}