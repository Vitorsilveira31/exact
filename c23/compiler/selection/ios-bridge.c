// apple/tool/src/build/{swift_link,scene_headers}.rs
#include "ios-bridge.h"
#include "../canvas/list.h"

// scene/images/generator/codegen_exgl.rs
struct exgl_spec {
    struct slice magic;
    uint32_t tail, min_ver, max_ver, rtl, underline, line_through;
    uint32_t header_base, line_bytes, run_v1, run_v3, glyph_v1, glyph_v2;
};

static bool number(struct json row, const char *key, uint32_t limit, uint32_t *out) {
    struct json item = json_member(&row, slice_of(key));
    if (item.kind != JSON_UNSIGNED || item.whole > limit)
        return false;
    *out = (uint32_t)item.whole;
    return true;
}

static bool layout_matches(struct json section, uint32_t version, uint32_t expected) {
    struct json fields = json_member(&section, TEXT("fields"));
    if (fields.kind != JSON_ARRAY)
        return false;
    uint64_t size = 0;
    EACH (field, fields.array) {
        const struct json *type = json_at(field, 1), *since = json_at(field, 2);
        if (!type || type->kind != JSON_STRING || !since || since->kind != JSON_UNSIGNED)
            return false;
        if (since->whole > version)
            continue;
        if (slice_is(type->string, "u8"))
            size++;
        else if (slice_is(type->string, "u16"))
            size += 2;
        else if (slice_in(type->string, "u32", "f32", "u8[4]"))
            size += 4;
        else if (!slice_is(type->string, "utf8"))
            return false;
    }
    return size == expected;
}

static bool parse_spec(struct json table, struct exgl_spec *s) {
    struct json magic = json_member(&table, TEXT("magic_ascii"));
    struct json bytes = json_member(&table, TEXT("magic_bytes"));
    uint32_t value;
    if (magic.kind != JSON_STRING || magic.string.length != 4 || bytes.kind != JSON_ARRAY
        || bytes.array.count != 4 || !number(table, "magic_le", UINT32_MAX, &value))
        return false;
    s->magic = magic.string;
    for (unsigned i = 0; i < 4; i++) {
        struct json byte = bytes.array.at[i];
        if (byte.kind != JSON_UNSIGNED || byte.whole != (uint8_t)s->magic.at[i]
            || byte.whole != (uint8_t)(value >> (8 * i)))
            return false;
    }
    struct json versions = json_member(&table, TEXT("versions"));
    if (!number(table, "tail_magic_le", UINT32_MAX, &s->tail)
        || !number(table, "min_version", UINT16_MAX, &s->min_ver)
        || !number(table, "max_version", UINT16_MAX, &s->max_ver)
        || s->max_ver < s->min_ver || versions.kind != JSON_ARRAY
        || versions.array.count != s->max_ver - s->min_ver + 1)
        return false;
    for (uint32_t i = 0; i < versions.array.count; i++)
        if (versions.array.at[i].kind != JSON_UNSIGNED || versions.array.at[i].whole != s->min_ver + i)
            return false;
    struct json flags = json_member(&table, TEXT("flags"));
    struct json decorations = json_member(&table, TEXT("decorations"));
    struct json header = json_member(&table, TEXT("header"));
    struct json line = json_member(&table, TEXT("line"));
    struct json run = json_member(&table, TEXT("run"));
    struct json glyph = json_member(&table, TEXT("glyph"));
    return number(flags, "rtl", UINT16_MAX, &s->rtl)
           && number(decorations, "underline", UINT8_MAX, &s->underline)
           && number(decorations, "line_through", UINT8_MAX, &s->line_through)
           && number(header, "base_bytes", UINT32_MAX, &s->header_base)
           && number(line, "bytes", UINT32_MAX, &s->line_bytes)
           && number(run, "v1_bytes", UINT32_MAX, &s->run_v1)
           && number(run, "v3_bytes", UINT32_MAX, &s->run_v3)
           && number(glyph, "v1_bytes", UINT32_MAX, &s->glyph_v1)
           && number(glyph, "v2_bytes", UINT32_MAX, &s->glyph_v2)
           && layout_matches(header, 1, s->header_base) && layout_matches(line, 1, s->line_bytes)
           && layout_matches(run, 1, s->run_v1) && layout_matches(run, 2, s->run_v1)
           && layout_matches(run, 3, s->run_v3) && layout_matches(glyph, 1, s->glyph_v1)
           && layout_matches(glyph, 2, s->glyph_v2) && layout_matches(glyph, 3, s->glyph_v2);
}

