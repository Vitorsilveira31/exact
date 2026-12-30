// Addresses stay in network byte order. Ports and IPv6 interface indices use host byte order.
#ifndef COMPILER_SOCKET_H
#define COMPILER_SOCKET_H
#include "file.h"

enum ip_version : uint32_t { IP_V4 = 4, IP_V6 = 6 };
struct ip_address {
    enum ip_version version;
    uint8_t bytes[16];
};
struct socket_address {
    uint8_t bytes[16];
    uint32_t scope;
    uint16_t port;
    uint16_t version;
};
static_assert(sizeof(struct ip_address) == 20);
static_assert(sizeof(struct socket_address) == 24);
LIST(socket_address_list, struct socket_address);

bool ip_address_parse(struct slice text, struct ip_address *out);
bool ip_address_is_loopback(struct ip_address ip);
struct socket_address socket_address_new(struct ip_address ip, uint16_t port);
struct ip_address socket_address_ip(struct socket_address address);
struct slice socket_address_text(struct socket_address address);
// The carriers check all the addresses. Connect to their chosen address without a second lookup.
bool socket_resolve(struct slice host, uint16_t port, struct socket_address_list *out,
                    struct file_error *error);

#ifdef _WIN32
typedef uintptr_t socket_descriptor;
#else
typedef int32_t socket_descriptor;
#endif
#define SOCKET_NONE ((socket_descriptor) - 1)

void socket_close(socket_descriptor fd);
bool socket_pair(socket_descriptor pair[2], struct file_error *error);
bool socket_nonblocking(socket_descriptor fd, bool enabled, struct file_error *error);
bool socket_local_address(socket_descriptor fd, struct socket_address *out, struct file_error *error);
bool tcp_listen(struct socket_address address, socket_descriptor *out, struct file_error *error);
bool tcp_accept(socket_descriptor listener, socket_descriptor *out, struct socket_address *peer,
                struct file_error *error);
bool tcp_connect(struct socket_address address, socket_descriptor *out, struct file_error *error);
#ifndef _WIN32
bool socket_clone(socket_descriptor fd, socket_descriptor *out, struct file_error *error);
bool tcp_connect_until(struct socket_address address, socket_descriptor stop, int timeout_ms,
                       socket_descriptor *out, struct file_error *error);
#endif

// A pending cancellation takes precedence over a ready socket. Negative timeouts wait indefinitely.
enum socket_ready : uint8_t { SOCKET_READY, SOCKET_STOPPED, SOCKET_TIMED_OUT };
bool socket_wait(socket_descriptor fd, bool writing, socket_descriptor stop, int timeout_ms,
                 enum socket_ready *out, struct file_error *error);
// A negative interval clears the timeout. Zero is invalid.
bool socket_timeout(socket_descriptor fd, bool writing, int64_t nanoseconds, struct file_error *error);
bool socket_read(socket_descriptor fd, void *buffer, size_t size, size_t *count, struct file_error *error);
bool socket_write_all(socket_descriptor fd, struct slice bytes, struct file_error *error);
bool socket_shutdown(socket_descriptor fd, bool both, struct file_error *error);
#endif
