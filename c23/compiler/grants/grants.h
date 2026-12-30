// The authority model: carried, not inferred.
#ifndef COMPILER_GRANTS_H
#define COMPILER_GRANTS_H
#include "../forma/forma.h"

// The bytes of the app file `path` from `start` up to `end`, or up to the end of the file.
struct app_file_part {
    struct slice path;
    uint64_t start;
    // Exclusive.
    struct u64_option end;
};

// An origin, for the two network capabilities.
//
// Compared by exact tuple equality. Two patterns are their own grant kinds, so an exact grant
// never matches as a pattern: either network family may name every host under one domain, such as
// `https://*.host.example` or `wss://*.host.example`, or every origin of one scheme, such as
// `https:` (a CSP scheme source; `FetchScheme`, `WebSocketScheme`).
struct grants_origin {
    struct slice scheme;
    struct slice host;
    uint16_t port;
};

// A filesystem subtree, for `fs.read` and `fs.write`.
//
// Paths are compared by **whole components**. A prefix grant on `/sandbox/root` must not admit
// `/sandbox/root2`, which a naive string `starts_with` would — that is the standard way a
// per-prefix grant turns into a wider one than anybody wrote down.
//
// Paths reaching here are expected to be already resolved through the virtual filesystem
// namespace (Ibex's design record 0059.000 §3.11), so `..` has no meaning at this layer and is
// rejected rather than interpreted.
struct path_prefix {
    struct slice_list value;
};

// HTTP methods supported as an optional `net.fetch` request conjunct (`Ibex design record 0013`
// §3.1).
enum http_method : uint8_t {
    HTTP_METHOD_GET,
    HTTP_METHOD_HEAD,
    HTTP_METHOD_POST,
    HTTP_METHOD_PUT,
    HTTP_METHOD_PATCH,
    HTTP_METHOD_DELETE,
    HTTP_METHOD_OPTIONS,
};

enum fetch_target_kind : uint8_t {
    FETCH_TARGET_ORIGIN,
    FETCH_TARGET_SUBDOMAINS,
    FETCH_TARGET_SCHEME,
    FETCH_TARGET_LOCAL_NETWORK,
};
// Target predicate for a `net.fetch` grant (`Ibex design record 0013` §3.1).
struct fetch_target {
    enum fetch_target_kind kind;
    union {
        struct grants_origin origin;
        struct grants_origin subdomains;
        struct slice scheme;
        struct {
            bool loopback;
        } local_network;
    };
};

enum grants_operation_kind : uint8_t {
    GRANTS_OPERATION_FETCH,
    GRANTS_OPERATION_FETCH_METHOD,
    GRANTS_OPERATION_WEB_SOCKET,
    GRANTS_OPERATION_FS_READ,
    GRANTS_OPERATION_FS_WRITE,
    GRANTS_OPERATION_ENV_READ,
    GRANTS_OPERATION_SQLITE_OPEN,
    GRANTS_OPERATION_SECRET_KEEP,
    GRANTS_OPERATION_STORAGE_KV,
    GRANTS_OPERATION_NATIVE_MODULE,
};
// One operation the boundary is asked to admit.
//
// Every variant carries the parameter its grant is scoped by. There is no unparameterized
// variant, and adding one would be the moment per-origin and per-prefix stopped meaning anything.
struct grants_operation {
    enum grants_operation_kind kind;
    union {
        // `fetch` to an origin (method-agnostic legacy path). Capability `net.fetch`.
        struct {
            struct grants_origin origin;
        } fetch;
        // `fetch` to an origin with an explicit HTTP method (`Ibex design record 0013`
        // §3.1).
        struct {
            struct grants_origin origin;
            enum http_method method;
        } fetch_method;
        // A WebSocket to an origin. Capability `net.websocket`.
        struct {
            struct grants_origin origin;
        } web_socket;
        // Read a path. Capability `fs.read`.
        struct {
            struct slice path;
        } fs_read;
        // Write a path. Capability `fs.write`.
        struct {
            struct slice path;
        } fs_write;
        // Read one environment variable by name. Capability `env.read`.
        struct {
            struct slice name;
        } env_read;
        // Open a database by path. Capability `sqlite.open`.
        struct {
            struct slice path;
        } sqlite_open;
        // Keep — read, replace, forget — one secret by name. Capability `secret.keep`
        // (Ibex's design record 0069 §1).
        struct {
            struct slice name;
        } secret_keep;
        // Read, write, delete, and list durable state under one scope. Capability
        // `storage.kv` (Ibex's design record 0070 §1): keys are free within the scope,
        // and the scope is the grant.
        struct {
            struct slice scope;
        } storage_kv;
        // Invoke a named operation on a native module (`exact:mod/<name>`).
        struct {
            struct slice module;
            struct slice op;
        } native_module;
    };
};