static void exgl_swift(struct builder *out, const struct exgl_spec *s) {
    put_text(out, "// Generated from scene/tables/exgl.json (LLP 1236.000 D2). Do not edit directly.\n"
                  "import CoreGraphics\n"
                  "import Foundation\n"
                  "\n"
                  "enum ExglWire {\n");
    put_format(out, "  static let magicASCII = \"{}\"\n"
                    "  static let tailMagic: UInt32 = 0x{:04X}_{:04X}\n"
                    "  static let flagRTL: UInt16 = {}\n"
                    "  static let decoUnderline: UInt8 = {}\n"
                    "  static let decoLineThrough: UInt8 = {}\n"
                    "  static let minVersion: UInt16 = {}\n"
                    "  static let maxVersion: UInt16 = {}\n",
               s->magic, s->tail >> 16, s->tail & 0xffff, s->rtl,
               s->underline, s->line_through, s->min_ver, s->max_ver);
    put_text(out, "\n"
                  "  struct GlyphRun {\n"
                  "    let faceIndex: UInt32\n"
                  "    let sizeBits: UInt32\n"
                  "    let colorRgba: UInt32\n"
                  "    let decorations: UInt8\n"
                  "    let glyphs: [CGGlyph]\n"
                  "    let positions: [CGPoint]\n"
                  "    let advances: [CGFloat]\n"
                  "    let sourceStarts: [Int]\n"
                  "    let sourceEnds: [Int]\n"
                  "  }\n"
                  "\n"
                  "  struct DecodedLine {\n"
                  "    let originX: CGFloat\n"
                  "    let originY: CGFloat\n"
                  "    let baseline: CGFloat\n"
                  "    let used: CGFloat\n"
                  "    let height: CGFloat\n"
                  "    let runs: [GlyphRun]\n"
                  "  }\n"
                  "\n"
                  "  struct DecodedDocument {\n"
                  "    let version: UInt16\n"
                  "    let lines: [DecodedLine]\n"
                  "    let sourceText: String\n"
                  "    let isRTL: Bool\n"
                  "  }\n"
                  "\n"
                  "  static func decodeRaw(\n"
                  "    _ buf: UnsafeRawBufferPointer,\n"
                  "    start: Int,\n"
                  "    length: Int\n"
                  "  ) -> DecodedDocument? {\n");
    put_format(out, "    guard start >= 0, length >= {} else {{ return nil }}\n",
               s->header_base);
    put_text(out, "    let (endLimit, overflow) = start.addingReportingOverflow(length)\n"
                  "    guard !overflow, endLimit <= buf.count else { return nil }\n"
                  "    guard\n");
    put_format(out, "      buf[start] == {},\n"
                    "      buf[start + 1] == {},\n"
                    "      buf[start + 2] == {},\n"
                    "      buf[start + 3] == {}\n",
               (uint8_t)s->magic.at[0], (uint8_t)s->magic.at[1],
               (uint8_t)s->magic.at[2], (uint8_t)s->magic.at[3]);
    put_text(out, "    else {\n"
                  "      return nil\n"
                  "    }\n"
                  "    var at = start + 4\n"
                  "\n"
                  "    func readU8() -> UInt8? {\n"
                  "      guard at < endLimit else { return nil }\n"
                  "      let v = buf[at]\n"
                  "      at += 1\n"
                  "      return v\n"
                  "    }\n"
                  "\n"
                  "    func readU16() -> UInt16? {\n"
                  "      guard endLimit - at >= 2 else { return nil }\n"
                  "      let v = UInt16(littleEndian: buf.loadUnaligned(fromByteOffset: at, as: "
                  "UInt16.self))\n"
                  "      at += 2\n"
                  "      return v\n"
                  "    }\n"
                  "\n"
                  "    func readU32() -> UInt32? {\n"
                  "      guard endLimit - at >= 4 else { return nil }\n"
                  "      let v = UInt32(littleEndian: buf.loadUnaligned(fromByteOffset: at, as: "
                  "UInt32.self))\n"
                  "      at += 4\n"
                  "      return v\n"
                  "    }\n"
                  "\n"
                  "    func readFiniteF32() -> CGFloat? {\n"
                  "      guard let bits = readU32() else { return nil }\n"
                  "      let value = Float(bitPattern: bits)\n"
                  "      guard value.isFinite else { return nil }\n"
                  "      return CGFloat(value)\n"
                  "    }\n"
                  "\n"
                  "    guard\n"
                  "      let version = readU16(),\n"
                  "      version >= minVersion && version <= maxVersion,\n"
                  "      let flags = readU16(),\n"
                  "      let lineCountU32 = readU32()\n"
                  "    else {\n"
                  "      return nil\n"
                  "    }\n"
                  "    let isRTL = (flags & flagRTL) != 0\n"
                  "    let hasRichGlyphs = version >= 2\n"
                  "    let hasV3 = version >= 3\n"
                  "    var sourceText = \"\"\n"
                  "    var textByteLen = 0\n"
                  "    if hasRichGlyphs {\n"
                  "      guard let textLenU32 = readU32() else { return nil }\n"
                  "      let n = Int(textLenU32)\n"
                  "      guard n >= 0, endLimit - at >= n else { return nil }\n"
                  "      if n > 0 {\n"
                  "        let slice = UnsafeBufferPointer(\n"
                  "          start: buf.baseAddress!.advanced(by: at).assumingMemoryBound(to: "
                  "UInt8.self),\n"
                  "          count: n)\n"
                  "        guard let decoded = String(bytes: slice, encoding: .utf8) else { return nil }\n"
                  "        sourceText = decoded\n"
                  "      }\n"
                  "      textByteLen = n\n"
                  "      at += n\n"
                  "    }\n"
                  "\n"
                  "    let lineCount = Int(lineCountU32)\n");
    put_format(out, "    let (minLineBytes, lineMulOverflow) = lineCount.multipliedReportingOverflow(by: "
                    "{})\n",
               s->line_bytes);
    put_text(out, "    guard !lineMulOverflow, endLimit - at >= minLineBytes else { return nil }\n"
                  "\n");
    put_format(out, "    let runHeaderBytes = hasV3 ? {} : {}\n"
                    "    let glyphBytes = hasRichGlyphs ? {} : {}\n",
               s->run_v3, s->run_v1, s->glyph_v2, s->glyph_v1);
    put_text(out, "    var lines: [DecodedLine] = []\n"
                  "    lines.reserveCapacity(lineCount)\n"
                  "    for _ in 0..<lineCount {\n"
                  "      guard\n"
                  "        let originX = readFiniteF32(),\n"
                  "        let originY = readFiniteF32(),\n"
                  "        let baseline = readFiniteF32(),\n"
                  "        let used = readFiniteF32(),\n"
                  "        let height = readFiniteF32(),\n"
                  "        let runCountU32 = readU32()\n"
                  "      else {\n"
                  "        return nil\n"
                  "      }\n"
                  "      let runCount = Int(runCountU32)\n"
                  "      let (minRunBytes, runMulOverflow) = runCount.multipliedReportingOverflow(by: "
                  "runHeaderBytes)\n"
                  "      guard !runMulOverflow, endLimit - at >= minRunBytes else { return nil }\n"
                  "\n"
                  "      var runs: [GlyphRun] = []\n"
                  "      runs.reserveCapacity(runCount)\n"
                  "      for _ in 0..<runCount {\n"
                  "        guard\n"
                  "          let faceIndex = readU32(),\n"
                  "          let sizeBits = readU32(),\n"
                  "          Float(bitPattern: sizeBits).isFinite\n"
                  "        else {\n"
                  "          return nil\n"
                  "        }\n"
                  "        let colorRgba: UInt32\n"
                  "        let decorations: UInt8\n"
                  "        if hasV3 {\n"
                  "          guard let c = readU32(), let d = readU8() else { return nil }\n"
                  "          colorRgba = c\n"
                  "          decorations = d\n"
                  "        } else {\n"
                  "          colorRgba = 0\n"
                  "          decorations = 0\n"
                  "        }\n"
                  "        guard let glyphCountU32 = readU32() else { return nil }\n"
                  "        let count = Int(glyphCountU32)\n"
                  "        let (neededGlyphBytes, glyphMulOverflow) = "
                  "count.multipliedReportingOverflow(by: glyphBytes)\n"
                  "        guard !glyphMulOverflow, endLimit - at >= neededGlyphBytes else { return nil }\n"
                  "\n"
                  "        let glyphs: [CGGlyph]\n"
                  "        let positions: [CGPoint]\n"
                  "        var advances: [CGFloat] = []\n"
                  "        var sourceStarts: [Int] = []\n"
                  "        var sourceEnds: [Int] = []\n"
                  "        if count == 0 {\n"
                  "          glyphs = []\n"
                  "          positions = []\n"
                  "        } else {\n"
                  "          let runBase = buf.baseAddress!.advanced(by: at)\n"
                  "          var ok = true\n"
                  "          var off = 0\n"
                  "          var gArr: [CGGlyph] = []\n"
                  "          var pArr: [CGPoint] = []\n"
                  "          if hasRichGlyphs {\n"
                  "            gArr = [CGGlyph](unsafeUninitializedCapacity: count) { gb, gc in\n"
                  "              pArr = [CGPoint](unsafeUninitializedCapacity: count) { pb, pc in\n"
                  "                advances = [CGFloat](unsafeUninitializedCapacity: count) { ab, ac in\n"
                  "                  sourceStarts = [Int](unsafeUninitializedCapacity: count) { sb, sc in\n"
                  "                    sourceEnds = [Int](unsafeUninitializedCapacity: count) { eb, ec in\n"
                  "                      var written = 0\n"
                  "                      while written < count {\n"
                  "                        let gid = UInt16(\n"
                  "                          littleEndian: runBase.loadUnaligned(fromByteOffset: off, "
                  "as: UInt16.self))\n"
                  "                        let xf = Float(\n"
                  "                          bitPattern: UInt32(\n"
                  "                            littleEndian: runBase.loadUnaligned(\n");
    put_text(out, "                              fromByteOffset: off + 2, as: UInt32.self)))\n"
                  "                        let yf = Float(\n"
                  "                          bitPattern: UInt32(\n"
                  "                            littleEndian: runBase.loadUnaligned(\n"
                  "                              fromByteOffset: off + 6, as: UInt32.self)))\n"
                  "                        let af = Float(\n"
                  "                          bitPattern: UInt32(\n"
                  "                            littleEndian: runBase.loadUnaligned(\n"
                  "                              fromByteOffset: off + 10, as: UInt32.self)))\n"
                  "                        let s0 = Int(\n"
                  "                          UInt32(\n"
                  "                            littleEndian: runBase.loadUnaligned(\n"
                  "                              fromByteOffset: off + 14, as: UInt32.self)))\n"
                  "                        let s1 = Int(\n"
                  "                          UInt32(\n"
                  "                            littleEndian: runBase.loadUnaligned(\n"
                  "                              fromByteOffset: off + 18, as: UInt32.self)))\n"
                  "                        if !xf.isFinite || !yf.isFinite || !af.isFinite\n"
                  "                          || s0 < 0 || s0 > s1 || s1 > textByteLen\n"
                  "                        {\n"
                  "                          ok = false\n"
                  "                          break\n"
                  "                        }\n"
                  "                        gb[written] = CGGlyph(gid)\n"
                  "                        pb[written] = CGPoint(x: CGFloat(xf), y: CGFloat(yf))\n"
                  "                        ab[written] = CGFloat(af)\n"
                  "                        sb[written] = s0\n"
                  "                        eb[written] = s1\n");
    put_format(out, "                        off += {}\n",
               s->glyph_v2);
    put_text(out, "                        written += 1\n"
                  "                      }\n"
                  "                      gc = written\n"
                  "                      pc = written\n"
                  "                      ac = written\n"
                  "                      sc = written\n"
                  "                      ec = written\n"
                  "                    }\n"
                  "                  }\n"
                  "                }\n"
                  "              }\n"
                  "            }\n"
                  "          } else {\n"
                  "            gArr = [CGGlyph](unsafeUninitializedCapacity: count) { gb, gc in\n"
                  "              pArr = [CGPoint](unsafeUninitializedCapacity: count) { pb, pc in\n"
                  "                var written = 0\n"
                  "                while written < count {\n"
                  "                  let gid = UInt16(\n"
                  "                    littleEndian: runBase.loadUnaligned(fromByteOffset: off, as: "
                  "UInt16.self))\n"
                  "                  let xf = Float(\n"
                  "                    bitPattern: UInt32(\n"
                  "                      littleEndian: runBase.loadUnaligned(\n"
                  "                        fromByteOffset: off + 2, as: UInt32.self)))\n"
                  "                  let yf = Float(\n"
                  "                    bitPattern: UInt32(\n"
                  "                      littleEndian: runBase.loadUnaligned(\n"
                  "                        fromByteOffset: off + 6, as: UInt32.self)))\n"
                  "                  if !xf.isFinite || !yf.isFinite {\n"
                  "                    ok = false\n"
                  "                    break\n"
                  "                  }\n"
                  "                  gb[written] = CGGlyph(gid)\n"
                  "                  pb[written] = CGPoint(x: CGFloat(xf), y: CGFloat(yf))\n");
    put_format(out, "                  off += {}\n",
               s->glyph_v1);
    put_text(out, "                  written += 1\n"
                  "                }\n"
                  "                gc = written\n"
                  "                pc = written\n"
                  "              }\n"
                  "            }\n"
                  "          }\n"
                  "          guard ok else { return nil }\n"
                  "          at += neededGlyphBytes\n"
                  "          glyphs = gArr\n"
                  "          positions = pArr\n"
                  "        }\n"
                  "        runs.append(\n"
                  "          GlyphRun(\n"
                  "            faceIndex: faceIndex,\n"
                  "            sizeBits: sizeBits,\n"
                  "            colorRgba: colorRgba,\n"
                  "            decorations: decorations,\n"
                  "            glyphs: glyphs,\n"
                  "            positions: positions,\n"
                  "            advances: advances,\n"
                  "            sourceStarts: sourceStarts,\n"
                  "            sourceEnds: sourceEnds\n"
                  "          ))\n"
                  "      }\n"
                  "      lines.append(\n"
                  "        DecodedLine(\n"
                  "          originX: originX,\n"
                  "          originY: originY,\n"
                  "          baseline: baseline,\n"
                  "          used: used,\n"
                  "          height: height,\n"
                  "          runs: runs\n"
                  "        ))\n"
                  "    }\n"
                  "    guard at == endLimit else { return nil }\n"
                  "    return DecodedDocument(version: version, lines: lines, sourceText: sourceText, "
                  "isRTL: isRTL)\n"
                  "  }\n"
                  "\n"
                  "  private static let b64Table: [UInt8] = {\n"
                  "    var t = [UInt8](repeating: 0xFF, count: 256)\n"
                  "    for i in 0..<26 {\n"
                  "      t[65 + i] = UInt8(i)\n"
                  "      t[97 + i] = UInt8(i + 26)\n"
                  "    }\n"
                  "    for d in 0..<10 {\n"
                  "      t[48 + d] = UInt8(d + 52)\n"
                  "    }\n"
                  "    t[43] = 62\n"
                  "    t[47] = 63\n"
                  "    return t\n"
                  "  }()\n"
                  "\n"
                  "  static func decodeWire(_ wire: String) -> DecodedDocument? {\n"
                  "    let decodeUTF8: (UnsafeBufferPointer<UInt8>) -> DecodedDocument? = { src in\n"
                  "      let n = src.count\n"
                  "      guard n >= 4, (n & 3) == 0 else { return nil }\n"
                  "      let pad: Int\n"
                  "      if src[n - 1] == 61 {\n"
                  "        pad = src[n - 2] == 61 ? 2 : 1\n"
                  "      } else {\n"
                  "        pad = 0\n"
                  "      }\n"
                  "      let outLen = (n >> 2) * 3 - pad\n"
                  "      var ok = true\n"
                  "      let raw = [UInt8](unsafeUninitializedCapacity: outLen) { dst, initCount in\n"
                  "        let lut = b64Table\n"
                  "        let bodyEnd = n - 4\n"
                  "        var si = 0\n"
                  "        var di = 0\n"
                  "        while si < bodyEnd {\n"
                  "          let a = lut[Int(src[si])]\n"
                  "          let b = lut[Int(src[si + 1])]\n"
                  "          let c = lut[Int(src[si + 2])]\n"
                  "          let d = lut[Int(src[si + 3])]\n"
                  "          if (a | b | c | d) >= 64 {\n"
                  "            ok = false\n"
                  "            break\n"
                  "          }\n"
                  "          dst[di] = (a << 2) | (b >> 4)\n"
                  "          dst[di + 1] = (b << 4) | (c >> 2)\n"
                  "          dst[di + 2] = (c << 6) | d\n"
                  "          si += 4\n"
                  "          di += 3\n"
                  "        }\n"
                  "        if ok {\n"
                  "          let a = lut[Int(src[bodyEnd])]\n"
                  "          let b = lut[Int(src[bodyEnd + 1])]\n"
                  "          if (a | b) >= 64 {\n"
                  "            ok = false\n"
                  "          } else if pad == 2 {\n"
                  "            if (b & 0x0F) != 0 {\n"
                  "              ok = false\n"
                  "            } else {\n"
                  "              dst[di] = (a << 2) | (b >> 4)\n"
                  "              di += 1\n"
                  "            }\n"
                  "          } else {\n");
    put_text(out, "            let c = lut[Int(src[bodyEnd + 2])]\n"
                  "            if c >= 64 {\n"
                  "              ok = false\n"
                  "            } else if pad == 1 {\n"
                  "              if (c & 0x03) != 0 {\n"
                  "                ok = false\n"
                  "              } else {\n"
                  "                dst[di] = (a << 2) | (b >> 4)\n"
                  "                dst[di + 1] = (b << 4) | (c >> 2)\n"
                  "                di += 2\n"
                  "              }\n"
                  "            } else {\n"
                  "              let d = lut[Int(src[bodyEnd + 3])]\n"
                  "              if d >= 64 {\n"
                  "                ok = false\n"
                  "              } else {\n"
                  "                dst[di] = (a << 2) | (b >> 4)\n"
                  "                dst[di + 1] = (b << 4) | (c >> 2)\n"
                  "                dst[di + 2] = (c << 6) | d\n"
                  "                di += 3\n"
                  "              }\n"
                  "            }\n"
                  "          }\n"
                  "        }\n"
                  "        initCount = di\n"
                  "      }\n"
                  "      guard ok else { return nil }\n"
                  "      return raw.withUnsafeBytes { decodeRaw($0, start: 0, length: $0.count) }\n"
                  "    }\n"
                  "    var copy = wire\n"
                  "    return copy.withUTF8(decodeUTF8)\n"
                  "  }\n"
                  "}\n");
}

