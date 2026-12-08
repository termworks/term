#define _GNU_SOURCE
#include "internal.h"

#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#ifndef TERM_LIB_SYSTEMD
#define TERM_LIB_SYSTEMD ""
#endif

#define DBUS_NOTIFY_CAP 64
#define DBUS_EV_COLOR_SCHEME 1
#define DBUS_EV_ACTIVATED 2

typedef struct sd_bus sd_bus;
typedef struct sd_bus_message sd_bus_message;
typedef struct sd_bus_slot sd_bus_slot;
typedef struct sd_bus_error sd_bus_error;
typedef int (*sd_bus_msg_cb)(sd_bus_message *, void *, sd_bus_error *);

struct sdbus_api {
    void *lib;
    int (*open_user)(sd_bus **);
    sd_bus *(*unref)(sd_bus *);
    sd_bus *(*flush_close_unref)(sd_bus *);
    int (*flush)(sd_bus *);
    int (*get_fd)(sd_bus *);
    int (*process)(sd_bus *, sd_bus_message **);
    int (*call)(sd_bus *, sd_bus_message *, uint64_t, sd_bus_error *, sd_bus_message **);
    int (*new_method_call)(sd_bus *, sd_bus_message **, const char *, const char *, const char *, const char *);
    int (*append_basic)(sd_bus_message *, char, const void *);
    int (*open_container)(sd_bus_message *, char, const char *);
    int (*close_container)(sd_bus_message *);
    int (*enter_container)(sd_bus_message *, char, const char *);
    int (*exit_container)(sd_bus_message *);
    int (*read_basic)(sd_bus_message *, char, void *);
    int (*peek_type)(sd_bus_message *, char *, const char **);
    sd_bus_message *(*msg_unref)(sd_bus_message *);
    int (*add_match)(sd_bus *, sd_bus_slot **, const char *, sd_bus_msg_cb, void *);
    sd_bus_slot *(*slot_unref)(sd_bus_slot *);
};

struct notify_slot {
    char id_str[128];
    uint32_t dbus_id;
    int used;
};

struct term_dbus {
    struct sdbus_api api;
    sd_bus *bus;
    sd_bus_slot *slot_settings;
    sd_bus_slot *slot_action;
    sd_bus_slot *slot_closed;
    int color_scheme;
    int color_scheme_changed;
    int activated;
    struct notify_slot slots[DBUS_NOTIFY_CAP];
};

static int load_sdbus_api(struct sdbus_api *api) {
    memset(api, 0, sizeof(*api));
    api->lib = term_dlopen_or("libsystemd.so.0", TERM_LIB_SYSTEMD);
    if (!api->lib) return 0;

    *(void **)&api->open_user = dlsym(api->lib, "sd_bus_open_user");
    *(void **)&api->unref = dlsym(api->lib, "sd_bus_unref");
    *(void **)&api->flush_close_unref = dlsym(api->lib, "sd_bus_flush_close_unref");
    *(void **)&api->flush = dlsym(api->lib, "sd_bus_flush");
    *(void **)&api->get_fd = dlsym(api->lib, "sd_bus_get_fd");
    *(void **)&api->process = dlsym(api->lib, "sd_bus_process");
    *(void **)&api->call = dlsym(api->lib, "sd_bus_call");
    *(void **)&api->new_method_call = dlsym(api->lib, "sd_bus_message_new_method_call");
    *(void **)&api->append_basic = dlsym(api->lib, "sd_bus_message_append_basic");
    *(void **)&api->open_container = dlsym(api->lib, "sd_bus_message_open_container");
    *(void **)&api->close_container = dlsym(api->lib, "sd_bus_message_close_container");
    *(void **)&api->enter_container = dlsym(api->lib, "sd_bus_message_enter_container");
    *(void **)&api->exit_container = dlsym(api->lib, "sd_bus_message_exit_container");
    *(void **)&api->read_basic = dlsym(api->lib, "sd_bus_message_read_basic");
    *(void **)&api->peek_type = dlsym(api->lib, "sd_bus_message_peek_type");
    *(void **)&api->msg_unref = dlsym(api->lib, "sd_bus_message_unref");
    *(void **)&api->add_match = dlsym(api->lib, "sd_bus_add_match");
    *(void **)&api->slot_unref = dlsym(api->lib, "sd_bus_slot_unref");

    if (!api->open_user || !api->unref || !api->flush || !api->get_fd ||
        !api->process || !api->call || !api->new_method_call ||
        !api->append_basic || !api->open_container || !api->close_container ||
        !api->enter_container || !api->exit_container || !api->read_basic ||
        !api->peek_type || !api->msg_unref || !api->add_match || !api->slot_unref) {
        dlclose(api->lib);
        memset(api, 0, sizeof(*api));
        return 0;
    }
    return 1;
}

