#include "common.h"

/* Variables that are safe to hand over to a root process. */
static const char *const env_keep[] = {"COLORTERM", "DISPLAY", "LANG", "LANGUAGE", "LS_COLORS", "TERM", "XAUTHORITY"};

static int keep_env(const char *var) {
    const char *value = strchr(var, '=');
    if (!value)
        return 0;

    size_t len = value - var;
    int keep = strncmp(var, "LC_", 3) == 0;
    for (size_t i = 0; !keep && i < sizeof(env_keep) / sizeof(*env_keep); i++)
        keep = strlen(env_keep[i]) == len && strncmp(var, env_keep[i], len) == 0;

    if (!keep)
        return 0;

    /* Locale and terminal names must not point at files or contain format
     * specifiers. */
    if (strncmp(var, "LC_", 3) == 0 || strncmp(var, "LANG", 4) == 0 || strncmp(var, "TERM=", 5) == 0)
        return strpbrk(value, "/%") == NULL;

    return 1;
}

/* Replaces the caller's environment with a minimal one for root. */
void sanitizeenv(void) {
    extern char **environ;
    char **kept = NULL;
    size_t count = 0;

    for (char **var = environ; var && *var; var++) {
        if (!keep_env(*var))
            continue;

        char **grown = realloc(kept, (count + 1) * sizeof(*kept));
        if (!grown || !(grown[count] = strdup(*var)))
            err(1, "Could not copy the environment");
        kept = grown;
        count++;
    }

    if (clearenv() != 0)
        errx(1, "Could not clear the environment");

    /* putenv keeps the strings, so only the array itself is freed. */
    for (size_t i = 0; i < count; i++) {
        if (putenv(kept[i]) != 0)
            err(1, "putenv");
    }
    free(kept);

    struct passwd *pw = getpwuid(0);
    if (setenv("HOME", pw ? pw->pw_dir : "/root", 1) != 0 ||
        setenv("SHELL", pw && *pw->pw_shell ? pw->pw_shell : "/bin/sh", 1) != 0 ||
        setenv("USER", pw ? pw->pw_name : "root", 1) != 0 ||
        setenv("LOGNAME", pw ? pw->pw_name : "root", 1) != 0 ||
        setenv("PATH", SAFE_PATH, 1) != 0)
        err(1, "setenv");
}

int getconf(FILE *fp, const char *entry, char *result, size_t len_result) {
    char line[256];
    size_t len = strlen(entry);

    rewind(fp);
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strncmp(entry, line, len) == 0 && line[len] == '=') {
            line[strcspn(line, "\n")] = '\0';
            snprintf(result, len_result, "%s", line + len + 1);
            return 0;
        }
    }

    return -1;
}

static unsigned int getconf_uint(FILE *fp, const char *entry, unsigned int max) {
    char value[64], *end;

    if (getconf(fp, entry, value, sizeof(value)) < 0)
        errx(1, "Could not get '%s' entry in config", entry);

    errno = 0;
    unsigned long number = strtoul(value, &end, 10);
    if (*value < '0' || *value > '9' || *end != '\0' || errno != 0 || number > max)
        errx(1, "'%s' must be a number between 0 and %u", entry, max);

    return number;
}

void parseconf(FILE *fp, struct config *conf) {
    char value[64];

    if (getconf(fp, "group", conf->group, sizeof(conf->group)) < 0)
        errx(1, "Could not get 'group' entry in config");

    /* Both are multiplied later on, so keep them from overflowing. */
    conf->wrong_pw_sleep = getconf_uint(fp, "wrong_pw_sleep", UINT_MAX / 1000);
    conf->session_ttl = getconf_uint(fp, "session_ttl", UINT_MAX / 60);

    /* Anything other than an explicit 0 means that a password is required. */
    conf->require_password = 1;
    if (getconf(fp, "require_password", value, sizeof(value)) == 0)
        conf->require_password = strcmp(value, "0") != 0;
    else if (getconf(fp, "nopass", value, sizeof(value)) == 0)
        warnx("'nopass' in the config is ignored, use 'require_password' instead.");
}

