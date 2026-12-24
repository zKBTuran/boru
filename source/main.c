#include "common.h"

#define VERSION "1.2.0"

static int is_allowed(const struct passwd *pw, const char *groupname) {
    struct group *grp = getgrnam(groupname);
    if (!grp)
        errx(1, "The group '%s' does not exist.", groupname);

    /* gr_mem does not list users who have this as their primary group. */
    if (pw->pw_gid == grp->gr_gid)
        return 1;

    for (char **member = grp->gr_mem; *member; member++) {
        if (strcmp(*member, pw->pw_name) == 0)
            return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    struct config conf;

    if (argc < 2) {
        printf(" _               \n"
               "| |_ ___ ___ _ _ \n"
               "| . | . |  _| | |\n"
               "|___|___|_| |___|\n\n");
        printf("Version is %s!\n", VERSION);
        printf("Usage: boru [command]\n");
        return 0;
    }

    if (geteuid() != 0)
        errx(1, "The boru binary needs to be installed as SUID.");

    /* Nothing after this point should see the caller's environment. */
    sanitizeenv();
    openlog("boru", 0, LOG_AUTHPRIV);

    int ruid = getuid();
    if (ruid == 0)
        runprog(&argv[1]);

    loadconf(CONFIG_PATH, &conf);

    struct passwd *pw = getpwuid(ruid);
    if (!pw)
        errx(1, "Could not get user info");

    /* PAM modules may overwrite the static buffer behind pw. */
    char *user = strdup(pw->pw_name);
    if (!user)
        err(1, "strdup");

    if (!is_allowed(pw, conf.group)) {
        logcmd(LOG_WARNING, user, "user not allowed", &argv[1]);
        errx(1, "You are not allowed to execute boru.");
    }

    /* Identify the parent before prompting, so that a session can only ever
     * belong to the process that actually started us. */
    unsigned int ts_ttl = conf.session_ttl * 60;
    unsigned long long startts = 0;
    int ppid = getppid();
    if (ppid <= 1 || getpstartts(ppid, &startts) < 0)
        ts_ttl = 0;

    int need_password = conf.require_password && getsession(ppid, startts, ts_ttl, ruid) != 0;

    authenticate(user, need_password, conf.wrong_pw_sleep);

    if (need_password)
        setsession(ppid, startts, ts_ttl, ruid);

    logcmd(LOG_NOTICE, user, NULL, &argv[1]);
    runprog(&argv[1]);
}