static bool write_binding(struct ios_links *h, const char *name, struct slice contents) {
    struct slice path = path_join(h->dest, slice_of(name));
    struct file_error io;
    if (!file_write_text(path, contents, &io)) {
        *h->error = format("write {}: {}", path, io.text);
        return false;
    }
    return true;
}

static bool exgl_wire(struct ios_links *h) {
    static const char table[] = {
#embed "../../../scene/tables/exgl.json"
    };
    struct exgl_spec spec = {};
    struct json json;
    TRY(json_parse((struct slice){table, sizeof table}, &json, h->error));
    if (!parse_spec(json, &spec)) {
        *h->error = TEXT("scene/tables/exgl.json has an inconsistent EXGL layout");
        return false;
    }
    struct builder out = {};
    exgl_swift(&out, &spec);
    return write_binding(h, "ExglWire.swift", built(&out));
}

// apple/tool/src/build/swift_link.rs
static void module_calls(struct builder *out, bool carrier) {
    put_text(out, "void exact_app_modules_take(void *, void *, bool, void (*)(void *, uint64_t, "
                  "uint64_t, uint64_t, uint64_t, bool, uint32_t, uint32_t, const uint8_t *, size_t, "
                  "const uint8_t *, size_t), void (*)(void *, uint64_t));\n"
                  "bool exact_app_modules_live(void *, uint64_t);\n"
                  "const uint8_t *exact_app_modules_issuer(void *, uint64_t, size_t *);\n"
                  "bool exact_app_modules_publish(void *, uint64_t, const uint8_t *, size_t, bool *);\n"
                  "bool exact_app_modules_reply(void *, uint64_t, bool, const uint8_t *, size_t);\n"
                  "void exact_app_modules_elements(void *, const uint8_t *, size_t, void *, void "
                  "(*)(void *, uint32_t));\n");
    put_text(out, "bool exact_app_modules_retire(void *, uint64_t);\n");
    if (carrier)
        put_text(out, "bool exact_mac_calls_transfer(void *, void *);\n"
                      "void *exact_ibex_local_bridge_create(void);\n"
                      "void exact_ibex_local_bridge_complete(void *, uint64_t, bool, const uint8_t *, "
                      "size_t);\n"
                      "void exact_ibex_local_bridge_cancel(void *);\n"
                      "void exact_ibex_local_bridge_free(void *);\n"
                      "bool exact_ibex_carrier_call_local(void *, void *, const uint8_t *, size_t, const "
                      "uint8_t *, size_t, void *, void (*)(void *, uint64_t, const uint8_t *, size_t, "
                      "const uint8_t *, size_t), const uint8_t **, size_t *);\n");
}

