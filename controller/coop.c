#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils.h"
#include "controller.h"

static void copy_value(char *dst, int size, int n, char *w[], const char *key)
{
    const char *v = find_value(n, w, key);
    snprintf(dst, size, "%s", v ? v : "");
}

void list_coops(void)
{
    if (g_ncoops == 0) {
        printf("(chua co chuong nao)\n");
        return;
    }
    for (int i = 0; i < g_ncoops; i++) {
        coop_t *c = &g_coops[i];
        printf("%d. %s | vi tri: %s | so ga: %d | %d thiet bi\n",
               i + 1, c->name, c->location, c->chickens, c->ndevs);
    }
}

int choose_coop(void)
{
    list_coops();
    if (g_ncoops == 0)
        return -1;
    int c = ask_int("Chon chuong (0 = huy): ", 0, g_ncoops);
    return c - 1;
}

static void list_devices(coop_t *c)
{
    if (c->ndevs == 0)
        printf("(chuong chua co thiet bi, hay vao 'Quet thiet bi' de them)\n");
    for (int k = 0; k < c->ndevs; k++) {
        coop_dev_t *d = &c->devs[k];
        printf("%d. %-9s %-12s %-12s %s:%d\n", k + 1, d->id, d->type, d->name, d->ip, d->port);
    }
}

int choose_device(coop_t *c)
{
    list_devices(c);
    if (c->ndevs == 0)
        return -1;
    return ask_int("Chon thiet bi (0 = huy): ", 0, c->ndevs) - 1;
}

static void add_coop(void)
{
    if (g_ncoops == MAX_COOPS) {
        printf("Da du %d chuong\n", MAX_COOPS);
        return;
    }
    coop_t c = {0};
    ask_word("Ten chuong: ", c.name, sizeof c.name);
    if (c.name[0] == '\0')
        return;
    for (int i = 0; i < g_ncoops; i++)
        if (strcmp(g_coops[i].name, c.name) == 0) {
            printf("Ten chuong da ton tai\n");
            return;
        }
    ask_word("Vi tri: ", c.location, sizeof c.location);
    c.chickens = ask_int("So ga: ", 0, 1000000);
    g_coops[g_ncoops++] = c;
    coop_save();
    printf("Da them chuong %s\n", c.name);
}

void coop_load(void)
{
    char path[128], line[MAX_LINE];
    coops_path(path, sizeof path);
    FILE *f = fopen(path, "r");
    if (!f)
        return;                     /* chưa có file: chưa có chuồng nào */

    while (fgets(line, sizeof line, f)) {
        trim(line);
        char *w[MAX_WORDS];
        int n = split_words(line, w, MAX_WORDS);
        if (n == 0)
            continue;

        if (strcmp(w[0], "coop") == 0 && g_ncoops < MAX_COOPS) {
            coop_t *c = &g_coops[g_ncoops++];
            memset(c, 0, sizeof *c);
            copy_value(c->name, sizeof c->name, n, w, "name");
            copy_value(c->location, sizeof c->location, n, w, "location");
            const char *ch = find_value(n, w, "chickens");
            c->chickens = ch ? atoi(ch) : 0;
        } else if (strcmp(w[0], "dev") == 0 && g_ncoops > 0) {
            coop_t *c = &g_coops[g_ncoops - 1];     /* thiết bị thuộc chuồng ngay phía trên */
            if (c->ndevs == MAX_COOP_DEVS)
                continue;
            coop_dev_t *d = &c->devs[c->ndevs++];
            copy_value(d->id, sizeof d->id, n, w, "id");
            copy_value(d->type, sizeof d->type, n, w, "type");
            copy_value(d->name, sizeof d->name, n, w, "name");
            copy_value(d->ip, sizeof d->ip, n, w, "ip");
            const char *p = find_value(n, w, "port");
            d->port = p ? atoi(p) : TCP_PORT;
        }
    }
    fclose(f);
}

static void edit_coop(void)
{
    int i = choose_coop();
    if (i < 0)
        return;
    coop_t *c = &g_coops[i];
    char buf[48];
    ask_word("Ten moi (Enter = giu nguyen): ", buf, sizeof c->name);
    if (buf[0])
        strcpy(c->name, buf);
    ask_word("Vi tri moi (Enter = giu nguyen): ", buf, sizeof buf);
    if (buf[0])
        strcpy(c->location, buf);
    c->chickens = ask_int("So ga: ", 0, 1000000);
    coop_save();
    printf("Da cap nhat\n");
}

static void delete_coop(void)
{
    int i = choose_coop();
    if (i < 0)
        return;
    printf("Xoa chuong %s (%d thiet bi se bi go khoi chuong)? (y/n): ", g_coops[i].name, g_coops[i].ndevs);
    char yn[8];
    ask("", yn, sizeof yn);
    if (yn[0] != 'y')
        return;
    for (int k = i; k < g_ncoops - 1; k++)
        g_coops[k] = g_coops[k + 1];
    g_ncoops--;
    coop_save();
    printf("Da xoa\n");
}

static void remove_device(void)
{
    int i = choose_coop();
    if (i < 0)
        return;
    coop_t *c = &g_coops[i];
    int k = choose_device(c);
    if (k < 0)
        return;
    printf("Da go %s khoi chuong %s\n", c->devs[k].id, c->name);
    for (; k < c->ndevs - 1; k++)
        c->devs[k] = c->devs[k + 1];
    c->ndevs--;
    coop_save();
}

void coop_menu(void)
{
    for (;;) {
        printf("\n--- QUAN LY CHUONG NUOI ---\n");
        printf("1. Danh sach chuong\n2. Them chuong\n3. Sua chuong\n4. Xoa chuong\n");
        printf("5. Xem thiet bi trong chuong\n6. Go thiet bi khoi chuong\n0. Quay lai\n");
        switch (ask_int("Chon: ", 0, 6)) {
        case 0: return;
        case 1: list_coops(); break;
        case 2: add_coop(); break;
        case 3: edit_coop(); break;
        case 4: delete_coop(); break;
        case 5: {
            int i = choose_coop();
            if (i >= 0)
                list_devices(&g_coops[i]);
            break;
        }
        case 6: remove_device(); break;
        }
    }
}