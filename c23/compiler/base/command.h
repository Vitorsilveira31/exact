// What the `exact` command takes from other libraries, besides what the compiler does (outside.h).
#ifndef COMPILER_COMMAND_H
#define COMPILER_COMMAND_H
#include "file.h"
#include "outside.h"

// ---- digests and base64 ----------------------------------------------------------------------------

// Each writes its whole digest: 20, 48 and 64 bytes.
void sha1(struct slice bytes, uint8_t out[20]);
void sha384(struct slice bytes, uint8_t out[48]);
void sha512(struct slice bytes, uint8_t out[64]);
// SHA-512 of several parts in a row.
void sha512_parts(const struct slice *parts, uint32_t count, uint8_t out[64]);

enum base64_form : uint8_t {
    BASE64_STANDARD,        // RFC 4648 §4, with padding
    BASE64_STANDARD_BARE,   // without padding
    BASE64_WEB,             // §5, `-` and `_`, with padding
    BASE64_WEB_BARE,        // without padding
};
struct slice base64_text(struct slice bytes, enum base64_form form);
// Refuses what the base64 crate's engines refuse: another symbol, wrong or missing padding, bits after the last byte.
bool base64_bytes(struct slice text, enum base64_form form, struct u8_list *out, struct slice *error);

// ---- signatures and random bytes ---------------------------------------------------------------------

// Ed25519 (RFC 8032) as ring 0.17 checks and makes it.
struct ed25519_key {
    uint8_t seed[32], public_key[32];
};
bool ed25519_verify(const uint8_t public_key[32], struct slice message, const uint8_t signature[64]);
void ed25519_sign(const struct ed25519_key *key, struct slice message, uint8_t out[64]);
bool ed25519_key_from_seed(const uint8_t seed[32], struct ed25519_key *out);
// `Ed25519KeyPair::from_pkcs8_maybe_unchecked`: PKCS #8 versions 1 and 2.
bool ed25519_key_from_pkcs8(struct slice document, struct ed25519_key *out);
// `Ed25519KeyPair::generate_pkcs8`: a new key as a version 2 document.
bool ed25519_generate_pkcs8(struct u8_list *out, struct file_error *error);
bool random_fill(void *at, size_t count, struct file_error *error); // from the system's secure source

// ---- compression -------------------------------------------------------------------------------------------

uint32_t crc32(uint32_t before, struct slice bytes); // IEEE 802.3; `before` is 0 for a new one
// The same bytes as miniz_oxide 0.9 gives at this level, 0 to 10.
struct u8_list deflate_raw(struct slice bytes, uint8_t level);  // `deflate::compress_to_vec`
struct u8_list deflate_zlib(struct slice bytes, uint8_t level); // `deflate::compress_to_vec_zlib`
// A gzip file of one member without a name, time 0, system 255: `GzBuilder::new().mtime(0).operating_system(255)`.
struct u8_list deflate_gzip(struct slice bytes, uint8_t level);
// At most `limit` bytes of what a DEFLATE stream holds: `DeflateDecoder::new(bytes).take(limit).read_to_end()`.
bool inflate_raw(struct slice bytes, uint64_t limit, struct u8_list *out, struct file_error *error);
// Likewise of a gzip file with one or more members: `MultiGzDecoder`.
bool inflate_gzip(struct slice bytes, uint64_t limit, struct u8_list *out, struct file_error *error);

// ---- tar archives (the tar crate, 0.4) ------------------------------------------------------------------------

// Appends a regular file as `Builder::append_data` with a ustar header: owner 0:0, time 0, mode 755 or 644.
bool tar_append(struct builder *archive, struct slice name, struct slice bytes, bool executable, struct file_error *error);
void tar_finish(struct builder *archive); // the two empty blocks of `into_inner`
struct tar_entry {
    struct slice path; // `path_bytes()`
    char type;         // the header's type flag
    uint64_t size;
    struct slice mode; // the header's field; `tar_mode` reads it
    struct slice bytes;
};
struct tar_reader {
    struct slice rest;
    uint64_t position;
    uint64_t next; // where the next header starts, as `Archive` keeps it; zero at the start
};
// The next entry of an archive in memory, as `Archive::entries` gives it. False with an error; the end is `*end`.
bool tar_next(struct tar_reader *archive, struct tar_entry *out, bool *end, struct file_error *error);
bool tar_mode(const struct tar_entry *entry, uint32_t *out, struct file_error *error); // `header().mode()`

// ---- temporary files (the tempfile crate, 3) ---------------------------------------------------------------------

struct temporary_options {
    struct slice directory;      // "" for the system's own
    struct slice prefix, suffix; // ".tmp" and "" unless given
    bool shared;                 // a directory for others too: without it, for its owner alone
};
// Makes a directory or a file with a new name, prefix + six random letters or digits + suffix.
bool temporary_directory_new(struct temporary_options options, struct slice *path, struct file_error *error);
bool temporary_file_new(struct temporary_options options, struct slice *path, int32_t *file, struct file_error *error);
// `NamedTempFile::persist`: gives the file its final name, in place of one that is there.
bool temporary_persist(struct slice path, struct slice to, struct file_error *error);
bool temporary_persist_new(struct slice path, struct slice to, struct file_error *error); // `persist_noclobber`

