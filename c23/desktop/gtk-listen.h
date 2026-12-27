// Linux transport for apps/listen-fixture. Contract state, framing and
// every descriptor watch run on GTK's main context. No network sockets.
#include <errno.h>
#include <fcntl.h>
#include <glib-unix.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#define LISTEN_DIRECTORY "/tmp/exact-listen-fixture"
#define LISTEN_NAME "echo.sock"
enum { MAX_CLIENTS = 16, LINE_BYTES = 950, OUTPUT_BYTES = 1 << 20 };
typedef struct {
    int fd, id;
    guint input, output, timeout;
    bool ending;
    GByteArray *pending;
    size_t used;
    char line[LINE_BYTES + 2];
} Client;
static struct {
    bool enabled, takeover;
    int dir, lock, server, sequence;
    dev_t device;
    ino_t inode;
    guint incoming, watch;
    Client clients[MAX_CLIENTS];
} listener = {.dir = -1, .lock = -1, .server = -1};

static void end_client(Client *c, const char *reason) {
    if (!c->id) return;
    g_clear_handle_id(&c->input, g_source_remove);
    g_clear_handle_id(&c->output, g_source_remove);
    g_clear_handle_id(&c->timeout, g_source_remove);
    close(c->fd);
    g_byte_array_unref(c->pending);
    if (reason) ex_listen_end(c->id, reason);
    *c = (Client){0};
}

static gboolean first_line_timeout(gpointer data) {
    end_client(data, "timeout");
    refresh();
    return G_SOURCE_REMOVE;
}

// Drain queued replies before honoring bye or Answer later. Slow readers
// never block the event loop and cannot grow the output queue indefinitely.
static gboolean write_ready(int fd, GIOCondition events, gpointer data) {
    (void)events;
    Client *c = data;
    GByteArray *out = c->pending;
    ssize_t n = send(fd, out->data, out->len, MSG_NOSIGNAL);
    if (n > 0) {
        g_byte_array_remove_range(out, 0, n);
        if (out->len) return G_SOURCE_CONTINUE;
        c->output = 0;
        if (!c->ending) return G_SOURCE_REMOVE;
        end_client(c, "app");
    } else if (n < 0 && (errno == EINTR || errno == EAGAIN))
        return G_SOURCE_CONTINUE;
    else
        end_client(c, "peer");
    refresh();
    return G_SOURCE_REMOVE;
}

static void reply(Client *c, const char *line, bool end) {
    if (line && *line) {
        size_t n = strlen(line);
        if (c->pending->len + n + 1 > OUTPUT_BYTES) {
            end_client(c, "overflow");
            return;
        }
        g_byte_array_append(c->pending, (const guint8 *)line, n);
        g_byte_array_append(c->pending, (const guint8 *)"\n", 1);
        if (!c->output) c->output = g_unix_fd_add(c->fd, G_IO_OUT, write_ready, c);
    }
    if (end) {
        c->ending = true;
        g_clear_handle_id(&c->input, g_source_remove);
        if (!c->output) end_client(c, "app");
    }
}

static gboolean read_ready(int fd, GIOCondition events, gpointer data) {
    (void)events;
    Client *c = data;
    char buffer[4096];
    ssize_t n = recv(fd, buffer, sizeof buffer, 0);
    if (n < 0 && (errno == EINTR || errno == EAGAIN)) return G_SOURCE_CONTINUE;
    if (n <= 0) end_client(c, "peer");
    for (ssize_t i = 0; i < n && c->id && !c->ending; ++i) {
        if (buffer[i] == '\n') {
            if (c->used && c->line[c->used - 1] == '\r') --c->used;
            c->line[c->used] = 0;
            if (!g_utf8_validate(c->line, c->used, NULL)) {
                end_client(c, "overflow");
                break;
            }
            c->used = 0;
            g_clear_handle_id(&c->timeout, g_source_remove);
            const char *answer = ex_listen_line(c->id, c->line);
            reply(c, answer, !answer);
        } else if (c->used < LINE_BYTES || (c->used == LINE_BYTES && buffer[i] == '\r')) {
            c->line[c->used++] = buffer[i];
        } else {
            end_client(c, "overflow");
        }
    }
    refresh();
    return c->id && !c->ending;
}

