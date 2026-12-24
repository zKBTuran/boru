#include "common.h"

void parseconf(FILE *fp, struct config *conf) {
    char line[256];

    *conf = (struct config){"wheel", 1000, 5, 1};
    while (fgets(line, sizeof(line), fp)) {
        sscanf(line, "group=%63s", conf->group);
        sscanf(line, "wrong_pw_sleep=%6d", &conf->wrong_pw_sleep);
        sscanf(line, "session_ttl=%6d", &conf->session_ttl);
        sscanf(line, "nopass=%d", &conf->nopass);
    }

    if (conf->wrong_pw_sleep < 0 || conf->session_ttl < 0)
        errx(1, "wrong_pw_sleep and session_ttl can't be negative.");
}

void loadconf(const char *path, struct config *conf) {
    struct stat st;
    FILE *fp = fopen(path, "re");

    if (!fp || fstat(fileno(fp), &st) < 0)
        err(1, "Could not open %s", path);
    if (st.st_uid != 0 || st.st_mode & (S_IWGRP | S_IWOTH))
        errx(1, "%s must be owned by root and writable only by root.", path);

    parseconf(fp, conf);
    fclose(fp);
}

/* Replaces the caller's environment with a minimal one for root. */
void sanitizeenv(void) {
    static const char *const keep[] = {
        "TERM", "COLORTERM", "LS_COLORS", "DISPLAY", "XAUTHORITY", "LANG", "LANGUAGE", "LC_ALL",
        "LC_COLLATE", "LC_CTYPE", "LC_MESSAGES", "LC_MONETARY", "LC_NUMERIC", "LC_TIME"};
    enum { COUNT = sizeof(keep) / sizeof(*keep) };
    char *values[COUNT];

    for (int i = 0; i < COUNT; i++) {
        char *value = getenv(keep[i]);
        /* Only XAUTHORITY is supposed to be a path. */
        if (value && strcmp(keep[i], "XAUTHORITY") != 0 && strpbrk(value, "/%"))
            value = NULL;
        values[i] = value ? strdup(value) : NULL;
    }

    if (clearenv() || setenv("PATH", SAFE_PATH, 1) || setenv("HOME", "/root", 1) ||
        setenv("USER", "root", 1) || setenv("LOGNAME", "root", 1) || setenv("SHELL", "/bin/sh", 1))
        errx(1, "Could not set the environment");

    for (int i = 0; i < COUNT; i++) {
        if (values[i])
            setenv(keep[i], values[i], 1);
    }
}

void logcmd(const char *user, const char *note, char **program_argv) {
    char cmd[1024] = "";

    for (size_t len = 0; *program_argv && len < sizeof(cmd); program_argv++)
        len += snprintf(cmd + len, sizeof(cmd) - len, " %s", *program_argv);

    /* Control characters could be used to forge log entries. */
    for (char *c = cmd; *c; c++) {
        if ((unsigned char)*c < ' ' || *c == 0x7f)
            *c = '?';
    }
    syslog(LOG_AUTHPRIV | LOG_NOTICE, "%s %s:%s", user, note, cmd);
}

void runprog(char **program_argv) {
    if (initgroups("root", 0) < 0 || setgid(0) < 0 || setuid(0) < 0)
        err(1, "Could not switch to root");

    execvp(program_argv[0], program_argv);
    err(1, "%s", program_argv[0]);
}

int getpstartts(int pid, unsigned long long *startts) {
    char path[64], fc[4096];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    FILE *fp = fopen(path, "re");
    if (!fp)
        return -1;
    fc[fread(fc, 1, sizeof(fc) - 1, fp)] = '\0';
    fclose(fp);

    /* The name may contain spaces, so start after it, at field 3. */
    char *ptr = strrchr(fc, ')');
    if (!ptr)
        return -1;
    strtok(ptr, " ");
    for (int field = 3; field < 22; field++)
        strtok(NULL, " ");

    char *token = strtok(NULL, " ");
    *startts = token ? strtoull(token, NULL, 10) : 0;
    return *startts ? 0 : -1;
}

/* A session is a file which is as old as the last password entry. */
int getsession(const char *path, int ts_ttl) {
    struct stat st;
    if (stat(path, &st) < 0)
        return 0;

    time_t age = time(NULL) - st.st_mtime;
    return age >= 0 && age < ts_ttl;
}

void setsession(const char *path) {
    mkdir("/run/boru", 0700);
    int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
    if (fd < 0)
        err(1, "Could not open %s", path);
    close(fd);
}

char *readpassphrase(const char *prompt, char *buf, size_t bufsz, int echo) {
    struct termios oldterm, newterm;
    ssize_t n = -1;

    int ttyfd = open("/dev/tty", O_RDWR | O_CLOEXEC);
    if (ttyfd < 0 || tcgetattr(ttyfd, &oldterm) < 0)
        return NULL;

    /* Ctrl-C ends the line instead of killing us with echo turned off. */
    newterm = oldterm;
    newterm.c_lflag &= ~(ISIG | (echo ? 0 : ECHO | ECHONL));
    newterm.c_cc[VEOL] = oldterm.c_cc[VINTR];

    if (tcsetattr(ttyfd, TCSAFLUSH, &newterm) == 0 && write(ttyfd, prompt, strlen(prompt)) >= 0)
        n = read(ttyfd, buf, bufsz);
    tcsetattr(ttyfd, TCSAFLUSH, &oldterm);
    if (!echo)
        dprintf(ttyfd, "\n");
    close(ttyfd);

    if (n < 1 || buf[n - 1] != '\n')
        return NULL;
    buf[n - 1] = '\0';
    return buf;
}