struct http_method_set {
    enum http_method *at;
    uint32_t count, room;
};

enum grant_kind : uint8_t {
    GRANT_FETCH,
    GRANT_FETCH_SUBDOMAINS,
    GRANT_FETCH_SCHEME,
    GRANT_WEB_SOCKET,
    GRANT_WEB_SOCKET_SUBDOMAINS,
    GRANT_WEB_SOCKET_SCHEME,
    GRANT_FETCH_LOCAL_NETWORK,
    GRANT_WEB_SOCKET_LOCAL_NETWORK,
    GRANT_FETCH_METHODS,
    GRANT_FS_READ,
    GRANT_FS_WRITE,
    GRANT_ENV_READ,
    GRANT_SQLITE_OPEN,
    GRANT_SECRET_KEEP,
    GRANT_STORAGE_KV,
    GRANT_NATIVE_MODULE,
};
// One grant. The parameter is the scope, and there is always a scope.
struct grant {
    enum grant_kind kind;
    union {
        struct grants_origin fetch;
        // `net.fetch https://*.<suffix>`: every host strictly under `suffix`, at the
        // origin's scheme and port (Exact patch 1). The suffix is at least two labels and
        // not an address.
        struct grants_origin fetch_subdomains;
        // `net.fetch http:` or `net.fetch https:`: every origin of the scheme, any host
        // and any port, as a CSP scheme source admits it.
        struct slice fetch_scheme;
        struct grants_origin web_socket;
        // `net.websocket wss://*.<suffix>` or `ws://*.<suffix>`, with the same suffix and
        // port rules as `FetchSubdomains`.
        struct grants_origin web_socket_subdomains;
        // `net.websocket ws:` or `net.websocket wss:`: every origin of the scheme.
        struct slice web_socket_scheme;
        // `net.fetch local-network` (LLP 1133.036 D5): an `http:` or `https:` origin
        // whose host, as written, is on the local network (`is_local_network`), at any
        // port; `loopback` in a development build (`net.fetch local-network development`,
        // which the bake writes).
        struct {
            bool loopback;
        } fetch_local_network;
        // `net.websocket local-network`: the same hosts, for `ws:` and `wss:`.
        struct {
            bool loopback;
        } web_socket_local_network;
        // `net.fetch` restricted to a non-empty allowlist of HTTP methods (`Ibex design
        // record 0013` §3.1).
        struct {
            struct fetch_target target;
            struct http_method_set methods;
        } fetch_methods;
        struct path_prefix fs_read;
        struct path_prefix fs_write;
        struct slice env_read;
        struct path_prefix sqlite_open;
        struct slice secret_keep;
        struct slice storage_kv;
        // `native.module` grant targeting `exact:mod/<module>` with optional allowlisted
        // `ops`.
        struct {
            struct slice module;
            struct slice_set_option ops;
        } native_module;
    };
};

struct grant_set_items {
    struct grant *at;
    uint32_t count, room;
};

// The authority a single binding carries.
//
// This is the value Ibex's design record 0060 D1 is about. It is handed to a binding at module
// instantiation and consulted at the boundary. It is never derived from a frame, a `Domain`, or a
// job queue, and there is deliberately no constructor that reads ambient state.
struct grant_set {
    struct grant_set_items grants;
};