static gboolean accept_ready(int fd, GIOCondition events, gpointer data) {
    (void)events;
    (void)data;
    int peer = accept4(fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (peer < 0) return G_SOURCE_CONTINUE;
    struct ucred who;
    socklen_t length = sizeof who;
    if (!getsockopt(peer, SOL_SOCKET, SO_PEERCRED, &who, &length) && who.uid == geteuid()) {
        for (int i = 0; i < MAX_CLIENTS; ++i) {
            Client *c = &listener.clients[i];
            if (c->id || listener.sequence == INT_MAX) continue;
            *c = (Client){.fd = peer, .id = ++listener.sequence, .pending = g_byte_array_new()};
            c->input = g_unix_fd_add(peer, G_IO_IN, read_ready, c);
            c->timeout = g_timeout_add_seconds(30, first_line_timeout, c);
            return G_SOURCE_CONTINUE;
        }
    }
    close(peer);
    return G_SOURCE_CONTINUE;
}

static bool private_directory(void) {
#ifdef EX_GTK_TEST
    extern const char *test_listen_dir(void);
    const char *dir = test_listen_dir();
#else
    const char *dir = LISTEN_DIRECTORY;
#endif
    if (mkdir(dir, 0700) && errno != EEXIST) return false;
    listener.dir = open(dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    struct stat st;
    if (listener.dir < 0 || fstat(listener.dir, &st) || st.st_uid != geteuid() ||
        (st.st_mode & 0777) != 0700) return false;
    listener.lock = openat(listener.dir, LISTEN_NAME ".lock",
                           O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, 0600);
    return listener.lock >= 0 && !fstat(listener.lock, &st) && S_ISREG(st.st_mode) &&
           st.st_uid == geteuid() && st.st_nlink == 1;
}

// Linux lacks bindat. Resolve names relative to the directory descriptor
// we checked, including if the parent is moved during setup.
static struct sockaddr_un socket_address(const char *name) {
    struct sockaddr_un address = {.sun_family = AF_UNIX};
    g_snprintf(address.sun_path, sizeof address.sun_path, "/proc/self/fd/%d/%s", listener.dir, name);
    return address;
}

static bool stale_socket(void) {
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;
    struct sockaddr_un name = socket_address(LISTEN_NAME);
    bool stale = connect(fd, (struct sockaddr *)&name, sizeof name) < 0 && errno == ECONNREFUSED;
    close(fd);
    return stale;
}

// host/listen/src/bind.rs publishes a private socket atomically. The
// adjacent lock also protects removal after another instance takes over.
static const char *publish_socket(bool takeover) {
    if (flock(listener.lock, LOCK_EX | LOCK_NB)) return "error AddressInUse: socket is changing";
    const char *error = "error Network: cannot publish socket";
    struct stat st;
    bool occupied = fstatat(listener.dir, LISTEN_NAME, &st, AT_SYMLINK_NOFOLLOW) == 0;
    if (occupied && (!S_ISSOCK(st.st_mode) || st.st_uid != geteuid())) {
        error = "error Refused: not a user-owned socket";
    } else if (occupied && !takeover && !stale_socket()) {
        error = "error AddressInUse: socket is listening";
    } else if (occupied || errno == ENOENT) {
        char stage[48];
        g_snprintf(stage, sizeof stage, ".echo-%08x", g_random_int());
        struct sockaddr_un addr = socket_address(stage);
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
        if (fd >= 0 && !bind(fd, (struct sockaddr *)&addr, sizeof addr)) {
            if (!fchmodat(listener.dir, stage, 0600, 0) && !listen(fd, MAX_CLIENTS) &&
                !fstatat(listener.dir, stage, &st, AT_SYMLINK_NOFOLLOW) &&
                !renameat2(listener.dir, stage, listener.dir, LISTEN_NAME, occupied ? 0 : RENAME_NOREPLACE)) {
                listener.server = fd;
                listener.device = st.st_dev;
                listener.inode = st.st_ino;
                listener.incoming = g_unix_fd_add(fd, G_IO_IN, accept_ready, NULL);
                error = NULL;
            } else
                unlinkat(listener.dir, stage, 0);
        }
        if (error && fd >= 0) close(fd);
    }
    flock(listener.lock, LOCK_UN);
    return error;
}

static bool owns_socket(void) {
    struct stat st;
    return !fstatat(listener.dir, LISTEN_NAME, &st, AT_SYMLINK_NOFOLLOW) &&
           st.st_dev == listener.device && st.st_ino == listener.inode;
}

static void stop_accepting(void) {
    g_clear_handle_id(&listener.incoming, g_source_remove);
    if (listener.server >= 0) close(listener.server);
    listener.server = -1;
}

// Keep existing connections during a takeover and resume when the other
// instance releases its socket. A displaced instance never takes it back.
static gboolean check_holder(gpointer data) {
    (void)data;
    if (listener.server >= 0 && !owns_socket()) stop_accepting();
    struct stat st;
    if (listener.server < 0 && fstatat(listener.dir, LISTEN_NAME, &st, AT_SYMLINK_NOFOLLOW) &&
        errno == ENOENT) publish_socket(false);
    return G_SOURCE_CONTINUE;
}

static void stop_listening(void) {
    g_clear_handle_id(&listener.watch, g_source_remove);
    for (int i = 0; i < MAX_CLIENTS; ++i) end_client(&listener.clients[i], NULL);
    if (listener.server >= 0 && !flock(listener.lock, LOCK_EX | LOCK_NB)) {
        if (owns_socket()) unlinkat(listener.dir, LISTEN_NAME, 0);
        flock(listener.lock, LOCK_UN);
    }
    stop_accepting();
    if (listener.lock >= 0) close(listener.lock);
    if (listener.dir >= 0) close(listener.dir);
    listener.lock = listener.dir = -1;
    listener.enabled = false;
}

static void update_listener(void) {
    const char *path = ex_listen_path();
    bool on = *path, takeover = ex_listen_takeover();
    if (on != listener.enabled || (on && takeover != listener.takeover)) {
        stop_listening();
        if (on) {
            listener.enabled = true;
            listener.takeover = takeover;
            const char *error = "error Refused: expected the private fixture directory";
            if (!strcmp(path, LISTEN_DIRECTORY "/" LISTEN_NAME) && private_directory())
                error = publish_socket(takeover);
            if (!error) listener.watch = g_timeout_add_seconds(1, check_holder, NULL);
            ex_listen_status(error ? error : "listening");
        }
    }
    int answer = ex_take_answer();
    if (answer > 0)
        for (int i = 0; i < MAX_CLIENTS; ++i)
            if (listener.clients[i].id == answer) reply(&listener.clients[i], "later: answered", true);
}
