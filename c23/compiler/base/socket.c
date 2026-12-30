// std::net and the wake pair in modules/packages/local-server/src/wake.rs.
#ifndef __wasm__
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include "windows-text.h"
#else
#ifdef __linux__
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif
#include <limits.h>
#include "socket.h"

static bool invalid(struct slice message, struct file_error *error) {
    if (error)
        *error = file_error_of(FILE_INVALID_INPUT, message);
    return false;
}

#ifdef _WIN32
// Each live socket owns one Winsock reference, including each accepted connection.
static bool startup(struct file_error *error) {
    WSADATA data;
    int code = WSAStartup(MAKEWORD(2, 2), &data);
    return !code || windows_fail(code, error);
}
static bool failed(struct file_error *error) {
    int code = WSAGetLastError();
    windows_fail(code, error);
    if (error) {
        if (code == WSAEWOULDBLOCK)
            error->kind = FILE_WOULD_BLOCK;
        if (code == WSAEINTR)
            error->kind = FILE_INTERRUPTED;
    }
    return false;
}
void socket_close(socket_descriptor fd) {
    if (fd != SOCKET_NONE) {
        closesocket(fd);
        WSACleanup();
    }
}
#else
static bool failed(struct file_error *error) {
    if (error)
        *error = file_error_last();
    return false;
}
void socket_close(socket_descriptor fd) {
    if (fd != SOCKET_NONE)
        close(fd);
}
#endif

bool ip_address_parse(struct slice text, struct ip_address *out) {
    char name[INET6_ADDRSTRLEN] = {};
    if (!text.length || text.length >= sizeof name || memchr(text.at, 0, text.length))
        return false;
    memcpy(name, text.at, text.length);
    struct ip_address ip = {};
    if (inet_pton(AF_INET, name, ip.bytes) == 1)
        ip.version = IP_V4;
    else if (inet_pton(AF_INET6, name, ip.bytes) == 1)
        ip.version = IP_V6;
    else
        return false;
    *out = ip;
    return true;
}

bool ip_address_is_loopback(struct ip_address ip) {
    static const uint8_t v6[16] = {[15] = 1};
    return ip.version == IP_V4 ? ip.bytes[0] == 127 : ip.version == IP_V6 && !memcmp(ip.bytes, v6, sizeof v6);
}

struct socket_address socket_address_new(struct ip_address ip, uint16_t port) {
    struct socket_address result = {.version = ip.version, .port = port};
    memcpy(result.bytes, ip.bytes, ip.version == IP_V4 ? 4 : 16);
    return result;
}

struct ip_address socket_address_ip(struct socket_address address) {
    struct ip_address result = {.version = address.version};
    memcpy(result.bytes, address.bytes, sizeof result.bytes);
    return result;
}

struct slice socket_address_text(struct socket_address address) {
    char text[INET6_ADDRSTRLEN];
    if (!inet_ntop(address.version == IP_V4 ? AF_INET : AF_INET6, address.bytes, text, sizeof text))
        UNREACHABLE("invalid IP address");
    struct slice ip = slice_of(text);
    if (address.version == IP_V4)
        return format("{}:{}", ip, address.port);
    if (address.scope)
        return format("[{}%{}]:{}", ip, address.scope, address.port);
    return format("[{}]:{}", ip, address.port);
}

static bool unpack(const struct sockaddr *addr, struct socket_address *out, struct file_error *error) {
    if (addr->sa_family == AF_INET) {
        const struct sockaddr_in *v4 = (const struct sockaddr_in *)addr;
        *out = (struct socket_address){.version = IP_V4, .port = ntohs(v4->sin_port)};
        memcpy(out->bytes, &v4->sin_addr, 4);
    } else if (addr->sa_family == AF_INET6) {
        const struct sockaddr_in6 *v6 = (const struct sockaddr_in6 *)addr;
        *out = (struct socket_address){
            .version = IP_V6, .port = ntohs(v6->sin6_port), .scope = v6->sin6_scope_id};
        memcpy(out->bytes, &v6->sin6_addr, 16);
    } else
        return invalid(TEXT("invalid socket address"), error);
    return true;
}

