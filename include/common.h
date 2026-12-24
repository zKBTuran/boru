#ifndef COMMON_H
#define COMMON_H

#define _GNU_SOURCE
#include <err.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <syslog.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define CONFIG_PATH "/etc/boru.conf"
#define SAFE_PATH "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"

struct config {
    char group[64];
    int wrong_pw_sleep, session_ttl, nopass;
};

void authenticate(const char *user, int need_password, int sleep_ms);
void parseconf(FILE *fp, struct config *conf);
void loadconf(const char *path, struct config *conf);
char **fullenv(void);
void importenv(char **env);
void logcmd(const char *user, const char *note, char **program_argv);
void runprog(char **program_argv, char **env);
int getpstartts(int pid, unsigned long long *startts);
int getsession(const char *path, int ts_ttl);
void setsession(const char *path);
char *readpassphrase(const char *prompt, char *buf, size_t bufsz, int echo);
#endif
