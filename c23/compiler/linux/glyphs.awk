# host/linux/build.rs, for the full-cell bitmap strike in host/linux/fonts.
function refuse(reason) {
    print FILENAME ":" FNR ": " reason > "/dev/stderr"
    failed = 1
    exit 1
}
$1 == "FONT_ASCENT" { ascent = $2 }
$1 == "FONT_DESCENT" { descent = $2 }
$1 == "CHARS" {
    if (ascent < 1 || descent < 0 || $2 != 95)
        refuse("expected one cell per printable ASCII character")
    height = ascent + descent
    print "enum { GLYPH_ASCENT = " ascent ", GLYPH_LINE = " height " };"
    print "static const struct glyph { uint8_t advance; uint16_t rows[GLYPH_LINE]; } glyphs[] = {"
}
$1 == "ENCODING" { code = $2 }
$1 == "DWIDTH" { advance = $2 }
$1 == "BBX" {
    if ($2 != 16 || $3 != height || $4 != 0 || $5 != -descent)
        refuse("expected a full 16-column cell")
    cell = 1
}
$1 == "BITMAP" {
    if (code != 32 + count || !cell || advance < 1 || advance > 255)
        refuse("expected sequential glyphs with an advance and a cell")
    printf "    {%d, {", advance
    for (row = 0; row < height; row++) {
        if (getline != 1 || length($0) != 4 || $0 !~ /^[[:xdigit:]]+$/)
            refuse("expected a 16-bit glyph row")
        printf "%s0x%s", row ? ", " : "", $0
    }
    if (getline != 1 || $1 != "ENDCHAR")
        refuse("expected the end of the glyph")
    print "}},"
    count++
    cell = advance = 0
}
END {
    if (failed) exit 1
    if (count != 95) refuse("missing glyphs")
    print "};"
}
