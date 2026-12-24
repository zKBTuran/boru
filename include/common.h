#ifndef COMMON_H
#define COMMON_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <poll.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <syslog.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define CONFIG_PATH "/etc/boru.conf"
#define SAFE_PATH "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"

struct config {
    char group[64];
    unsigned int wrong_pw_sleep; /* milliseconds */
    unsigned int session_ttl;    /* minutes */
    int require_password;
};

/* auth.c */
void authenticate(const char *user, int need_password, unsigned int sleep_ms);

/* utils.c */
int ensuredir(void);
void loadconf(const char *path, struct config *conf);
void parseconf(FILE *fp, struct config *conf);
int getconf(FILE *fp, const char *entry, char *result, size_t len_result);
void sanitizeenv(void);
void sanitizestr(char *str);
void gettty(char *buf, size_t bufsz);
void logcmd(int priority, const char *user, const char *note, char **program_argv);
void runprog(char **program_argv);
int getpstartts(int pid, unsigned long long *startts);
int getsession(int pid, unsigned long long startts, unsigned int ts_ttl, int ruid);
void setsession(int pid, unsigned long long startts, unsigned int ts_ttl, int ruid);
char *readpassphrase(const char *prompt, char *buf, size_t bufsz, int echo);

#endif