// An OS/runner entitlement (`device.*` or `runtime.*`) stripped before VM binding and checked
// against `StoreCeiling` on OTA updates.
struct runner_entitlement {
    struct slice cap;
    struct slice target;
};

// Shared carrier consumable budget specification (`Ibex design record 0013` §3.2).
struct carrier_budget_spec {
    struct u64_option max_calls;
    struct u64_option max_request_bytes;
    struct u64_option max_response_bytes;
    struct u64_option max_bytes_out;
    struct u32_option max_concurrent;
};

struct slice_carrier_budget_spec_map {
    struct slice_carrier_budget_spec_map_entry *at;
    uint32_t count, room;
};

// Per-package grant, importer allowlist, lexical global injection, and sub-budget configuration.
struct package_grant_config {
    struct slice_set inject_globals;
    struct slice_set allow_importers;
    struct grant_set grants;
    struct slice_carrier_budget_spec_map limits;
};

struct slice_presence_map {
    struct slice_presence_map_entry *at;
    uint32_t count, room;
};

struct runner_entitlement_set {
    struct runner_entitlement *at;
    uint32_t count, room;
};

struct slice_package_grant_config_map {
    struct slice_package_grant_config_map_entry *at;
    uint32_t count, room;
};

// Canonical `grants.json` v1 policy (`Ibex design record 0013` §3).
struct app_grant_policy {
    uint32_t version;
    struct grant_set app;
    struct slice_presence_map app_secret_presence;
    struct runner_entitlement_set runner_entitlements;
    struct slice_package_grant_config_map packages;
    struct slice_carrier_budget_spec_map limits;
};

// Lockfile-resolved package integrity table and import graph fed into `AppGrantPolicy::resolve`.
struct module_graph_input {
    // `package_id -> content_integrity_hash` (every third-party/workspace package).
    struct slice_slice_map packages;
    // `importer_id -> imported package_ids` (`"app"` is the root application principal).
    struct slice_slice_set_map edges;
};

// Validated, lockfile-bound policy with split compile and runtime digests (`Ibex design record
// 0013.000` §3.2).
struct resolved_policy {
    struct app_grant_policy policy;
    struct slice_set privileged_packages;
    struct slice_slice_pair_set privileged_edges;
    struct slice_slice_set_map allowed_imports;
    struct slice_slice_map covered_package_hashes;
    struct u8_x32 compile_policy_digest;
    struct u8_x32 resolved_policy_digest;
};

// Host-signed / approved install-time binding verified in Gate 1 (`Ibex design record 0013.000`
// §3.2).
struct approved_deploy_record {
    struct u8_x32 ibc_sha256;
    struct u8_x32 compile_policy_digest;
    struct u8_x32 resolved_policy_digest;
};

// Which check releases the value (D4's table).
enum presence_policy : uint8_t {
    // Biometry or the device credential; survives a change of enrolment.
    PRESENCE_POLICY_USER_PRESENCE,
    // Biometry only; survives a change of enrolment.
    PRESENCE_POLICY_BIOMETRY_ANY,
    // Biometry only; lost when enrolment changes.
    PRESENCE_POLICY_BIOMETRY_CURRENT_SET,
    // The passcode, PIN, pattern or password only.
    PRESENCE_POLICY_DEVICE_CREDENTIAL,
};

// A presence line's policy and words.
struct presence {
    // The check.
    enum presence_policy policy;
    // The person chooses whether the name is locked (`store.protect`).
    bool optional;
    // The platform words, as written.
    struct slice_list words;
};

enum spawn_target_kind : uint8_t {
    SPAWN_TARGET_NAME,
    SPAWN_TARGET_PATH,
};
// What a `process.spawn` line names (D7).
struct spawn_target {
    enum spawn_target_kind kind;
    union {
        // `path:<name>`: the first executable of that name on a `PATH`.
        struct slice name;
        // A bundled helper (`bundle:/…`), an absolute path, or a home or app path: that
        // file, or any executable under it, by whole names.
        struct path_prefix path;
    };
};