bool socket_resolve(struct slice host, uint16_t port, struct socket_address_list *out,
                    struct file_error *error) {
    while (host.length && host.at[0] == '[')
        host = slice_from(host, 1);
    while (host.length && host.at[host.length - 1] == ']')
        host.length--;
    if (!host.length || memchr(host.at, 0, host.length))
        return invalid(TEXT("invalid host name"), error);
    struct socket_address_list found = {};
    struct ip_address ip;
    if (ip_address_parse(host, &ip)) {
        PUSH(&found, socket_address_new(ip, port));
        *out = found;
        return true;
    }
#ifdef _WIN32
    wchar_t *name;
    TRY(windows_wide(host, &name, error));
    TRY(startup(error));
    ADDRINFOW hints = {.ai_socktype = SOCK_STREAM}, *addresses;
    int code = GetAddrInfoW(name, nullptr, &hints, &addresses);
    if (code) {
        WSACleanup();
        return windows_fail(code, error);
    }
#else
    char *name = allocate((size_t)host.length + 1);
    memcpy(name, host.at, host.length);
    struct addrinfo hints = {.ai_socktype = SOCK_STREAM}, *addresses;
    int code = getaddrinfo(name, nullptr, &hints, &addresses);
    if (code == EAI_SYSTEM)
        return failed(error);
    if (code) {
        if (error)
            *error = file_error_other(
                format("failed to lookup address information: {}", slice_of(gai_strerror(code))));
        return false;
    }
#endif
    for (typeof(addresses) p = addresses; p; p = p->ai_next) {
        struct socket_address address;
        if (unpack(p->ai_addr, &address, nullptr)) {
            address.port = port;
            PUSH(&found, address);
        }
    }
#ifdef _WIN32
    FreeAddrInfoW(addresses);
    WSACleanup();
#else
    freeaddrinfo(addresses);
#endif
    *out = found;
    return true;
}

static bool option(socket_descriptor fd, int level, int key, const void *value, socklen_t size,
                   struct file_error *error) {
    return setsockopt(fd, level, key, value, size) == 0 || failed(error);
}

static bool prepare(socket_descriptor fd, struct file_error *error) {
#ifdef _WIN32
    return SetHandleInformation((HANDLE)fd, HANDLE_FLAG_INHERIT, 0) || windows_fail(GetLastError(), error);
#else
#ifndef SOCK_CLOEXEC
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) == -1)
        return failed(error);
#endif
#ifdef SO_NOSIGPIPE
    int on = 1;
    return option(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on, error);
#else
    (void)fd;
    (void)error;
    return true;
#endif
#endif
}