void loadconf(const char *path, struct config *conf) {
    struct stat st;

    FILE *fp = fopen(path, "re");
    if (!fp)
        err(1, "Could not open %s", path);

    if (fstat(fileno(fp), &st) < 0)
        err(1, "Could not stat %s", path);
    if (!S_ISREG(st.st_mode) || st.st_uid != 0 || (st.st_mode & (S_IWGRP | S_IWOTH)))
        errx(1, "%s must be a file owned by root and writable only by root.", path);

    parseconf(fp, conf);
    fclose(fp);
}

/* Keeps control characters out of the logs. */
void sanitizestr(char *str) {
    for (; *str; str++) {
        if ((unsigned char)*str < 0x20 || *str == 0x7f)
            *str = '?';
    }
}

void gettty(char *buf, size_t bufsz) {
    for (int fd = 0; fd <= 2; fd++) {
        if (ttyname_r(fd, buf, bufsz) == 0)
            return;
    }
    snprintf(buf, bufsz, "unknown");
}

void logcmd(int priority, const char *user, const char *note, char **program_argv) {
    char tty[64], cwd[PATH_MAX], cmd[1024] = "";
    size_t used = 0;

    gettty(tty, sizeof(tty));
    if (!getcwd(cwd, sizeof(cwd)))
        snprintf(cwd, sizeof(cwd), "unknown");

    for (char **arg = program_argv; *arg && used < sizeof(cmd); arg++)
        used += snprintf(cmd + used, sizeof(cmd) - used, "%s%s", used ? " " : "", *arg);

    sanitizestr(cwd);
    sanitizestr(cmd);
    syslog(priority, "%s : %s%sTTY=%s ; PWD=%s ; COMMAND=%s", user, note ? note : "", note ? " ; " : "", tty, cwd, cmd);
}

void runprog(char **program_argv) {
    if (initgroups("root", 0) < 0 || setgid(0) < 0 || setuid(0) < 0)
        err(1, "Could not switch to root");

    closelog();
    execvp(program_argv[0], program_argv);
    err(1, "%s", program_argv[0]);
}

int ensuredir(void) {
    struct stat st;
    if (stat("/run/boru", &st) == -1) {
        if (mkdir("/run/boru", 0700) == -1)
            err(1, "Could not create /run/boru");
        if (stat("/run/boru", &st) == -1)
            err(1, "Could not open /run/boru");
    }

    if (!S_ISDIR(st.st_mode) || st.st_uid != 0)
        err(1, "Could not fstat /run/boru");

    return 0;
}

int getpstartts(int pid, unsigned long long *startts) {
    char path[256], fc[4096];
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;

    int bytes_read = read(fd, fc, sizeof(fc) - 1);
    close(fd);

    if (bytes_read < 0)
        return -1;

    fc[bytes_read] = '\0';

    char *ptr = strrchr(fc, ')');
    if (!ptr)
        return -1;
    ptr++;

    /* starttime is field 22, and the first field after the name is field 3. */
    int field = 2;
    char *token = strtok(ptr, " ");
    while (token) {
        if (++field == 22) {
            unsigned long long temp_ts = strtoull(token, NULL, 10);
            if (temp_ts == 0 || temp_ts == ULLONG_MAX)
                return -1;
            *startts = temp_ts;
            return 0;
        }
        token = strtok(NULL, " ");
    }
    return -1;
}

void setsession(int pid, unsigned long long startts, unsigned int ts_ttl, int ruid) {
    char ts_str[32], path[1024];

    if (ts_ttl == 0)
        return;

    if (ensuredir() < 0)
        return;

    snprintf(path, sizeof(path), "/run/boru/%d-%d-%llu", ruid, pid, startts);

    int fd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0700);
    if (fd < 0) {
        if (errno == EEXIST)
            return;
        err(1, "Could not open %s", path);
    }

    snprintf(ts_str, sizeof(ts_str), "%llu", (unsigned long long)time(NULL));

    if (write(fd, ts_str, strlen(ts_str)) < 0) {
        close(fd);
        err(1, "Could not write to %s", path);
    }

    close(fd);
}

