// The PNG chunk stream that png.c reads, and the state of a picture that png-pixels.c shares with it.
// Private to png.c, png-inflate.c and png-pixels.c.
#ifndef COMPILER_BASE_PNG_PARTS_H
#define COMPILER_BASE_PNG_PARTS_H
#include "command.h"

#define PNG_LIMIT_BYTES (1024ull * 1024 * 64) // the crate's default `Limits`
#define PNG_WINDOW_GROWTH 8192ull
#define PNG_CHUNK_BUFFER_SIZE 128ull
#define PNG_MAX_CHUNK_LENGTH 0x7fffffffull

enum png_error_kind { ERR_FORMAT, ERR_EOF, ERR_INVALID_DATA, ERR_LIMITS };

// A DecodingError: its kind and its Display text.
struct png_error {
    enum png_error_kind kind;
    struct slice text;
};
typedef const struct png_error *perr; // null when there is no error

enum png_u32_kind { U32_SIGNATURE1, U32_SIGNATURE2, U32_LENGTH, U32_TYPE, U32_CRC, U32_SEQUENCE };
enum png_stream_state { STATE_U32, STATE_CHUNK_DATA, STATE_IMAGE_DATA };
enum png_chunk_action { ACTION_PROCESS, ACTION_SKIP, ACTION_REJECT };
enum png_decoded_kind {
    D_NOTHING,
    D_CHUNK_BEGIN,
    D_CHUNK_COMPLETE,
    D_BAD_ANCILLARY,
    D_SKIPPED,
    D_IMAGE_DATA,
    D_IMAGE_DATA_FLUSHED,
};
struct png_decoded {
    enum png_decoded_kind kind;
    uint32_t length;
    uint8_t type[4];
};

// The IHDR fields and what the checks of other chunks need.
struct png_info {
    bool present;
    uint32_t width, height;
    uint8_t bit_depth, color_type;
    bool interlaced;
    bool palette;
};

// A row of the image: its line in its pass, and the samples of an Adam7 row.
struct png_row {
    bool present, adam7;
    uint32_t line, samples, pass;
};

struct png_row_iter {
    bool adam7;
    uint32_t width, height;
    uint32_t next_line; // not Adam7
    uint32_t pass, line, lines, line_width;
};

// Unfiltering buffer positions. A previous row is either absent or the row before the current one.
enum png_prev_kind { PREV_NONE, PREV_IN_PLACE };

// The transformation that a picture is read with: `Transformations::normalize_to_color8()`, `ALPHA`, or none.
enum png_transform : uint8_t { PNG_NO_TRANSFORM, PNG_TRANSFORM_COLOR8, PNG_TRANSFORM_ALPHA };

// The colour type and depth of the pixels that a transformation gives (`output_color_type`).
struct png_format {
    enum png_colors colors;
    uint8_t bit_depth;
};

// A row as the chunk stream gives it: the filter byte and the samples, in the window until the next read.
struct png_raw_row {
    struct png_row meta;
    const uint8_t *bytes;
    uint64_t length;
};

struct png {
    // The file, and the position of the next byte to read.
    const uint8_t *file;
    uint64_t size, pos;

    // Chunk stream.
    enum png_stream_state state;
    enum png_u32_kind u32_kind;
    uint8_t u32_bytes[4];
    uint32_t u32_count;
    uint32_t pending_length; // the length of the chunk whose type is being read
    uint8_t type[4];         // the current chunk
    uint32_t chunk_length, chunk_at;
    uint32_t crc; // CRC-32 register while a chunk is read
    uint32_t remaining;
    uint64_t raw_len, raw_cap;
    enum png_chunk_action action;
    uint64_t limits;
    bool have_idat, ready_idat, ready_fdat, bkgd, cicp, have_iccp;
    bool has_seq;
    uint32_t seq;
    struct png_info info;
    struct zlib *zlib;

    // Ancillary chunks that change the pixels, and the flags that the picture reports.
    bool trns_present;
    uint8_t trns[256]; // the transparency, as `Info::trns` has it
    uint32_t trns_len;
    uint8_t palette[768];
    uint32_t palette_len;
    bool srgb, icc, exif;
    enum png_transform transform;

    // Unfiltering buffer: the window `data` of `buf_len` bytes, with its positions.
    uint8_t *data;
    uint64_t data_cap;
    uint64_t buf_len, filled, available, current_start, remaining_bytes, shift_back_limit;
    enum png_prev_kind prev;
    uint64_t prev_start;
    bool consumed;

    // Rows of the image.
    uint64_t rowlen;
    struct png_row_iter it;
    struct png_row cur;
};

extern const uint8_t PNG_ADAM7_X_SAMPLING[7], PNG_ADAM7_X_OFFSET[7], PNG_ADAM7_Y_SAMPLING[7],
    PNG_ADAM7_Y_OFFSET[7];

// A stream over `file`, with the limit in bytes and the transformation.
struct png *png_new(const uint8_t *file, uint64_t size, uint64_t limit, enum png_transform transform);
// Reads the file up to the first image data, and starts its rows (`Decoder::read_info`). Empty files are the
// end of the file.
perr png_start(struct png *p);
// The next row of the image, or no row at its end, after which the image data is finished.
perr png_next_row(struct png *p, struct png_raw_row *out);
// The chunks after the image data, up to IEND (`Reader::finish`).
perr png_read_to_end(struct png *p);
// The colour type and depth of the pixels, after the transformation (`output_color_type`).
struct png_format png_output_format(const struct png *p);
// The error of a format that the image itself breaks.
perr png_format_error(struct slice text);

#endif
