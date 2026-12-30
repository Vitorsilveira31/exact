// apple/stamp/src/stamp.rs
#ifdef __APPLE__
// MacTypes and the style parser both declare wide.
#define wide mac_types_wide
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#undef wide
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#include "ios-images.h"
#include "apple-icons.h"
#include "../base/command.h"
#include "../base/file.h"
#include "../driver/driver.h"

struct drawing {
    struct slice xml;
    uint32_t width, height, scale;
    uint32_t cli_width, cli_height;
};

static struct f32_option dimension(struct slice_slice_pair_list attrs, struct slice key, float basis) {
    EACH (attr, attrs) {
        if (!slice_equal(key, attr->first))
            continue;
        struct slice number;
        if (slice_strip_suffix(slice_trim(attr->second), TEXT("%"), &number)) {
            double percentage;
            struct parse_float_error parse;
            if (num_parse_f64(number, &percentage, &parse))
                return (struct f32_option){true, basis * ((float)percentage / 100.0f)};
        }
        return svg_file_length_pixels(attr->second, true);
    }
    return (struct f32_option){};
}

static bool drawing_size(struct slice_slice_pair_list attrs, struct drawing *out, struct slice *reason) {
    struct natural size = natural_read(attrs);
    float w = size.view_box.some ? size.view_box.value.at[2] : 100;
    float h = size.view_box.some ? size.view_box.value.at[3] : 100;
    struct f32_option width = dimension(attrs, TEXT("width"), w);
    struct f32_option height = dimension(attrs, TEXT("height"), h);
    if (size.view_box.some && width.some != height.some) {
        if (width.some)
            height = (struct f32_option){true, h * width.value / w};
        else
            width = (struct f32_option){true, w * height.value / h};
    }
    w = width.some ? width.value : w;
    h = height.some ? height.value : h;
    if (!(w > 0 && h > 0)) {
        *reason = TEXT("invalid image size");
        return false;
    }
    float edge = roundf(fmaxf(w, h));
    if (edge > 4096) {
        *reason = TEXT("reduce the longest edge to 4096 pixels");
        return false;
    }
    out->scale = edge < 768 ? 3 : 1;
    out->width = (uint32_t)fmaxf(1, roundf(w)) * out->scale;
    out->height = (uint32_t)fmaxf(1, roundf(h)) * out->scale;
    out->cli_width = (uint32_t)ceilf(w * out->scale);
    out->cli_height = (uint32_t)ceilf(h * out->scale);
    return true;
}

static struct slice local_name(struct slice name) {
    struct slice local;
    return slice_rsplit_once(name, TEXT(":"), nullptr, &local) ? local : name;
}

static void escape(struct builder *out, struct slice text) {
    for (uint32_t i = 0; i < text.length; ++i) {
        switch (text.at[i]) {
        case '&': put_text(out, "&amp;"); break;
        case '<': put_text(out, "&lt;"); break;
        case '>': put_text(out, "&gt;"); break;
        case '"': put_text(out, "&quot;"); break;
        default: put_byte(out, text.at[i]); break;
        }
    }
}

// Rebuild from XML events so the renderer gets neither a DTD nor image sources.
// Fragment references still resolve inside the SVG, e.g. a gradient or a <use>.
static bool drawing_xml(struct slice xml, struct drawing *out, struct slice *reason) {
    if (!text_is_utf8(xml)) {
        *reason = TEXT("the SVG is not UTF-8");
        return false;
    }
    struct xml_tokens tokens = {};
    struct svg_file_error problem = {};
    if (!xml_tokenize(xml, &tokens, &problem)) {
        struct builder message = {};
        svg_file_error_put(&message, &problem);
        *reason = built(&message);
        return false;
    }
    struct builder b = {};
    bool root = false;
    unsigned depth = 0, skip = 0;
    EACH (event, tokens.events) {
        if (event->kind == EVENT_TEXT) {
            if (!depth && slice_trim(event->text).length)
                goto invalid;
            if (!skip)
                escape(&b, event->text);
        } else if (event->kind == EVENT_END) {
            depth--;
            if (skip) {
                skip--;
                continue;
            }
            put_format(&b, "</{}>", event->end.name);
        } else {
            struct slice tag = local_name(event->start.name);
            if (!depth) {
                if (root || !slice_is(tag, "svg"))
                    goto invalid;
                TRY(drawing_size(event->start.attrs, out, reason));
                root = true;
            }
            if (!event->start.empty)
                depth++;
            if (skip || slice_in(tag, "image", "feImage", "script", "foreignObject")) {
                if (!event->start.empty)
                    skip++;
                continue;
            }
            put_format(&b, "<{}", event->start.name);
            EACH (attr, event->start.attrs) {
                if (slice_is(local_name(attr->first), "href") && !slice_starts(slice_trim(attr->second), TEXT("#")))
                    continue;
                put_format(&b, " {}=\"", attr->first);
                escape(&b, attr->second);
                put_byte(&b, '"');
            }
            put_text(&b, event->start.empty ? "/>" : ">");
        }
    }
    if (!root)
        goto invalid;
    out->xml = built(&b);
    return true;

invalid:
    *reason = TEXT("expected one SVG root");
    return false;
}