static int read_variant_u32(const struct sdbus_api *api, sd_bus_message *m, uint32_t *out_val) {
    char t = 0;
    const char *c = NULL;
    int depth = 0;
    while (depth < 4 && api->peek_type(m, &t, &c) > 0 && t == 'v') {
        if (api->enter_container(m, 'v', c) < 0) break;
        depth++;
    }
    int ok = 0;
    if (api->peek_type(m, &t, NULL) > 0 && t == 'u') {
        uint32_t v = 0;
        if (api->read_basic(m, 'u', &v) >= 0) {
            *out_val = v;
            ok = 1;
        }
    }
    while (depth > 0) {
        api->exit_container(m);
        depth--;
    }
    return ok;
}

static int on_setting_changed(sd_bus_message *m, void *userdata, sd_bus_error *err) {
    (void)err;
    struct term_dbus *d = (struct term_dbus *)userdata;
    if (!d || !m) return 0;
    const char *ns = NULL;
    const char *key = NULL;
    if (d->api.read_basic(m, 's', &ns) < 0 || !ns) return 0;
    if (d->api.read_basic(m, 's', &key) < 0 || !key) return 0;
    if (strcmp(ns, "org.freedesktop.appearance") == 0 && strcmp(key, "color-scheme") == 0) {
        uint32_t v = 0;
        if (read_variant_u32(&d->api, m, &v) && v <= 2) {
            if ((int)v != d->color_scheme) {
                d->color_scheme = (int)v;
                d->color_scheme_changed = 1;
            }
        }
    }
    return 0;
}

static int on_action_invoked(sd_bus_message *m, void *userdata, sd_bus_error *err) {
    (void)err;
    struct term_dbus *d = (struct term_dbus *)userdata;
    if (!d || !m) return 0;
    uint32_t nid = 0;
    const char *act = NULL;
    if (d->api.read_basic(m, 'u', &nid) < 0) return 0;
    if (d->api.read_basic(m, 's', &act) < 0) return 0;
    for (int i = 0; i < DBUS_NOTIFY_CAP; i++) {
        if (d->slots[i].used && d->slots[i].dbus_id == nid) {
            d->activated = 1;
            break;
        }
    }
    return 0;
}

static int on_notify_closed(sd_bus_message *m, void *userdata, sd_bus_error *err) {
    (void)err;
    struct term_dbus *d = (struct term_dbus *)userdata;
    if (!d || !m) return 0;
    uint32_t nid = 0;
    uint32_t reason = 0;
    if (d->api.read_basic(m, 'u', &nid) < 0) return 0;
    (void)d->api.read_basic(m, 'u', &reason);
    for (int i = 0; i < DBUS_NOTIFY_CAP; i++) {
        if (d->slots[i].used && d->slots[i].dbus_id == nid) {
            d->slots[i].used = 0;
            d->slots[i].dbus_id = 0;
            d->slots[i].id_str[0] = '\0';
            break;
        }
    }
    return 0;
}

static void query_initial_color_scheme(struct term_dbus *d) {
    if (!d || !d->bus) return;
    sd_bus_message *m = NULL;
    sd_bus_message *reply = NULL;
    if (d->api.new_method_call(
            d->bus, &m,
            "org.freedesktop.portal.Desktop",
            "/org/freedesktop/portal/desktop",
            "org.freedesktop.portal.Settings",
            "Read") < 0 || !m) {
        return;
    }
    if (d->api.append_basic(m, 's', "org.freedesktop.appearance") >= 0 &&
        d->api.append_basic(m, 's', "color-scheme") >= 0 &&
        d->api.call(d->bus, m, 500000ULL, NULL, &reply) >= 0 && reply) {
        uint32_t v = 0;
        if (read_variant_u32(&d->api, reply, &v) && v <= 2) {
            d->color_scheme = (int)v;
        }
        d->api.msg_unref(reply);
    }
    d->api.msg_unref(m);
}

