#include<stdio.h>
#include<string.h>
#include<signal.h>
#include<sys/stat.h>

#include "utils.h"
#include "controller.h"

char g_data_dir[64] = "data";
char g_app_id[9]; //doc 8 ki tu, tranh overflow nen dat gioi han arr[9]

static void load_app_id() {
    char path[123];
    snprintf(path, sizeof(path), "%s/app_id.txt", g_data_dir);

    FILE *f = fopen(path, "r"); 
    if (f && fscanf(f, "%8s", g_app_id) == 1 && strlen(g_app_id) == 8) {
        fclose(f);
        return;
    }

    if (f) fclose(f); //mo duoc file nhung khong doc duoc gi

    random_hex(g_app_id, 8);
    f = fopen(path, "w");
    if(f) {
        fprintf(f, "%s\n", g_app_id);
        fclose(f);
    }
    printf("ID app loi roi, da tao ID app moi la: %s\n", g_app_id);

}

int main(int argc, char *argv[]) {

    if(argc > 1) {
        snprintf(g_data_dir, sizeof(g_data_dir), "%s", argv[1]);
    }
    signal(SIGPIPE, SIG_IGN);
    mkdir(g_data_dir, 0775);
    load_app_id();
    coop_load();

    for (;;) {
        printf("\n===== CHICKEN FARM CONTROLLER (App ID: %s) =====\n", g_app_id);
        printf("1. Quan ly chuong nuoi\n");
        printf("2. Quet thiet bi\n");
        printf("3. Dieu khien thiet bi\n");
        printf("4. Tong quan chuong\n");
        printf("0. Thoat\n");
        int c = ask_int("Chon: ", 0, 4);

        if (c == 0)
            break;
        switch (c) {
            case 1: coop_menu(); break;
            case 2: scan_menu(); break;
            case 3: control_menu(); break;
            case 4: overview_menu(); break;
        }
    }
    close_all_sessions();
    printf("Tam biet.\n");

    return 0;
}