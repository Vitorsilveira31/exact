#ifndef EXACT_ANDROID_HYBRID_APP_TRANSPORT_H
#define EXACT_ANDROID_HYBRID_APP_TRANSPORT_H
#include "hybrid-callback.h"
#include "../base/socket.h"
#include "../base/thread.h"

struct hybrid_http_client {
    struct hybrid_callback *step, *wake;
    struct mutex *lock;
    struct u64_set issued;
    struct u64_u64_map hops;
    uint64_t ticket, next;
};

// The carrier checks its grants against the resolved addresses and chooses one for each hop.
// A response stays open until the carrier finishes reading it or the owner retires the ticket.
struct hybrid_http_transport {
    struct hybrid_http_client *client;
    bool (*resolve)(struct slice host, struct socket_address_list *out, struct file_error *error);
    bool (*open)(struct hybrid_http_client *, const struct api_work_unit *, struct ip_address address,
                 uint64_t length, uint64_t *hop, struct slice *error);
    bool (*write)(struct hybrid_http_client *, uint64_t hop, struct u8_list part);
    bool (*head)(struct hybrid_http_client *, uint64_t hop, uint16_t *status,
                 struct slice_slice_pair_list *headers, struct slice *error);
    bool (*read)(struct hybrid_http_client *, uint64_t hop, struct u8_list *bytes);
    void (*close)(struct hybrid_http_client *, uint64_t hop);
#if EXACT_APP_UPLOAD
    bool (*file)(struct hybrid_http_client *, struct slice path, struct u8_list *file);
#endif
#if EXACT_APP_DOWNLOAD
    bool (*folder)(struct hybrid_http_client *, struct u8_list *path);
#endif
};
struct hybrid_http_transport hybrid_transport(struct hybrid_http_client *client);
void hybrid_http_retire(struct hybrid_http_client *client, uint64_t ticket);
void hybrid_http_wake(struct hybrid_http_client *client);
#endif
