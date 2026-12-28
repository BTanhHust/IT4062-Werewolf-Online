#define _POSIX_C_SOURCE 200809L
#include "framing.h"
#include "protocol.h"
#include "auth_command.h"
#include "room.h"
#include "audit.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <time.h>

#define WW_MAX_CLIENTS WW_MAX_SESSIONS
#define WW_TX_CAP 32768u
#define WW_IO_CHUNK 4096u

typedef struct {
    int fd;
    const char *closing;
    uint64_t connection;
    ww_framer input;
    char output[WW_TX_CAP];
    size_t sent;
    size_t end;
    size_t slot;
    ww_accounts *accounts;
    ww_sessions *sessions;
    ww_lobby *lobby;
} client;

static volatile sig_atomic_t running = 1;

static void stop_server(int sig)
{
    (void)sig;
    running = 0;
}

static int nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return flags == -1 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static ww_actor actor(const client *c)
{
    const ww_account *user = ww_session_current(c->sessions, c->slot);
    return (ww_actor){c->connection, user ? user->id : 0, ww_room_id(c->lobby, c->slot)};
}

static void disconnect(client *c, const char *reason)
{
    if (c->fd >= 0) {
        ww_audit_event(actor(c), "DISCONNECT", reason);
        ww_room_leave(c->lobby, c->slot);
        ww_session_logout(c->sessions, c->slot);
        close(c->fd);
    }
    c->fd = -1;
}

static void connect_client(client *c, int fd)
{
    static uint64_t serial;
    c->fd = fd;
    c->connection = ++serial;
    c->closing = NULL;
    ww_audit_event(actor(c), "CONNECT", "ACCEPT");
    c->sent = 0;
    c->end = 0;
    ww_framer_init(&c->input);
}

static int enqueue(client *c, const char *message)
{
    size_t n = strlen(message);
    size_t pending = c->end - c->sent;
    if (n > WW_TX_CAP - pending) {
        return -1; /* Slow client must not block other connections. */
    }
    if (n > WW_TX_CAP - c->end) {
        memmove(c->output, c->output + c->sent, pending);
        c->sent = 0;
        c->end = pending;
    }
    memcpy(c->output + c->end, message, n);
    c->end += n;
    return 0;
}

static uint64_t monotonic_ms(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

static int process_line(void *context, const char *line)
{
    client *c = context;
    char response[WW_RESPONSE_CAP];
    ww_action action = WW_KEEP_CONNECTION;
    ww_lobby_tick(c->lobby, monotonic_ms());
    int leaving = !strcmp(line, "LOGOUT") || !strcmp(line, "ROOM_LEAVE");
    ww_actor before = {0};
    if (leaving) before = actor(c);
    if (strcmp(line, "LOGOUT") == 0) ww_room_leave(c->lobby, c->slot);
    if (!ww_room_command(c->lobby, c->sessions, c->slot, line, response) &&
        !ww_auth_command(c->accounts, c->sessions, c->slot, line, response))
        action = ww_handle_command(line, response);
    ww_audit_command(leaving ? before : actor(c), line, response);
    if (enqueue(c, response) != 0) {
        disconnect(c, "TX_FULL");
        return 1;
    }
    if (action == WW_CLOSE_CONNECTION) {
        c->closing = "QUIT";
        return 1;
    }
    return 0;
}

static void read_client(client *c)
{
    char buffer[WW_IO_CHUNK];
    ssize_t n = recv(c->fd, buffer, sizeof buffer, 0);
    if (n == 0) {
        c->closing = "EOF";
        return;
    }
    if (n < 0) {
        if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            disconnect(c, "READ_ERROR");
        }
        return;
    }
    ww_frame_result result = ww_framer_feed(&c->input, buffer, (size_t)n,
                                            process_line, c);
    if (result == WW_FRAME_INVALID) {
        ww_audit_event(actor(c), "REJECT", "BAD_FRAME");
        if (enqueue(c, "ERR BAD_FRAME\n") != 0) {
            disconnect(c, "TX_FULL");
        } else {
            c->closing = "BAD_FRAME";
        }
    }
}

static void write_client(client *c)
{
    if (c->sent >= c->end) {
        return;
    }
    ssize_t n = send(c->fd, c->output + c->sent, c->end - c->sent, 0);
    if (n > 0) {
        c->sent += (size_t)n;
        if (c->sent == c->end) {
            c->sent = c->end = 0;
        }
    } else if (n == 0 ||
               (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) {
        disconnect(c, "WRITE_ERROR");
    }
}

static void accept_clients(int listener, client *clients)
{
    for (int count = 0; count < 32; ++count) {
        int fd = accept(listener, NULL, NULL);
        if (fd == -1) {
            if (errno == EINTR) {
                continue;
            }
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                perror("accept");
            }
            return;
        }
        if (nonblocking(fd) == -1) {
            close(fd);
            continue;
        }
        int slot;
        for (slot = 0; slot < WW_MAX_CLIENTS; ++slot) {
            if (clients[slot].fd == -1) {
                break;
            }
        }
        if (slot == WW_MAX_CLIENTS) {
            ww_audit_event((ww_actor){0}, "REJECT", "SERVER_FULL");
            const char full[] = "ERR SERVER_FULL\n";
            (void)send(fd, full, sizeof full - 1, 0);
            close(fd);
        } else {
            connect_client(&clients[slot], fd);
        }
    }
}

static int parse_port(const char *value, unsigned short *port)
{
    char *end = NULL;
    errno = 0;
    long candidate = strtol(value, &end, 10);
    if (errno != 0 || !value[0] || *end != '\0' ||
        candidate < 0 || candidate > 65535) {
        return -1;
    }
    *port = (unsigned short)candidate;
    return 0;
}