// Streaming FIPS 180-4 SHA-256 hasher.
struct grants_sha256 {
    struct u32_x8 state;
    struct u8_x64 buf;
    size_t buf_len;
    uint64_t total_bytes;
};

enum fetch_target_ref_kind : uint8_t {
    FETCH_TARGET_REF_ORIGIN,
    FETCH_TARGET_REF_SUBDOMAINS,
    FETCH_TARGET_REF_SCHEME,
    FETCH_TARGET_REF_LOCAL_NETWORK,
};
// Borrowed view of a `FetchTarget` for allocation-free subsumption checks.
struct fetch_target_ref {
    enum fetch_target_ref_kind kind;
    union {
        const struct grants_origin *origin;
        const struct grants_origin *subdomains;
        struct slice scheme;
        struct {
            bool loopback;
        } local_network;
    };
};

// A qualified local-drive spelling, independent of the compilation host. Execution is a separate
// capability owned by the Windows filesystem adapter.
struct windows_path {
    uint8_t drive;
    struct slice_list parts;
};

struct presence_option {
    bool some;
    struct presence value;
};

struct fetch_target_ref_option {
    bool some;
    struct fetch_target_ref value;
};

struct http_method_set_option {
    bool some;
    struct http_method_set value;
};

struct fetch_target_ref_http_method_set_option_pair {
    struct fetch_target_ref first;
    struct http_method_set_option second;
};

struct fetch_target_ref_http_method_set_option_pair_option {
    bool some;
    struct fetch_target_ref_http_method_set_option_pair value;
};

struct http_method_x7 {
    enum http_method at[7];
};

struct http_method_option {
    bool some;
    enum http_method value;
};

struct grant_ref_list {
    const struct grant **at;
    uint32_t count, room;
};

struct path_prefix_option {
    bool some;
    struct path_prefix value;
};

struct presence_policy_x4 {
    enum presence_policy at[4];
};

struct presence_policy_option {
    bool some;
    enum presence_policy value;
};

struct grants_origin_option {
    bool some;
    struct grants_origin value;
};

struct slice_path_prefix_list_map {
    struct slice_path_prefix_list_map_entry *at;
    uint32_t count, room;
};

struct path_prefix_list {
    struct path_prefix *at;
    uint32_t count, room;
};

struct slice_grants_origin_list_map {
    struct slice_grants_origin_list_map_entry *at;
    uint32_t count, room;
};

struct grants_origin_list {
    struct grants_origin *at;
    uint32_t count, room;
};

struct http_method_list {
    enum http_method *at;
    uint32_t count, room;
};

struct presence_policy_list {
    enum presence_policy *at;
    uint32_t count, room;
};

struct slice_package_grant_config_map_entry {
    struct slice key;
    struct package_grant_config value;
};

struct slice_carrier_budget_spec_map_entry {
    struct slice key;
    struct carrier_budget_spec value;
};

struct slice_presence_map_entry {
    struct slice key;
    struct presence value;
};

struct slice_path_prefix_list_map_entry {
    struct slice key;
    struct path_prefix_list value;
};

struct slice_grants_origin_list_map_entry {
    struct slice key;
    struct grants_origin_list value;
};

#include "support.h"

// ---- grants/src/app_file.rs --------------------------------------------------------------------

// The longest `app:/` path a request names, in bytes.
enum : size_t { MAX_APP_FILE_PATH = 4096 };
// Why the fetch option `option` cannot name the app file `path`.
struct slice_option app_file_app_path_refusal(struct slice option, struct slice path);
// The whole file.
struct app_file_part app_file_part_whole(struct slice path);
// Why the call that names this part is refused, before any file is opened.
struct slice_option app_file_part_refusal(const struct app_file_part *self);
// The bytes to send from a file that has `size` bytes.
bool app_file_part_length(const struct app_file_part *self, uint64_t size, uint64_t *out, struct slice *error);
// ---- grants/src/lib.rs -------------------------------------------------------------------------

