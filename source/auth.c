#include "common.h"

#include <security/pam_appl.h>

#define MAX_TRIES 3

struct conv_state {
    int prompted;
    int failed;
};

static void free_responses(struct pam_response *resp, int count) {
    for (int i = 0; i < count; i++) {
        if (resp[i].resp) {
            explicit_bzero(resp[i].resp, strlen(resp[i].resp));
            free(resp[i].resp);
        }
    }
    free(resp);
}

static int converse(int num_msg, const struct pam_message **msg, struct pam_response **resp, void *data) {
    struct conv_state *state = data;
    char buf[PAM_MAX_RESP_SIZE];

    if (num_msg <= 0 || num_msg > PAM_MAX_NUM_MSG)
        return PAM_CONV_ERR;

    struct pam_response *replies = calloc(num_msg, sizeof(*replies));
    if (!replies)
        return PAM_BUF_ERR;

    for (int i = 0; i < num_msg; i++) {
        const char *text = msg[i]->msg ? msg[i]->msg : "";
        int style = msg[i]->msg_style;

        switch (style) {
        case PAM_PROMPT_ECHO_OFF:
        case PAM_PROMPT_ECHO_ON:
            state->prompted = 1;
            /* Brand the plain password prompt, but keep others (e.g. 2FA). */
            if (strncmp(text, "Password:", 9) == 0)
                text = "(boru) Password: ";

            if (!readpassphrase(text, buf, sizeof(buf), style == PAM_PROMPT_ECHO_ON)) {
                state->failed = 1;
                free_responses(replies, num_msg);
                return PAM_CONV_ERR;
            }

            replies[i].resp = strdup(buf);
            explicit_bzero(buf, sizeof(buf));
            if (!replies[i].resp) {
                free_responses(replies, num_msg);
                return PAM_BUF_ERR;
            }
            break;
        case PAM_ERROR_MSG:
        case PAM_TEXT_INFO:
            fprintf(stderr, "%s\n", text);
            break;
        default:
            free_responses(replies, num_msg);
            return PAM_CONV_ERR;
        }
    }

    *resp = replies;
    return PAM_SUCCESS;
}

/* The delay after a failure is controlled by wrong_pw_sleep instead. */
static void no_delay(int retval, unsigned int usec, void *data) {
    (void)retval;
    (void)usec;
    (void)data;
}

static void ask_password(pam_handle_t *pamh, struct conv_state *state, const char *user, unsigned int sleep_ms) {
    for (int tries = 0; tries < MAX_TRIES; tries++) {
        state->prompted = 0;

        int ret = pam_authenticate(pamh, 0);
        if (ret == PAM_SUCCESS)
            return;

        if (state->failed)
            errx(1, "Could not read the password.");

        syslog(LOG_WARNING, "%s : authentication failure", user);

        /* Rejected without being asked anything, e.g. a locked account. */
        if (!state->prompted)
            errx(1, "Authentication failed: %s", pam_strerror(pamh, ret));

        usleep(sleep_ms * 1000);
        fprintf(stderr, "Wrong password.\n");

        if (ret == PAM_MAXTRIES)
            break;
    }

    errx(1, "Too many wrong password attempts.");
}

/* Returns only if the user may continue. Account checks (expiry, lockout) are
 * done even when no password is needed. */
void authenticate(const char *user, int need_password, unsigned int sleep_ms) {
    struct conv_state state = {0};
    struct pam_conv conv = {converse, &state};
    pam_handle_t *pamh = NULL;
    char tty[64];

    int ret = pam_start("boru", user, &conv, &pamh);
    if (ret != PAM_SUCCESS)
        errx(1, "Could not start PAM");

    gettty(tty, sizeof(tty));
    if (pam_set_item(pamh, PAM_RUSER, user) != PAM_SUCCESS ||
        pam_set_item(pamh, PAM_TTY, tty) != PAM_SUCCESS)
        errx(1, "Could not set up PAM");
#ifdef PAM_FAIL_DELAY
    if (pam_set_item(pamh, PAM_FAIL_DELAY, (const void *)no_delay) != PAM_SUCCESS)
        errx(1, "Could not set up PAM");
#endif

    if (need_password)
        ask_password(pamh, &state, user, sleep_ms);

    ret = pam_acct_mgmt(pamh, 0);
    if (ret != PAM_SUCCESS) {
        syslog(LOG_WARNING, "%s : account check failed: %s", user, pam_strerror(pamh, ret));
        errx(1, "Account check failed: %s", pam_strerror(pamh, ret));
    }

    pam_end(pamh, ret);
}