int getsession(int pid, unsigned long long startts, unsigned int ts_ttl, int ruid) {
    char ts_str[32], path[1024];

    if (ts_ttl == 0)
        return -1;

    if (ensuredir() < 0)
        return -1;

    snprintf(path, sizeof(path), "/run/boru/%d-%d-%llu", ruid, pid, startts);

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        if (errno == ENOENT)
            return -1;
        err(1, "Could not open %s", path);
    }

    ssize_t bytes_read = read(fd, ts_str, sizeof(ts_str) - 1);
    if (bytes_read < 0) {
        close(fd);
        err(1, "Could not read %s", path);
    }

    ts_str[bytes_read] = '\0';
    close(fd);

    unsigned long long file_ts = strtoull(ts_str, NULL, 10);
    unsigned long long current_ts = time(NULL);

    if (current_ts - file_ts > ts_ttl) {
        unlink(path);
        return -1;
    }

    return 0;
}

static volatile sig_atomic_t caught_signal;

static void catch_signal(int sig) {
    caught_signal = sig;
}

/* Reads a line from the terminal. If a signal arrives meanwhile, the terminal
 * is restored before the signal takes effect. */
char *readpassphrase(const char *prompt, char *buf, size_t bufsz, int echo) {
    static const int signals[] = {SIGHUP, SIGINT, SIGQUIT, SIGTERM, SIGTSTP};
    enum { NSIGNALS = sizeof(signals) / sizeof(*signals) };
    struct sigaction old_actions[NSIGNALS], action = {.sa_handler = catch_signal};
    struct termios oldterm, newterm;
    sigset_t blocked, oldmask;
    ssize_t n;

    int ttyfd = open("/dev/tty", O_RDWR | O_CLOEXEC);
    if (ttyfd < 0)
        return NULL;

    sigemptyset(&action.sa_mask);
    sigemptyset(&blocked);
    for (int i = 0; i < NSIGNALS; i++)
        sigaddset(&blocked, signals[i]);

    do {
        n = -1;
        caught_signal = 0;

        if (tcgetattr(ttyfd, &oldterm) < 0)
            break;

        /* The signals are only let through while waiting in ppoll. */
        sigprocmask(SIG_BLOCK, &blocked, &oldmask);
        for (int i = 0; i < NSIGNALS; i++) {
            sigaction(signals[i], NULL, &old_actions[i]);
            if (old_actions[i].sa_handler != SIG_IGN)
                sigaction(signals[i], &action, NULL);
        }

        newterm = oldterm;
        if (!echo)
            newterm.c_lflag &= ~(ECHO | ECHOE | ECHOK | ECHONL);

        if (tcsetattr(ttyfd, TCSAFLUSH, &newterm) == 0) {
            struct pollfd pfd = {.fd = ttyfd, .events = POLLIN};
            int ready = -1;

            if (write(ttyfd, prompt, strlen(prompt)) >= 0) {
                do {
                    ready = ppoll(&pfd, 1, NULL, &oldmask);
                } while (ready < 0 && errno == EINTR && !caught_signal);
            }
            if (ready > 0 && !caught_signal)
                n = read(ttyfd, buf, bufsz - 1);

            if (!echo && write(ttyfd, "\n", 1) < 0)
                n = -1;
            /* Flushing also drops whatever did not fit into the buffer. */
            tcsetattr(ttyfd, TCSAFLUSH, &oldterm);
        }

        for (int i = 0; i < NSIGNALS; i++)
            sigaction(signals[i], &old_actions[i], NULL);
        if (caught_signal)
            raise(caught_signal);
        sigprocmask(SIG_SETMASK, &oldmask, NULL);

        /* Still here after a signal: we were suspended and resumed. */
    } while (caught_signal);

    close(ttyfd);

    if (n <= 0)
        return NULL;

    buf[n] = '\0';
    buf[strcspn(buf, "\n")] = '\0';
    return buf;
}