struct grants_origin grants_origin_new(struct slice scheme, struct slice host, uint16_t port);
// Build a prefix from an absolute, already-resolved path.
//
// Returns `None` for a relative path or one still carrying `.`/`..`, because admitting either
// would mean deciding traversal semantics here, where the answer cannot be checked against the
// real filesystem.
struct path_prefix_option path_prefix_new(struct slice path);
// Does this prefix cover `path`?
//
// A prefix covers itself and everything beneath it. An unresolvable path is covered by nothing —
// refusing is the only safe reading of a path this layer cannot interpret.
bool path_prefix_covers(const struct path_prefix *self, struct slice path);
// The canonical namespace and whole path components. Browser hosts use this parsed form directly;
// they never re-read the source grammar.
struct slice_list path_prefix_components(const struct path_prefix *self);
void path_prefix_put(struct builder *b, const struct path_prefix *self);
static inline struct slice path_prefix_text(const struct path_prefix *self) {
    struct builder b = {};
    path_prefix_put(&b, self);
    return built(&b);
}
// All supported HTTP methods in canonical order.
extern const struct http_method_list HTTP_METHOD_ALL;
// Parse an HTTP method token (exact uppercase or ASCII case-insensitive).
struct http_method_option http_method_parse(struct slice token);
// Canonical uppercase token.
struct slice http_method_as_str(enum http_method self);
bool grant_admits(const struct grant *self, const struct grants_operation *operation);
// Capability family string (`net.fetch`, `fs.read`, `native.module:<name>`, etc.).
struct slice grant_family_name(const struct grant *self);
// The empty set: holds nothing, admits nothing.
struct grant_set grant_set_none(void);
struct grant_set grant_set_with(struct grant_set self, struct grant grant);
// The environment variables this set may read, in a stable order.
//
// `process.env` is a **snapshot**, not a live proxy (Ibex's design record 0059.000 §3.8), and the
// snapshot is built from exactly this list — so a module cannot see a variable it was not
// granted, with no check at read time. The capability is the object's contents. This set with
// every filesystem prefix realized — symlinks followed, case settled — for checking a realized
// request path against (`stdlib::fs::realize`). Other families are unchanged.
struct grant_set grant_set_map_fs(const struct grant_set *self, struct slice (*resolve)(void *context, struct slice), void *context);
// Is `operation` admitted by any grant in this set?
//
// Fails closed: an empty set admits nothing, and no operation has a default-allow path.
bool grant_set_permits(const struct grant_set *self, const struct grants_operation *operation);
bool grant_set_is_empty(const struct grant_set *self);
// The parsed grants in stable order. Hosts that serialize authority for another runtime match
// these typed values instead of parsing source text.
struct grant_ref_list grant_set_iter(const struct grant_set *self);
// True when every operation admitted by `narrower` is also admitted by `self`.
bool grant_set_subsumes(const struct grant_set *self, const struct grant_set *narrower);
// Canonical virtual capability specifiers (`exact:http`, `exact:ws`, `exact:fs`, `exact:sqlite`,
// `exact:kv`, `exact:secrets`, `exact:env`, `exact:mod/<name>`) enabled by this grant set.
struct slice_set grant_set_capability_specifiers(const struct grant_set *self);
// Parse a grant spec: one grant per line, `capability target`.
//
// Fixed at creation, because a grant set that can be added to after the fact is ambient authority
// wearing a struct (Ibex's design record 0067 §2). Blank lines and `#` comments are ignored.
//
// ```text
// net.fetch http://127.0.0.1:8080
// fs.read   /data
// env.read  NODE_ENV
// ```
bool grant_set_parse(struct slice spec, struct grant_set *out, struct slice *error);
// Why a path line's namespace refuses it (LLP 1133.007 D6): a line naming the whole home
// directory would stop meaning anything (`home-grant-whole`), and the bundle is read only.
bool grants_namespace_refusal(struct slice capability, const struct path_prefix *prefix, struct slice *error);
// The origin of a request's `url`, as a grant compares it: its scheme and host lowercased, its
// port or the scheme's default.
bool grants_origin_of(struct slice url, struct grants_origin *out, struct slice *error);
// The suffix origin of `scheme://*.suffix[:port]` (Exact patch 1): `*` is the whole leftmost
// label and appears nowhere else, the suffix is a domain of two labels or more (`*.com` would be
// every site), and nothing follows the origin.
bool grants_subdomains(struct slice target, struct grants_origin *out, struct slice *error);
// An origin grant may end in a single slash. Check the written target before WHATWG normalization
// removes dot segments.
bool grants_origin_grant(struct slice target, bool wildcard, struct grants_origin *out, struct slice *error);
bool grants_origin(struct slice target, bool wildcard, struct grants_origin *out, struct slice *error);
// Secret and storage scope names (Ibex's design record 0069 and 0070).
bool grants_valid_name(struct slice name);
// ---- grants/src/local.rs -----------------------------------------------------------------------