// The CLI rounds up after zooming. The stamp rounds the canvas before scaling.
// Preserve the drawing's origin and clip or pad the last row and column.
static struct slice fit_canvas(const struct drawing *drawing, const struct png_picture *image) {
    uint32_t count = 4 * drawing->width * drawing->height;
    struct png_picture target = {.width = drawing->width, .height = drawing->height,
                                 .colors = PNG_RGBA, .bit_depth = 8, .pixels = {allocate(count), count, count}};
    uint32_t width = image->width < target.width ? image->width : target.width;
    for (uint32_t row = 0; row < image->height && row < target.height; row++)
        memcpy(target.pixels.at + 4 * row * target.width, image->pixels.at + 4 * row * image->width, 4 * width);
    return text_of_bytes(png_write(&target, PNG_BALANCED, PNG_ADAPTIVE));
}

static bool external_png(struct slice tool, const struct drawing *drawing, struct slice *png, struct slice *error) {
    struct process command = {
        .words = TEXTS(tool, TEXT("--skip-system-fonts"), TEXT("--zoom"),
                       drawing->scale == 3 ? TEXT("3") : TEXT("1"), TEXT("-"), TEXT("-c")),
        .input = {true, drawing->xml},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result;
    struct file_error io;
    if (!process_run(&command, &result, &io)) {
        *error = format("Cannot run EXACT_RESVG {:?}. {}", tool, io.text);
        return false;
    }
    if (result.code != 0) {
        *error = format("EXACT_RESVG {:?} exited with code {}. {}", tool, result.code, slice_trim(result.errors));
        return false;
    }
    struct png_picture image;
    struct slice failure;
    if (!png_read(result.output, PNG_TO_COLOR8, 128 * 1024 * 1024, &image, &failure)) {
        *error = format("Invalid PNG from EXACT_RESVG {:?}. {}", tool, failure);
        return false;
    }
    if (image.width == drawing->width && image.height == drawing->height) {
        *png = result.output;
    } else if (image.width == drawing->cli_width && image.height == drawing->cli_height && image.colors == PNG_RGBA) {
        *png = fit_canvas(drawing, &image);
        if (!png->length) {
            *error = TEXT("Cannot encode the rounded SVG canvas.");
            return false;
        }
    } else {
        *error = format("EXACT_RESVG returned {} by {} pixels, expected {} by {}.",
                        image.width, image.height, drawing->width, drawing->height);
        return false;
    }
    return true;
}

#ifdef __APPLE__
static id apple_message(id object, const char *name) {
    return ((id (*)(id, SEL))objc_msgSend)(object, sel_registerName(name));
}

static void apple_message_void(id object, const char *name) {
    ((void (*)(id, SEL))objc_msgSend)(object, sel_registerName(name));
}

static struct slice encode_png(CGImageRef image) {
    CFMutableDataRef bytes = CFDataCreateMutable(nullptr, 0);
    if (!bytes)
        return (struct slice){};
    struct slice png = {};
    CGImageDestinationRef dest = CGImageDestinationCreateWithData(bytes, CFSTR("public.png"), 1, nullptr);
    if (dest) {
        CGImageDestinationAddImage(dest, image, nullptr);
        if (CGImageDestinationFinalize(dest))
            png = slice_copy((struct slice){(const char *)CFDataGetBytePtr(bytes), (uint32_t)CFDataGetLength(bytes)});
        CFRelease(dest);
    }
    CFRelease(bytes);
    return png;
}

// NSImage draws the SVG at the requested pixel size. Upsampling a bitmap loses
// outlines on the 3x displays for which the small drawings are baked.
static bool rasterize(const struct drawing *drawing, struct slice *png, struct slice *error) {
    void *appkit = dlopen("/System/Library/Frameworks/AppKit.framework/AppKit", RTLD_LAZY | RTLD_LOCAL);
    if (!appkit) {
        *error = TEXT("Cannot load AppKit to draw SVG images.");
        return false;
    }
    id pool = apple_message((id)objc_getClass("NSAutoreleasePool"), "new");
    CFDataRef bytes = CFDataCreate(nullptr, (const UInt8 *)drawing->xml.at, drawing->xml.length);
    if (bytes) {
        id image = ((id (*)(id, SEL, id))objc_msgSend)(
            apple_message((id)objc_getClass("NSImage"), "alloc"), sel_registerName("initWithData:"), (id)bytes);
        CFRelease(bytes);
        if (image) {
            CGRect box = CGRectMake(0, 0, drawing->width, drawing->height);
            CGImageRef pixels = ((CGImageRef (*)(id, SEL, CGRect *, id, id))objc_msgSend)(
                image, sel_registerName("CGImageForProposedRect:context:hints:"), &box, nil, nil);
            if (pixels && CGImageGetWidth(pixels) == drawing->width && CGImageGetHeight(pixels) == drawing->height)
                *png = encode_png(pixels);
            apple_message_void(image, "release");
        }
    }
    apple_message_void(pool, "drain");
    dlclose(appkit);
    if (!png->length) {
        *error = TEXT("cannot encode SVG as PNG");
        return false;
    }
    return true;
}
#endif

static bool confined(struct slice bundle, struct slice path, struct slice *out, struct slice *error) {
    if (apple_asset_path(bundle, path, out))
        return true;
    *error = format("Cannot follow links or leave the bundle for {}.", path);
    return false;
}

static bool bake(struct slice bundle, struct slice path, bool direct, struct slice *error) {
    struct slice source;
    TRY(confined(bundle, path, &source, error));
    if (!path_is_file(source))
        return true;
    struct file_error io;
    int32_t file;
    struct file_options read = {.read = true, .no_follow = true};
    if (!file_open(source, read, &file, &io))
        goto failed;
    struct u8_list data = {};
    bool ok = file_read_from(file, &data, &io);
    file_close(file);
    if (!ok)
        goto failed;
    struct slice xml = text_of_bytes(data);
    if (slice_starts(xml, TEXT("\xef\xbb\xbf")))
        xml = slice_from(xml, 3);
    // A raster file may also have an .svg extension.
    uint32_t start = 0;
    while (start < xml.length && is_ascii_space((uint8_t)xml.at[start]))
        start++;
    if (start == xml.length || xml.at[start] != '<')
        return true;
    struct drawing drawing = {};
    struct slice png = {}, reason;
    struct slice_option tool = environment(TEXT("EXACT_RESVG"));
    if (!drawing_xml(xml, &drawing, &reason)) {
        if (!direct)
            return true;
    } else if (tool.some) {
        if (!external_png(tool.value, &drawing, &png, &reason)) {
            *error = format("{}: {}", path, reason);
            return false;
        }
    } else {
#ifdef __APPLE__
        if (!rasterize(&drawing, &png, &reason) && !direct)
            return true;
#else
        *error = TEXT("Baking SVG images for iOS requires macOS or EXACT_RESVG.");
        return false;
#endif
    }
    if (!png.length) {
        *error = format("Cannot draw {} ({}). Use static SVG shapes or a PNG.", path, reason);
        return false;
    }
    struct slice output;
    struct slice name = format("ExactImages/{}.{}", path, drawing.scale == 3 ? "3x.png" : "png");
    TRY(confined(bundle, name, &output, error));
    struct file_options write = {.write = true, .create = true, .truncate = true, .no_follow = true};
    if (!directory_make_all(path_parent(output).value, &io) || !file_open(output, write, &file, &io))
        goto failed;
    ok = file_write_to(file, png, &io);
    file_close(file);
    if (ok)
        return true;
failed:
    *error = format("{}: {}", path, io.text);
    return false;
}

bool ios_images(struct slice app, struct slice bundle, struct slice *error) {
    if (!path_is_directory(path_join(bundle, TEXT("assets"))))
        return true;
    struct file_error io;
    struct slice root;
    if (!path_canonical(app, &root, &io)) {
        *error = format("read {}: {}", app, io.text);
        return false;
    }
    struct slice entry = path_join(root, TEXT("app.contract")), src;
    if (!file_read_text(entry, &src, &io)) {
        *error = format("read {}: {}", entry, io.text);
        return false;
    }
    struct ast_file_sources_sources_pair loaded = {};
    struct compile_error_list errors = {};
    if (!sources_load(entry, src, root, &loaded, &errors)) {
        *error = errors.count ? errors.at[0].message : format("Cannot load {}.", entry);
        return false;
    }
    struct svg_images images = svg_images_collect(&loaded.first);
    EACH (path, images.paths) {
        if (path_starts_with(*path, TEXT("assets"))) {
            const bool *direct = slice_bool_map_get(images.direct, *path);
            TRY(bake(bundle, *path, direct && *direct, error));
        }
    }
    return true;
}
