#include "common.h"

#define VERSION "1.2.0"

static int is_allowed(const struct passwd *pw, const char *groupname) {
    struct group *grp = getgrnam(groupname);
    if (!grp)
        errx(1, "The group '%s' does not exist.", groupname);

    int allowed = pw->pw_gid == grp->gr_gid;
    for (char **member = grp->gr_mem; *member && !allowed; member++)
        allowed = strcmp(*member, pw->pw_name) == 0;
    return allowed;
}

int main(int argc, char **argv) {
    struct config conf;
    unsigned long long startts;
    char session[64];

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

    /* Hide the caller's environment from PAM, only the command gets it. */
    char **env = environ;
    environ = NULL;

    int ruid = getuid(), ppid = getppid();
    if (ruid == 0)
        runprog(&argv[1], env);

    loadconf(CONFIG_PATH, &conf);

    struct passwd *pw = getpwuid(ruid);
    char *user = pw ? strdup(pw->pw_name) : NULL; /* PAM may overwrite pw */
    if (!user)
        errx(1, "Could not get user info");

    if (!is_allowed(pw, conf.group)) {
        logcmd(user, "was not allowed to run", &argv[1]);
        errx(1, "You are not allowed to execute boru.");
    }

    /* A session belongs to the process that started us, usually a shell. */
    int use_session = conf.nopass != 0 && conf.session_ttl > 0 && getpstartts(ppid, &startts) == 0;
    if (use_session)
        snprintf(session, sizeof(session), "/run/boru/%d-%d-%llu", ruid, ppid, startts);

    /* nopass=0 means that no password is needed. */
    int need_password = conf.nopass != 0 && !(use_session && getsession(session, conf.session_ttl * 60));
    authenticate(user, need_password, conf.wrong_pw_sleep);
    if (need_password && use_session)
        setsession(session);

    /* Without a password there is nothing left that this could bypass. */
    if (conf.nopass == 0)
        env = fullenv();

    logcmd(user, "ran", &argv[1]);
    runprog(&argv[1], env);
}