// The target word of `net.fetch local-network` and `net.websocket local-network`.
#define LOCAL_NETWORK TEXT("local-network")
// The word a development build's bake writes after `LOCAL_NETWORK`: the line then admits loopback
// too, so a drive's fixture on this machine stands in for a device on the LAN. A production bake
// refuses it.
#define DEVELOPMENT TEXT("development")
// Whether `host`, as a URL serializes it (lowercase, an IPv6 address in brackets), is on the
// local network: an RFC 1918, link-local IPv4, unique-local IPv6 or link-local IPv6 literal, an
// IPv4-mapped IPv6 address judged by the IPv4 address it carries, or a name ending in `.local`
// (RFC 6762 §3), except the `is_cloud_metadata` addresses. With `loopback`, also 127.0.0.0/8,
// `[::1]` and `localhost`.
bool local_is_local_network(struct slice host, bool loopback);
// Instance metadata (EC2, Azure, Google Cloud) and container credentials (ECS and EKS Pod
// Identity), including IPv4-mapped IPv6 addresses.
bool local_is_cloud_metadata(struct slice host);
// Whether `kind` is a DNS-SD service type `net.dns-sd` may name (LLP 1133.036 D1): `_<name>._tcp`
// or `_<name>._udp`, the name 1 to 15 letters, digits and hyphens with at least one letter and no
// leading, trailing or doubled hyphen (RFC 6335 §5.1; RFC 6763 §7).
bool local_is_service_type(struct slice kind);
// ---- grants/src/policy.rs ----------------------------------------------------------------------

// Reserved root principal name for the application itself.
#define APP_PRINCIPAL TEXT("app")
bool carrier_budget_spec_validate_for(const struct carrier_budget_spec *self, struct slice family, struct slice *error);
// Default empty v1 policy — zero ambient authority.
struct app_grant_policy app_grant_policy_empty(void);
// Resolve this policy against the lockfile module graph, enforcing: 1. Every declared package
// principal exists in `graph.packages`. 2. Every package grant is subsumed by `self.app`. 3.
// Inductive privileged-package closure: granted packages and every non-`"app"` package listed in
// their `allowImporters` are gated against unauthorized imports. 4. Split `compile_policy_digest`
// vs. `resolved_policy_digest` covering transitive dependencies of granted packages and all
// privileged edges.
bool app_grant_policy_resolve(const struct app_grant_policy *self, const struct module_graph_input *graph, struct resolved_policy *out, struct slice_list *error);
const struct app_grant_policy *resolved_policy_policy(const struct resolved_policy *self);
// True when `principal` is statically allowed to bind virtual capability specifier `cap_spec`
// (`exact:http`, `exact:ws`, `exact:fs`, `exact:sqlite`, `exact:kv`, `exact:secrets`,
// `exact:env`, or `exact:mod/<name>`).
bool resolved_policy_allows_capability_binding(const struct resolved_policy *self, struct slice principal, struct slice cap_spec);
// Gate 1 verification before loading `.ibc` into a VM: fails closed on any mismatch.
bool approved_deploy_record_verify_module_load(const struct approved_deploy_record *self, struct u8_list ibc_bytes, const struct resolved_policy *policy, struct slice *error);
// ---- grants/src/presence.rs --------------------------------------------------------------------