static bool tcp_open(struct socket_address address, socket_descriptor *out, struct file_error *error) {
    if (address.version != IP_V4 && address.version != IP_V6)
        return invalid(TEXT("invalid socket address"), error);
    int domain = address.version == IP_V4 ? AF_INET : AF_INET6;
#ifdef _WIN32
    TRY(startup(error));
    socket_descriptor fd = WSASocketW(domain, SOCK_STREAM, IPPROTO_TCP, nullptr, 0,
                                      WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
#elif defined SOCK_CLOEXEC
    socket_descriptor fd = socket(domain, SOCK_STREAM | SOCK_CLOEXEC, 0);
#else
    socket_descriptor fd = socket(domain, SOCK_STREAM, 0);
#endif
    if (fd == SOCKET_NONE) {
        failed(error);
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }
    if (!prepare(fd, error)) {
        socket_close(fd);
        return false;
    }
    *out = fd;
    return true;
}

static socklen_t pack(struct socket_address address, struct sockaddr_storage *storage) {
    if (address.version == IP_V4) {
        struct sockaddr_in *v4 = (struct sockaddr_in *)storage;
        v4->sin_family = AF_INET;
        v4->sin_port = htons(address.port);
        memcpy(&v4->sin_addr, address.bytes, 4);
        return sizeof *v4;
    }
    struct sockaddr_in6 *v6 = (struct sockaddr_in6 *)storage;
    v6->sin6_family = AF_INET6;
    v6->sin6_port = htons(address.port);
    v6->sin6_scope_id = address.scope;
    memcpy(&v6->sin6_addr, address.bytes, 16);
    return sizeof *v6;
}

bool socket_local_address(socket_descriptor fd, struct socket_address *out, struct file_error *error) {
    struct sockaddr_storage addr;
    socklen_t size = sizeof addr;
    if (getsockname(fd, (struct sockaddr *)&addr, &size))
        return failed(error);
    return unpack((struct sockaddr *)&addr, out, error);
}

bool tcp_listen(struct socket_address address, socket_descriptor *out, struct file_error *error) {
    socket_descriptor fd;
    TRY(tcp_open(address, &fd, error));
#ifndef _WIN32
    int on = 1;
    if (!option(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on, error)) {
        socket_close(fd);
        return false;
    }
#endif
    struct sockaddr_storage addr = {};
    socklen_t size = pack(address, &addr);
    if (bind(fd, (struct sockaddr *)&addr, size) || listen(fd, 128)) {
        failed(error);
        socket_close(fd);
        return false;
    }
    *out = fd;
    return true;
}

bool tcp_accept(socket_descriptor listener, socket_descriptor *out, struct socket_address *peer,
                struct file_error *error) {
    struct sockaddr_storage addr;
    socklen_t size = sizeof addr;
#ifdef _WIN32
    TRY(startup(error));
#endif
#if defined __linux__ && defined SOCK_CLOEXEC
    socket_descriptor fd = accept4(listener, (struct sockaddr *)&addr, &size, SOCK_CLOEXEC);
#else
    socket_descriptor fd = accept(listener, (struct sockaddr *)&addr, &size);
#endif
    if (fd == SOCKET_NONE) {
        failed(error);
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }
    if (!prepare(fd, error) || (peer && !unpack((struct sockaddr *)&addr, peer, error))) {
        socket_close(fd);
        return false;
    }
    *out = fd;
    return true;
}

bool tcp_connect(struct socket_address address, socket_descriptor *out, struct file_error *error) {
    socket_descriptor fd;
    TRY(tcp_open(address, &fd, error));
    struct sockaddr_storage addr = {};
    socklen_t size = pack(address, &addr);
    if (connect(fd, (struct sockaddr *)&addr, size)) {
        failed(error);
        socket_close(fd);
        return false;
    }
    *out = fd;
    return true;
}

bool socket_nonblocking(socket_descriptor fd, bool enabled, struct file_error *error) {
#ifdef _WIN32
    unsigned long mode = enabled;
    return !ioctlsocket(fd, FIONBIO, &mode) || failed(error);
#else
    int flags = fcntl(fd, F_GETFL);
    return (flags >= 0 && fcntl(fd, F_SETFL, enabled ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0)
           || failed(error);
#endif
}

bool socket_wait(socket_descriptor fd, bool writing, socket_descriptor stop, int timeout_ms,
                 enum socket_ready *out, struct file_error *error) {
#ifdef _WIN32
    WSAPOLLFD fds[2] = {{fd, writing ? POLLWRNORM : POLLRDNORM, 0}, {stop, POLLRDNORM, 0}};
    int n = WSAPoll(fds, stop == SOCKET_NONE ? 1 : 2, timeout_ms);
#else
    struct pollfd fds[2] = {{fd, writing ? POLLOUT : POLLIN, 0}, {stop, POLLIN, 0}};
    int n = poll(fds, 2, timeout_ms);
#endif
    if (n < 0)
        return failed(error);
    *out = !n ? SOCKET_TIMED_OUT : fds[1].revents ? SOCKET_STOPPED : SOCKET_READY;
    return true;
}

#ifndef _WIN32
bool socket_clone(socket_descriptor fd, socket_descriptor *out, struct file_error *error) {
    int copy = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    if (copy < 0)
        return failed(error);
    *out = copy;
    return true;
}

// A writable socket can signal either completion or an error. SO_ERROR tells which.
static bool connected(int fd, struct socket_address address, int stop, int timeout_ms,
                      struct file_error *error) {
    struct sockaddr_storage addr = {};
    socklen_t size = pack(address, &addr);
    TRY(socket_nonblocking(fd, true, error));
    if (connect(fd, (struct sockaddr *)&addr, size)) {
        if (errno != EINPROGRESS)
            return failed(error);
        enum socket_ready ready;
        TRY(socket_wait(fd, true, stop, timeout_ms, &ready, error));
        if (ready != SOCKET_READY) {
            if (error)
                *error = file_error_of(ready == SOCKET_STOPPED ? FILE_INTERRUPTED : FILE_OTHER,
                                       ready == SOCKET_STOPPED ? TEXT("connection interrupted")
                                                               : TEXT("connection timed out"));
            return false;
        }
        int code;
        size = sizeof code;
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &code, &size))
            return failed(error);
        if (code) {
            errno = code;
            return failed(error);
        }
    }
    return socket_nonblocking(fd, false, error);
}