static void canvas_header(struct builder *out, bool images) {
    put_text(out, "#include \"Canvas.h\"\n");
    // Only commands replayed by apple/canvas/commands.rs enter the UIKit bridge.
#define REPLAY(op) put_format(out, "#define ExactCanvas" #op " {}u\n", OP_##op)
    REPLAY(SetTransform);
    REPLAY(FillColor);
    REPLAY(StrokeColor);
    REPLAY(LineWidth);
    REPLAY(BeginPath);
    REPLAY(MoveTo);
    REPLAY(LineTo);
    REPLAY(QuadTo);
    REPLAY(CubicTo);
    REPLAY(ClosePath);
    REPLAY(Fill);
    REPLAY(Stroke);
    REPLAY(FillRect);
    REPLAY(StrokeRect);
    REPLAY(ClearRect);
#undef REPLAY
    if (images)
        put_text(out, "bool exact_canvas_waiting_on_mount(const void *);\n"
                      "bool exact_canvas_image_sizes(void *, const void *, "
                      "const ExactSceneNaturalImageSize *, size_t, const uint8_t *, size_t);\n");
}

static bool world_header(struct ios_links *h, struct builder *out) {
    struct slice header;
    TRY(ios_read(h, "world/include/exact_world.h", &header));
    put(out, header);
    if (!h->captured)
        put_text(out, "bool exact_session_set_surface_record(void *, const uint8_t *, size_t, "
                      "const uint8_t *, size_t);\n"
                      "     bool exact_session_take_surface_message(void *, const uint8_t **, size_t *, "
                      "const uint8_t **, size_t *);\n");
    if (h->contact_surfaces.count) {
        TRY(ios_read(h, "world/include/exact_world_contacts.h", &header));
        put(out, header);
    }
    if (h->surfaces) {
        TRY(ios_read(h, "world/include/exact_world_surface.h", &header));
        put(out, header);
        if (!h->captured)
            put_text(out, "const uint8_t *exact_session_surface_args(void *, uint32_t, uint32_t, "
                          "size_t *, uint32_t *);\n");
    }
    return true;
}