// The runner's own prefix for a presence name's occupancy and the host's record of a move (LLP
// 1133.010 D4): no grant may name it.
#define PRESENCE_PREFIX TEXT("exact.presence.")
// Every policy, in the order a refusal lists them.
extern const struct presence_policy_list PRESENCE_POLICY_ALL;
// The grant word.
struct slice presence_policy_word(enum presence_policy self);
// The policy a grant word names.
struct presence_policy_option presence_policy_from_word(struct slice word);
// The platform words a presence line may carry after its policy (D10).
extern const struct slice_list PLATFORM_WORDS;
// The words after the name, as a line writes them.
struct slice presence_line_words(const struct presence *self);
// Read the words after a `secret.keep` name: none is a plain secret, else one policy, then
// `optional`, then platform words. A refusal starts with its code, `grant-policy-unknown`.
bool presence_words(struct slice_list words, struct presence_option *out, struct slice *error);
// ---- grants/src/process.rs ---------------------------------------------------------------------

// The prefix of a login shell variable's `env.read` target (D5).
#define LOGIN TEXT("login:")
// Read one line's target.
bool spawn_target_parse(struct slice target, struct spawn_target *out, struct slice *error);
// Whether a trimmed line is one of these.
bool process_is_process_line(struct slice line);
// Read one of these lines whole: `Ok` when it is well formed.
bool process_validate(struct slice line, struct slice *error);
// Each line of `spec` with `capability`, by its target; one of these lines only when it is well
// formed.
struct slice_list process_targets(struct slice spec, struct slice capability);
// A name both kept and held, which `spec` refuses (`secret-name-twice`).
struct slice_option process_named_twice(struct slice spec);
// ---- grants/src/sha256.rs ----------------------------------------------------------------------

extern const struct u32_list K;
struct grants_sha256 grants_sha256_new(void);
void grants_sha256_update(struct grants_sha256 *self, struct u8_list data);
void grants_sha256_update_str(struct grants_sha256 *self, struct slice s);
void grants_sha256_update_u64(struct grants_sha256 *self, uint64_t v);
struct u8_x32 grants_sha256_finalize(struct grants_sha256 self);
void sha256_compress(struct u32_x8 *state, const struct u8_x64 *block);
// Compute the FIPS 180-4 SHA-256 digest of `data`.
struct u8_x32 grants_sha256_sha256(struct u8_list data);
// ---- grants/src/subsumes.rs --------------------------------------------------------------------

bool subsumes_host_has_empty_label(struct slice host);
// True when `host` is a strict subdomain of `suffix` (at least one label before `.suffix`).
bool subsumes_host_strictly_under(struct slice host, struct slice suffix);
struct fetch_target_ref fetch_target_ref_from_fetch_target_ref(const struct fetch_target *target);
struct fetch_target_ref_http_method_set_option_pair_option subsumes_fetch_parts(const struct grant *grant);
// True when every grant in `narrower` is semantically covered by `wider`.
bool subsumes_grant_set_subsumes(const struct grant_set *wider, const struct grant_set *narrower);
// True when `wider` as a set semantically covers single grant `narrower`.
bool subsumes_set_subsumes_grant(const struct grant_set *wider, const struct grant *narrower);
// ---- grants/src/windows_path.rs ----------------------------------------------------------------

struct slice windows_path_refuse(struct slice message);
// Validate a native leaf before either grant admission or an NT open.
bool windows_path_validate_component(struct slice value, struct file_error *error);
// Grants reject traversal; requests may normalize it before admission.
bool windows_path_parse(struct slice path, bool normalize, struct windows_path *out, struct file_error *error);
struct slice_list windows_path_grant_components(struct windows_path self);
#endif