// ---- requests ------------------------------------------------------------------------------------------------------

enum request_failure : uint8_t { // what `ureq::Error` tells apart
    REQUEST_BAD_ADDRESS,         // `BadUri`
    REQUEST_HOST_NOT_FOUND,
    REQUEST_CONNECTION_FAILED,   // refused, unreachable, no address
    REQUEST_TIMEOUT,
    REQUEST_TLS,                 // a certificate that nobody here trusts, or another failure of the handshake
    REQUEST_PROTOCOL,            // what came is not HTTP
    REQUEST_INTERRUPTED,         // the connection ended early
    REQUEST_OTHER,
};
struct request_error {
    enum request_failure failure;
    struct slice text; // the system's or the library's words
};
struct request {
    struct slice method; // "" for GET
    struct slice address;
    struct slice_slice_pair_list headers;
    struct u8_list body;
    bool has_body;
    int64_t limit_all, limit_connect, limit_reply; // nanoseconds; 0 for none
    uint64_t limit_body;                           // at most this many bytes are read; UINT64_MAX for all
    struct slice authorities; // PEM certificates in place of the system's; "" for the system's
};
struct reply {
    uint16_t status;
    struct slice_slice_pair_list headers; // in their order, names in lower case, repeated ones repeated
    struct u8_list body;
    bool body_failed; // the body ended with `body_error` after what `body` holds
    struct request_error body_error;
};
// Follows no redirect, uses no proxy, keeps no cookie. A status is no error.
bool request_run(const struct request *request, struct reply *out, struct request_error *error);

// ---- XML (the roxmltree crate, 0.21) ----------------------------------------------------------------------------------

enum xml_kind : uint8_t { XML_ROOT, XML_ELEMENT, XML_TEXT, XML_COMMENT, XML_INSTRUCTION };
struct xml_name {
    struct slice_option space; // the namespace's address
    struct slice name;
};
struct xml_attribute {
    struct xml_name name;
    struct slice value; // normalized
};
struct xml_attribute_list {
    struct xml_attribute *at;
    uint32_t count, room;
};
struct xml_node;
struct xml_node_list {
    struct xml_node *at;
    uint32_t count, room;
};
struct xml_node {
    enum xml_kind kind;
    struct xml_name name;
    struct xml_attribute_list attributes;
    struct slice text; // of a text or a comment
    struct slice source; // the text of the document that the node covers: `range()`
    struct xml_node_list children;
    const struct xml_node *parent;
};
struct xml_options {
    bool allow_dtd;
    uint32_t nodes_limit; // UINT32_MAX for none
};
// The document's root, whose children are its element, comments and instructions. False with the text of the
// crate's error.
bool xml_parse(struct slice text, struct xml_options options, struct xml_node **out, struct slice *error);
// The value of an attribute; `space` is "" for one without a namespace.
struct slice_option xml_attribute(const struct xml_node *node, struct slice space, struct slice name);

// ---- pixels of PNG files (the png crate, 0.18) ----------------------------------------------------------------------

enum png_colors : uint8_t { PNG_GRAY = 0, PNG_RGB = 2, PNG_PALETTE = 3, PNG_GRAY_ALPHA = 4, PNG_RGBA = 6 };
struct png_picture {
    uint32_t width, height;
    enum png_colors colors; // of `pixels`
    uint8_t bit_depth;      // of `pixels`: 8, or 16 for PNG_WITH_ALPHA on a 16-bit file
    struct u8_list pixels;
    bool srgb, gamma, chromaticities, profile, exif; // which chunks about colour and origin the file has
};
enum png_change : uint8_t { PNG_TO_COLOR8, PNG_WITH_ALPHA }; // `normalize_to_color8()`, `ALPHA`
// The first picture of a file, decoded after `limit` bytes of memory at most (0 for the crate's own limit).
bool png_read(struct slice bytes, enum png_change change, uint64_t limit, struct png_picture *out, struct slice *error);
enum png_compression : uint8_t { PNG_FAST, PNG_BALANCED, PNG_HIGH, PNG_STORED }; // `Compression`
enum png_filter : uint8_t { PNG_NO_FILTER, PNG_SUB, PNG_UP, PNG_AVERAGE, PNG_PAETH, PNG_ADAPTIVE };
// The same file as `png::Encoder` writes with these settings.
struct u8_list png_write(const struct png_picture *picture, enum png_compression compression, enum png_filter filter);

// ---- brotli ------------------------------------------------------------------------------------------------------------------

// A brotli stream as the original library writes it. `size_hint` 0 when it is not known.
bool brotli_write(struct slice bytes, uint32_t quality, uint32_t window, bool font, uint32_t size_hint, struct u8_list *out);
#endif