static bool include_header(struct ios_links *h, struct builder *out, const char *relative) {
    struct slice path;
    struct file_error io;
    if (!path_canonical(path_join(h->root, slice_of(relative)), &path, &io)) {
        *h->error = format("resolve {}: {}", relative, io.text);
        return false;
    }
    put_format(out, "#include \"{}\"\n", path);
    return true;
}

bool ios_bridge(struct ios_links *h) {
    struct builder bridge = {};
    // C publishes the full field row, so the Swift importer needs its length field even in a fieldless app.
    if (h->popover_side)
        put_text(&bridge, "#define EXACT_POPOVER_SIDE 1\n");
    if (h->background_layers)
        put_text(&bridge, "#define EXACT_BACKGROUND_LAYERS 1\n");
    put_text(&bridge, "#include \"Session.h\"\n#include \"Links.h\"\n#include \"Clock.h\"\n");
    if (h->resident)
        TRY(include_header(h, &bridge, "apple/development/Host.h"));
    if (h->app_modules)
        module_calls(&bridge, h->ibex_carrier);
    if (h->resident && h->app_modules)
        TRY(include_header(h, &bridge, "apple/development/AppCalls.h"));
    if (h->canvas)
        canvas_header(&bridge, h->images);
    if (h->worlds || h->surfaces)
        TRY(world_header(h, &bridge));
    if (h->sdui)
        TRY(include_header(h, &bridge, "sdui/include/exact_sdui.h"));
    if (h->tier2_text)
        TRY(exgl_wire(h));
    return write_binding(h, "Bridge.h", built(&bridge));
}