int term_dbus_open(struct term_dbus **out_dbus) {
    if (!out_dbus) return 2;
    *out_dbus = NULL;
    struct term_dbus *d = (struct term_dbus *)calloc(1, sizeof(*d));
    if (!d) return 1;
    if (!load_sdbus_api(&d->api)) {
        *out_dbus = d;
        return 0;
    }
    if (d->api.open_user(&d->bus) < 0 || !d->bus) {
        d->bus = NULL;
        *out_dbus = d;
        return 0;
    }
    query_initial_color_scheme(d);
    d->api.add_match(
        d->bus, &d->slot_settings,
        "type='signal',interface='org.freedesktop.portal.Settings',member='SettingChanged',path='/org/freedesktop/portal/desktop'",
        on_setting_changed, d
    );
    d->api.add_match(
        d->bus, &d->slot_action,
        "type='signal',interface='org.freedesktop.Notifications',member='ActionInvoked',path='/org/freedesktop/Notifications'",
        on_action_invoked, d
    );
    d->api.add_match(
        d->bus, &d->slot_closed,
        "type='signal',interface='org.freedesktop.Notifications',member='NotificationClosed',path='/org/freedesktop/Notifications'",
        on_notify_closed, d
    );
    d->api.flush(d->bus);
    *out_dbus = d;
    return 0;
}

void term_dbus_close(struct term_dbus *d) {
    if (!d) return;
    if (d->slot_settings && d->api.slot_unref) d->api.slot_unref(d->slot_settings);
    if (d->slot_action && d->api.slot_unref) d->api.slot_unref(d->slot_action);
    if (d->slot_closed && d->api.slot_unref) d->api.slot_unref(d->slot_closed);
    if (d->bus) {
        if (d->api.flush_close_unref) d->api.flush_close_unref(d->bus);
        else if (d->api.unref) d->api.unref(d->bus);
    }
    if (d->api.lib) dlclose(d->api.lib);
    free(d);
}

int term_dbus_send_fd(const struct term_dbus *d, const char *abstract_name) {
    if (!d || !d->bus || !d->api.get_fd || !abstract_name || !abstract_name[0]) return -1;
    int fd = d->api.get_fd(d->bus);
    if (fd < 0) return -1;
    size_t nlen = strlen(abstract_name);
    if (nlen + 1 >= sizeof(((struct sockaddr_un *)0)->sun_path)) return -1;

    int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    addr.sun_path[0] = '\0';
    memcpy(addr.sun_path + 1, abstract_name, nlen);
    socklen_t alen = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1 + nlen);
    if (connect(s, (struct sockaddr *)&addr, alen) != 0) {
        close(s);
        return -1;
    }

    char byte = 'B';
    struct iovec iov = { .iov_base = &byte, .iov_len = 1 };
    union {
        char buf[CMSG_SPACE(sizeof(int))];
        struct cmsghdr align;
    } cbuf;
    memset(&cbuf, 0, sizeof(cbuf));
    struct msghdr msg;
    memset(&msg, 0, sizeof(msg));
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;
    msg.msg_control = cbuf.buf;
    msg.msg_controllen = sizeof(cbuf.buf);
    struct cmsghdr *cm = CMSG_FIRSTHDR(&msg);
    cm->cmsg_level = SOL_SOCKET;
    cm->cmsg_type = SCM_RIGHTS;
    cm->cmsg_len = CMSG_LEN(sizeof(int));
    memcpy(CMSG_DATA(cm), &fd, sizeof(int));

    ssize_t sent = sendmsg(s, &msg, MSG_NOSIGNAL);
    close(s);
    return sent == 1 ? 0 : -1;
}

int term_dbus_poll(struct term_dbus *d) {
    if (!d || !d->bus || !d->api.process) return 0;
    for (int i = 0; i < 64; i++) {
        int r = d->api.process(d->bus, NULL);
        if (r <= 0) break;
    }
    int mask = 0;
    if (d->color_scheme_changed) {
        d->color_scheme_changed = 0;
        mask |= DBUS_EV_COLOR_SCHEME;
    }
    if (d->activated) {
        d->activated = 0;
        mask |= DBUS_EV_ACTIVATED;
    }
    return mask;
}

int term_dbus_color_scheme(const struct term_dbus *d) {
    if (!d) return 0;
    return d->color_scheme;
}

static uint32_t find_notify_id(const struct term_dbus *d, const char *id_str) {
    if (!id_str || !id_str[0]) return 0;
    for (int i = 0; i < DBUS_NOTIFY_CAP; i++) {
        if (d->slots[i].used && strcmp(d->slots[i].id_str, id_str) == 0) {
            return d->slots[i].dbus_id;
        }
    }
    return 0;
}

static void save_notify_slot(struct term_dbus *d, const char *id_str, uint32_t dbus_id) {
    if (dbus_id == 0) return;
    int free_i = -1;
    for (int i = 0; i < DBUS_NOTIFY_CAP; i++) {
        if (d->slots[i].used && id_str && id_str[0] && strcmp(d->slots[i].id_str, id_str) == 0) {
            d->slots[i].dbus_id = dbus_id;
            return;
        }
        if (!d->slots[i].used && free_i < 0) free_i = i;
    }
    int idx = (free_i >= 0) ? free_i : 0;
    d->slots[idx].used = 1;
    d->slots[idx].dbus_id = dbus_id;
    snprintf(d->slots[idx].id_str, sizeof(d->slots[idx].id_str), "%s", (id_str && id_str[0]) ? id_str : "");
}

