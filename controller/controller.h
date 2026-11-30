#ifndef CONTROLLER_H
#define CONTROLLER_H

extern char g_app_id[9];
extern char g_data_dir[64];

void ask(const char *prompt, char *buf, int size);
int  ask_int(const char *prompt, int min, int max);

#endif