bool tcp_connect_until(struct socket_address address, socket_descriptor stop, int timeout_ms,
                       socket_descriptor *out, struct file_error *error) {
    int fd;
    TRY(tcp_open(address, &fd, error));
    if (!connected(fd, address, stop, timeout_ms, error)) {
        socket_close(fd);
        return false;
    }
    *out = fd;
    return true;
}
#endif

bool socket_pair(socket_descriptor pair[2], struct file_error *error) {
#ifdef _WIN32
    struct ip_address loopback = {IP_V4, {127, 0, 0, 1}};
    socket_descriptor listener, tx = SOCKET_NONE;
    TRY(tcp_listen(socket_address_new(loopback, 0), &listener, error));
    struct socket_address bound, ours, peer;
    bool ok = socket_local_address(listener, &bound, error) && tcp_connect(bound, &tx, error)
              && socket_local_address(tx, &ours, error);
    while (ok) {
        socket_descriptor rx;
        ok = tcp_accept(listener, &rx, &peer, error);
        if (!ok)
            break;
        if (!memcmp(&peer, &ours, sizeof peer)) {
            int on = 1;
            ok = option(tx, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on, error);
            if (ok) {
                socket_close(listener);
                pair[0] = tx;
                pair[1] = rx;
                return true;
            }
        }
        socket_close(rx);
    }
    socket_close(tx);
    socket_close(listener);
    return false;
#else
    int kind = SOCK_STREAM;
#ifdef SOCK_CLOEXEC
    kind |= SOCK_CLOEXEC;
#endif
    int ends[2];
    if (socketpair(AF_UNIX, kind, 0, ends))
        return failed(error);
    if (!prepare(ends[0], error) || !prepare(ends[1], error)) {
        socket_close(ends[0]);
        socket_close(ends[1]);
        return false;
    }
    pair[0] = ends[0];
    pair[1] = ends[1];
    return true;
#endif
}

bool socket_timeout(socket_descriptor fd, bool writing, int64_t nanoseconds, struct file_error *error) {
    if (!nanoseconds)
        return invalid(TEXT("cannot set a 0 duration timeout"), error);
#ifdef _WIN32
    int64_t ms = nanoseconds < 0 ? 0 : nanoseconds / 1000000;
    DWORD duration = nanoseconds < 0 ? 0 : !ms ? 1 : ms > UINT32_MAX ? UINT32_MAX : (DWORD)ms;
#else
    struct timeval duration = {};
    if (nanoseconds > 0) {
        duration.tv_sec = nanoseconds / 1000000000;
        duration.tv_usec = nanoseconds % 1000000000 / 1000;
        if (!duration.tv_sec && !duration.tv_usec)
            duration.tv_usec = 1;
    }
#endif
    return option(fd, SOL_SOCKET, writing ? SO_SNDTIMEO : SO_RCVTIMEO, &duration, sizeof duration, error);
}

bool socket_read(socket_descriptor fd, void *buffer, size_t size, size_t *count, struct file_error *error) {
    int n = (int)recv(fd, buffer, size > INT_MAX ? INT_MAX : (int)size, 0);
    if (n < 0)
        return failed(error);
    *count = (size_t)n;
    return true;
}

bool socket_write_all(socket_descriptor fd, struct slice bytes, struct file_error *error) {
    int flags = 0;
#ifdef MSG_NOSIGNAL
    flags = MSG_NOSIGNAL;
#endif
    while (bytes.length) {
        int count = bytes.length > INT_MAX ? INT_MAX : (int)bytes.length;
        int n = (int)send(fd, bytes.at, count, flags);
        if (n < 0) {
#ifdef _WIN32
            if (WSAGetLastError() == WSAEINTR)
#else
            if (errno == EINTR)
#endif
                continue;
            return failed(error);
        }
        if (!n) {
            if (error)
                *error = file_error_of(FILE_BROKEN_PIPE, TEXT("failed to write whole buffer"));
            return false;
        }
        bytes = slice_from(bytes, (uint32_t)n);
    }
    return true;
}

bool socket_shutdown(socket_descriptor fd, bool both, struct file_error *error) {
#ifdef _WIN32
    int how = both ? SD_BOTH : SD_SEND;
#else
    int how = both ? SHUT_RDWR : SHUT_WR;
#endif
    return !shutdown(fd, how) || failed(error);
}
#endif
