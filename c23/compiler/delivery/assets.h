// delivery/src/assets.rs
#ifndef EXACT_DELIVERY_ASSETS_H
#define EXACT_DELIVERY_ASSETS_H
#include "delivery.h"
#define DELIVERY_PIN TEXT("pin")

struct delivery_transfer {
    int lease, parent, dir;
    struct slice name;
};
struct delivery_generation {
    struct delivery_blob_map assets;
    struct slice root;
    int pin;
    bool installed;
};
struct delivery_asset {
    struct u8_list bytes;
    uint64_t position;
};

bool delivery_release_dir(struct slice root, struct delivery_digest digest, int *out, struct slice *error);
bool delivery_open_blob(struct slice root, struct delivery_digest digest, int *out, struct slice *error);
bool delivery_transfer_new(struct slice root, struct delivery_transfer *out, struct slice *error);
void delivery_transfer_drop(struct delivery_transfer *transfer);
bool delivery_prepare_release(struct slice root, const struct delivery_manifest *manifest,
                              struct u8_list signed_manifest, struct u8_list envelope,
                              struct delivery_transfer *out, struct slice *error);
bool delivery_write_new(int dir, struct slice name, struct u8_list bytes, struct slice *error);
bool delivery_prepare_blob(struct slice root, struct delivery_blob blob, struct u8_list input,
                           struct delivery_transfer *out, struct slice *error);
bool delivery_prepare_blob_fd(struct slice root, struct delivery_blob blob, int fd,
                              struct delivery_transfer *out, struct slice *error);
bool delivery_publish_blob(struct slice root, struct delivery_blob blob, const struct delivery_transfer *temp,
                           struct slice *error);
bool delivery_read_receipt(int dir, struct slice name, struct delivery_blob blob, struct u8_list *out,
                           struct slice *error);
bool delivery_pin(int dir, int *out, struct slice *error);
bool delivery_recorded_length(int dir, struct slice name, struct u64_option *out, struct slice *error);
struct delivery_generation delivery_generation_embedded(struct delivery_blob_map assets,
                                                        struct slice directory);
struct delivery_generation delivery_generation_installed(struct slice root, struct delivery_blob_map assets,
                                                         int pin);
void delivery_generation_drop(struct delivery_generation *generation);
bool delivery_live_contract(const struct delivery_generation *generation, struct u8_list *out,
                            struct slice *error);
bool delivery_asset_bytes(const struct delivery_generation *generation, struct slice name,
                          struct u8_list *out, struct slice *error);
bool delivery_open_asset(const struct delivery_generation *generation, struct slice name,
                         struct delivery_asset *out, struct slice *error);
size_t delivery_asset_read(struct delivery_asset *asset, uint8_t *buffer, size_t length);
bool delivery_asset_seek(struct delivery_asset *asset, int whence, int64_t offset);
#endif
