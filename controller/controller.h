#ifndef CONTROLLER_H
#define CONTROLLER_H

#define MAX_COOPS     16
#define MAX_COOP_DEVS 16

typedef struct {
    char id[16];
    char type[16];
    char name[32];
    char ip[32];
    int  port;
} coop_dev_t;

typedef struct {
    char       name[32];
    char       location[48];
    int        chickens;
    coop_dev_t devs[MAX_COOP_DEVS];
    int        ndevs;
} coop_t;

extern coop_t g_coops[MAX_COOPS];
extern int g_ncoops;
extern char g_app_id[9];
extern char g_data_dir[64];

void ask(const char *prompt, char *buf, int size);
int  ask_int(const char *prompt, int min, int max);
void ask_word(const char *prompt, char *buf, int size);

void coop_load(void);
void coop_save(void);
void coop_menu(void);
void list_coops(void);
int choose_coop(void);
int choose_device(coop_t *c);
coop_t *find_coop_of(const char *dev_id);

void    scan_menu(void);

int  dev_login(coop_dev_t *dev); /* hỏi mật khẩu, CONNECT; 0 = ok */
int  dev_cmd(coop_dev_t *dev, char *resp, int size, const char *cmd, const char *args);
int  dev_read_line(coop_dev_t *dev, char *out, int size);
void dev_logout(coop_dev_t *dev);
int  is_connected(const char *id);
void close_all_sessions(void);

void control_menu(void);
void overview_menu(void);
#endif