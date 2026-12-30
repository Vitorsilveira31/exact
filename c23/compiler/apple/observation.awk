# Follow the records reachable from Revision and Sides. Derive C offsets from
# the corresponding members of scene_revision and scene_sides.
function refuse(what) {
    print "Unknown scene declaration: " what > "/dev/stderr"
    failed = 1
    exit 1
}

# Serde writes the variant identifier. The role's public spelling can differ.
/^pub enum (Role|Tier) \{$/ {
    variants = $3
    print "static const char *const fixture_" variants "[] = {"
    next
}
variants && /^}/ {
    variants = ""
    print "};"
    next
}
variants {
    if ($0 !~ /^[[:alnum:]_]+ = [0-9]+,$/) refuse($0)
    sub(/,$/, "", $3)
    print "    [" $3 "] = \"" $1 "\","
    next
}

/^pub struct [[:alnum:]_]+ \{$/ {
    record = $3
    next
}
/^}/ { record = "" }
!record || /^\/\// || /^$/ { next }
/^#\[serde\(default/ {
    fallback = "true"
    if (/is_zero/) skip = "field_zero"
    else if (/Vec::is_empty/) skip = "serde_is_empty"
    else if ($0 != "#[serde(default)]") refuse($0)
    next
}
/^pub [[:alnum:]_]+: .*,$/ {
    name = substr($2, 1, length($2) - 1)
    slot = record SUBSEP (++count[record])
    member[slot] = name
    sub(/^pub [[:alnum:]_]+: /, "")
    sub(/,$/, "")
    value[slot] = $0
    zero[slot] = fallback ? fallback : "false"
    omit[slot] = skip ? skip : "nullptr"
    fallback = skip = ""
    next
}
{ refuse($0) }

function describe(r, path,    i, k, t, n, seq, subpath, size, field, content) {
    if (r ~ /^(u8|u32|u64|i64|f32)$/) return "&serde_" r
    if (r == "Sparse") {
        describe("SparseSides", "struct sparse_sides")
        return "&fixture_sparse"
    }
    if (!count[r]) refuse(r)
    if (seen[r]++) return "&fixture_" r
    print "typedef " path " fixture_type_" r ";"
    for (i = 1; i <= count[r]; ++i) {
        k = r SUBSEP i
        t = value[k]
        n = member[k]
        seq = ""
        subpath = "((fixture_type_" r " *)nullptr)->" n
        if (t ~ /^(Vec|Rows)<.*>$/) {
            seq = t ~ /^Vec/ ? "VECTOR" : "ROWS"
            sub(/^[^<]*</, "", t)
            sub(/>$/, "", t)
            subpath = subpath ".at[0]" (seq == "ROWS" ? ".value.first" : "")
        } else if (t ~ /^\[.*; [0-9]+\]$/) {
            seq = "FIXED"
            size = t
            sub(/^.*; /, "", size)
            sub(/\]$/, "", size)
            sub(/^\[/, "", t)
            sub(/;.*/, "", t)
            subpath = subpath ".at[0]"
        }
        field = describe(t, "typeof(" subpath ")")
        if (seq) field = seq "(" r ", " n ", " field (seq == "FIXED" ? ", " size : "") ")"
        content = content "    MEMBER(" r ", " n ", " field ", " zero[k] ", " omit[k] "),\n"
    }
    print "RECORD(" r ", " count[r] ",\n" content ");"
    return "&fixture_" r
}
END {
    if (failed) exit 1
    describe("Revision", "struct scene_revision")
    describe("Sides", "struct scene_sides")
}