int term_dbus_notify(
    struct term_dbus *d,
    const char *id_str,
    const char *title,
    const char *body,
    int urgency,
    const char *icon_name,
    int timeout_ms
) {
    if (!d || !d->bus) return 0;
    sd_bus_message *m = NULL;
    sd_bus_message *reply = NULL;
    if (d->api.new_method_call(
            d->bus, &m,
            "org.freedesktop.Notifications",
            "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications",
            "Notify") < 0 || !m) {
        return 0;
    }
    uint32_t replaces_id = find_notify_id(d, id_str);
    const char *app_icon = (icon_name && icon_name[0]) ? icon_name : "utilities-terminal";
    const char *sum = (title && title[0]) ? title : "term";
    const char *txt = body ? body : "";
    uint8_t urg = (uint8_t)(urgency < 0 ? 0 : (urgency > 2 ? 2 : urgency));
    int32_t expire = (int32_t)timeout_ms;

    int ok = 1;
    ok = ok && d->api.append_basic(m, 's', "term") >= 0;
    ok = ok && d->api.append_basic(m, 'u', &replaces_id) >= 0;
    ok = ok && d->api.append_basic(m, 's', app_icon) >= 0;
    ok = ok && d->api.append_basic(m, 's', sum) >= 0;
    ok = ok && d->api.append_basic(m, 's', txt) >= 0;

    ok = ok && d->api.open_container(m, 'a', "s") >= 0;
    ok = ok && d->api.append_basic(m, 's', "default") >= 0;
    ok = ok && d->api.append_basic(m, 's', "Focus") >= 0;
    ok = ok && d->api.close_container(m) >= 0;

    ok = ok && d->api.open_container(m, 'a', "{sv}") >= 0;
    ok = ok && d->api.open_container(m, 'e', "sv") >= 0;
    ok = ok && d->api.append_basic(m, 's', "urgency") >= 0;
    ok = ok && d->api.open_container(m, 'v', "y") >= 0;
    ok = ok && d->api.append_basic(m, 'y', &urg) >= 0;
    ok = ok && d->api.close_container(m) >= 0;
    ok = ok && d->api.close_container(m) >= 0;

    ok = ok && d->api.open_container(m, 'e', "sv") >= 0;
    ok = ok && d->api.append_basic(m, 's', "desktop-entry") >= 0;
    ok = ok && d->api.open_container(m, 'v', "s") >= 0;
    ok = ok && d->api.append_basic(m, 's', "term") >= 0;
    ok = ok && d->api.close_container(m) >= 0;
    ok = ok && d->api.close_container(m) >= 0;
    ok = ok && d->api.close_container(m) >= 0;

    ok = ok && d->api.append_basic(m, 'i', &expire) >= 0;

    uint32_t nid = 0;
    if (ok && d->api.call(d->bus, m, 1500000ULL, NULL, &reply) >= 0 && reply) {
        if (d->api.read_basic(reply, 'u', &nid) >= 0 && nid > 0) {
            save_notify_slot(d, id_str, nid);
        }
        d->api.msg_unref(reply);
    }
    d->api.msg_unref(m);
    return (int)nid;
}

int term_dbus_close_notify(struct term_dbus *d, const char *id_str) {
    if (!d || !d->bus || !id_str || !id_str[0]) return 0;
    uint32_t nid = 0;
    for (int i = 0; i < DBUS_NOTIFY_CAP; i++) {
        if (d->slots[i].used && strcmp(d->slots[i].id_str, id_str) == 0) {
            nid = d->slots[i].dbus_id;
            d->slots[i].used = 0;
            d->slots[i].dbus_id = 0;
            d->slots[i].id_str[0] = '\0';
            break;
        }
    }
    if (nid == 0) return 0;
    sd_bus_message *m = NULL;
    sd_bus_message *reply = NULL;
    if (d->api.new_method_call(
            d->bus, &m,
            "org.freedesktop.Notifications",
            "/org/freedesktop/Notifications",
            "org.freedesktop.Notifications",
            "CloseNotification") < 0 || !m) {
        return 0;
    }
    if (d->api.append_basic(m, 'u', &nid) >= 0 &&
        d->api.call(d->bus, m, 1000000ULL, NULL, &reply) >= 0 && reply) {
        d->api.msg_unref(reply);
    }
    d->api.msg_unref(m);
    return 1;
}
