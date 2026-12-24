#include "common.h"

static int failures;

#define CHECK(cond) \
    ((cond) ? (void)0 : (void)(failures++, fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond)))

static struct config parse(char *text) {
    struct config conf;
    FILE *fp = fmemopen(text, strlen(text), "r");
    if (!fp)
        err(1, "fmemopen");
    parseconf(fp, &conf);
    fclose(fp);
    return conf;
}

int main(void) {
    struct config conf = parse("group=admin\nwrong_pw_sleep=20\nsession_ttl=7\nnopass=0\n");
    CHECK(strcmp(conf.group, "admin") == 0);
    CHECK(conf.wrong_pw_sleep == 20 && conf.session_ttl == 7 && conf.nopass == 0);

    /* Everything but an explicit 0 has to ask for the password. */
    CHECK(parse("group=wheel\n").nopass != 0);
    CHECK(parse("nopass=\n").nopass != 0);
    CHECK(parse("nopass=no\n").nopass != 0);
    CHECK(parse("#nopass=0\n").nopass != 0);

    /* The start time must be sane and must not depend on memory usage. */
    unsigned long long before = 0, after = 0;
    struct timespec now;
    CHECK(getpstartts(getpid(), &before) == 0);
    clock_gettime(CLOCK_BOOTTIME, &now);
    long long age = now.tv_sec - (long long)before / sysconf(_SC_CLK_TCK);
    CHECK(age >= 0 && age < 60);
    void *volatile memory = malloc(64 << 20);
    CHECK(memory && getpstartts(getpid(), &after) == 0 && before == after);
    free(memory);

    char *env[] = {"PATH=/tmp/first::.:/opt/bin", "USE=wayland", "PYTHONPATH=/opt/lib", "HOME=/home/user",
                   "WAYLAND_DISPLAY=wayland-1", "XDG_RUNTIME_DIR=/run/user/1000", NULL};
    importenv(env);
    CHECK(strcmp(getenv("PATH"), SAFE_PATH ":/tmp/first:/opt/bin") == 0);
    CHECK(getenv("USE") && getenv("PYTHONPATH"));
    CHECK(strcmp(getenv("HOME"), "/root") == 0);
    CHECK(strcmp(getenv("WAYLAND_DISPLAY"), "/run/user/1000/wayland-1") == 0);
    CHECK(strcmp(getenv("PULSE_SERVER"), "unix:/run/user/1000/pulse/native") == 0);
    CHECK(strcmp(getenv("PIPEWIRE_RUNTIME_DIR"), "/run/user/1000") == 0);
    CHECK(strcmp(getenv("XDG_RUNTIME_DIR"), "/run/user/0") == 0);

    puts(failures ? "Some tests failed." : "All tests passed.");
    return failures != 0;
}
