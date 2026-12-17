#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <netdb.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int connect_to(const char *host, const char *port)
{
    struct addrinfo hints = {0}, *result = NULL;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    int status = getaddrinfo(host, port, &hints, &result);
    if (status != 0) {
        fprintf(stderr, "%s\n", gai_strerror(status));
        return -1;
    }
    int fd = -1;
    for (struct addrinfo *p = result; p; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd != -1) {
            if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
                break;
            }
            close(fd);
            fd = -1;
        }
    }
    freeaddrinfo(result);
    return fd;
}

static int write_all(int fd, const char *data, size_t n)
{
    while (n > 0) {
        ssize_t count = write(fd, data, n);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return -1;
        }
        data += count;
        n -= (size_t)count;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 3) {
        fprintf(stderr, "Usage: %s [host] [port]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *host = argc >= 2 ? argv[1] : "127.0.0.1";
    const char *port = argc >= 3 ? argv[2] : "5555";
    signal(SIGPIPE, SIG_IGN);
    int fd = connect_to(host, port);
    if (fd < 0) {
        fprintf(stderr, "Cannot connect to %s:%s\n", host, port);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Connected. Commands: PING, ECHO text, HELP, QUIT\n");
    struct pollfd fds[2] = {
        {.fd = fd, .events = POLLIN},
        {.fd = STDIN_FILENO, .events = POLLIN}
    };
    char buffer[4096];
    int rc = EXIT_SUCCESS;
    for (;;) {
        if (poll(fds, 2, -1) < 0) {
            if (errno == EINTR) continue;
            rc = EXIT_FAILURE;
            break;
        }
        if (fds[0].revents & (POLLERR | POLLNVAL)) {
            rc = EXIT_FAILURE;
            break;
        }
        if (fds[0].revents & (POLLIN | POLLHUP)) {
            ssize_t n = read(fd, buffer, sizeof buffer);
            if (n == 0) break;
            if (n < 0) {
                if (errno == EINTR) continue;
                rc = EXIT_FAILURE;
                break;
            }
            if (write_all(STDOUT_FILENO, buffer, (size_t)n) < 0) {
                rc = EXIT_FAILURE;
                break;
            }
        }
        if (fds[1].fd >= 0 && (fds[1].revents & (POLLIN | POLLHUP))) {
            ssize_t n = read(STDIN_FILENO, buffer, sizeof buffer);
            if (n == 0) {
                (void)shutdown(fd, SHUT_WR);
                fds[1].fd = -1;
            } else if (n < 0) {
                if (errno == EINTR) continue;
                rc = EXIT_FAILURE;
                break;
            } else if (write_all(fd, buffer, (size_t)n) < 0) {
                rc = EXIT_FAILURE;
                break;
            }
        }
        if (fds[1].revents & (POLLERR | POLLNVAL)) {
            rc = EXIT_FAILURE;
            break;
        }
    }
    close(fd);
    return rc;
}
