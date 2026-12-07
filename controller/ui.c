#include<stdio.h>
#include<stdlib.h>
#include<string.h>

#include "utils.h"
#include "controller.h"

void ask(const char *prompt, char *buf, int size)
{
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, size, stdin)) { 
        printf("\n");
        exit(0);
    }
    if (!strchr(buf, '\n')) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;
    }
    trim(buf);
}

int ask_int(const char *prompt, int min, int max)
{
    char buf[64];
    for (;;) {
        ask(prompt, buf, sizeof buf); // ChatGPT bao lam nhu nay cho an toan =))
        char *end;
        long v = strtol(buf, &end, 10);
        if (buf[0] != '\0' && *end == '\0' && v >= min && v <= max)
            return (int)v;
        printf("Hay nhap so tu %d den %d\n", min, max);
    }
}

void ask_word(const char *prompt, char *buf, int size)
{
    ask(prompt, buf, size);
    for (int i = 0; buf[i]; i++)
        if (buf[i] == ' ' || buf[i] == '=')
            buf[i] = '_';
}