static int create_listener(const char *address, unsigned short port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    int reuse = 1;
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, address, &addr.sin_addr) != 1) {
        close(fd);
        errno = EINVAL;
        return -1;
    }
    if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) < 0 ||
        nonblocking(fd) < 0 ||
        bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        listen(fd, WW_MAX_CLIENTS) < 0) {
        int saved = errno;
        close(fd);
        errno = saved;
        return -1;
    }
    return fd;
}

int main(int argc, char **argv)
{
    unsigned short port = 5555;
    const char *address = argc >= 3 ? argv[2] : "127.0.0.1";
    const char *db_path = argc >= 4 ? argv[3] : "runtime/accounts.db";
    if (argc > 4 || (argc >= 2 && parse_port(argv[1], &port) != 0)) {
        fprintf(stderr, "Usage: %s [port 0-65535] [IPv4 bind address] [database path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    struct sigaction sa = {0};
    sa.sa_handler = stop_server;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    int listener = create_listener(address, port);
    if (listener < 0) {
        perror("listen");
        return EXIT_FAILURE;
    }
    struct sockaddr_in bound = {0};
    socklen_t length = sizeof bound;
    if (getsockname(listener, (struct sockaddr *)&bound, &length) < 0) {
        perror("getsockname");
        close(listener);
        return EXIT_FAILURE;
    }

    umask(0077);
    if (argc < 4 && mkdir("runtime", 0700) < 0 && errno != EEXIST) {
        perror("runtime");
        close(listener);
        return EXIT_FAILURE;
    }
    ww_accounts accounts;
    if (ww_accounts_open(&accounts, db_path) != 0) {
        fprintf(stderr, "Cannot open account database\n");
        close(listener);
        return EXIT_FAILURE;
    }
    const char *log_path = getenv("WW_LOG_FILE");
    /* Alternate database paths are also used by isolated test servers. */
    if (!log_path && argc < 4) log_path = "runtime/server.log";
    if (log_path && (!strcmp(log_path, db_path) || ww_audit_open(log_path) < 0)) {
        fprintf(stderr, "Cannot open a separate server log. Check WW_LOG_FILE.\n");
        ww_accounts_close(&accounts);
        close(listener);
        return EXIT_FAILURE;
    }
    ww_audit_event((ww_actor){0}, "SERVER_START", "LISTEN");
    ww_sessions sessions;
    ww_sessions_init(&sessions);
    ww_lobby lobby;
    ww_lobby_init(&lobby);
    lobby.on_step = ww_audit_step;
    const char *fast = getenv("WW_DEMO_FAST");
    if (fast && strcmp(fast,"1")==0) {
        lobby.actions_ms=2500;
        lobby.witch_ms=2000;
        lobby.hunter_ms=2000;
        lobby.discussion_ms=2000;
        lobby.vote_ms=2000;
    }

    /* Static allocation: approximately 4 MiB, not on the call stack. */
    static client clients[WW_MAX_CLIENTS];
    struct pollfd fds[WW_MAX_CLIENTS + 1];
    for (int i = 0; i < WW_MAX_CLIENTS; ++i) {
        clients[i].fd = -1;
        clients[i].slot = (size_t)i;
        clients[i].accounts = &accounts;
        clients[i].sessions = &sessions;
        clients[i].lobby = &lobby;
    }
    printf("Listening on %s:%u\n", address, (unsigned)ntohs(bound.sin_port));
    fflush(stdout);

    int exit_status = EXIT_SUCCESS;
    while (running) {
        fds[0] = (struct pollfd){.fd = listener, .events = POLLIN};
        for (int i = 0; i < WW_MAX_CLIENTS; ++i) {
            client *c = &clients[i];
            short events = c->closing ? 0 : POLLIN;
            if (c->sent < c->end) {
                events |= POLLOUT;
            }
            fds[i + 1] = (struct pollfd){.fd = c->fd, .events = events};
        }
        if (poll(fds, WW_MAX_CLIENTS + 1, 100) < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            exit_status = EXIT_FAILURE;
            break;
        }
        ww_lobby_tick(&lobby, monotonic_ms());
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listener failed\n");
            exit_status = EXIT_FAILURE;
            break;
        }
        /* Process old slots before accept so stale revents cannot hit a new fd. */
        for (int i = 0; i < WW_MAX_CLIENTS; ++i) {
            client *c = &clients[i];
            short events = fds[i + 1].revents;
            if (c->fd < 0 || events == 0) {
                continue;
            }
            if (events & (POLLERR | POLLNVAL)) {
                disconnect(c, "POLL_ERROR");
                continue;
            }
            if (!c->closing && (events & (POLLIN | POLLHUP))) {
                read_client(c);
            }
            if (c->fd >= 0 && ((events & POLLOUT) || c->closing)) {
                write_client(c);
            }
            if (c->fd >= 0 && c->closing && c->sent == c->end) {
                disconnect(c, c->closing);
            } else if (c->fd >= 0 && c->closing && (events & POLLHUP)) {
                disconnect(c, "HANGUP"); /* Full peer hangup; no further writes possible. */
            }
        }
        if (fds[0].revents & POLLIN) {
            accept_clients(listener, clients);
        }
    }
    for (int i = 0; i < WW_MAX_CLIENTS; ++i) {
        disconnect(&clients[i], "SHUTDOWN");
    }
    close(listener);
    ww_accounts_close(&accounts);
    ww_audit_event((ww_actor){0}, "SERVER_STOP", exit_status == EXIT_SUCCESS ? "NORMAL" : "ERROR");
    ww_audit_close();
    return exit_status;
}
