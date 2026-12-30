// Compact Unicode property tables (LLP 1186 E6, E7).
#ifndef COMPILER_TEXT_TABLES_H
#define COMPILER_TEXT_TABLES_H
#include "../base/common.h"

enum bidi_class : uint8_t {
    BIDI_CLASS_AL,
    BIDI_CLASS_AN,
    BIDI_CLASS_B,
    BIDI_CLASS_BN,
    BIDI_CLASS_CS,
    BIDI_CLASS_EN,
    BIDI_CLASS_ES,
    BIDI_CLASS_ET,
    BIDI_CLASS_FSI,
    BIDI_CLASS_L,
    BIDI_CLASS_LRE,
    BIDI_CLASS_LRI,
    BIDI_CLASS_LRO,
    BIDI_CLASS_NSM,
    BIDI_CLASS_ON,
    BIDI_CLASS_PDF,
    BIDI_CLASS_PDI,
    BIDI_CLASS_R,
    BIDI_CLASS_RLE,
    BIDI_CLASS_RLI,
    BIDI_CLASS_RLO,
    BIDI_CLASS_S,
    BIDI_CLASS_WS,
};

enum grapheme_break_class : uint8_t {
    GRAPHEME_BREAK_CLASS_CONTROL,
    GRAPHEME_BREAK_CLASS_CR,
    GRAPHEME_BREAK_CLASS_EXTEND,
    GRAPHEME_BREAK_CLASS_L,
    GRAPHEME_BREAK_CLASS_LF,
    GRAPHEME_BREAK_CLASS_LV,
    GRAPHEME_BREAK_CLASS_LVT,
    GRAPHEME_BREAK_CLASS_PREPEND,
    GRAPHEME_BREAK_CLASS_REGIONAL_INDICATOR,
    GRAPHEME_BREAK_CLASS_SPACING_MARK,
    GRAPHEME_BREAK_CLASS_T,
    GRAPHEME_BREAK_CLASS_V,
    GRAPHEME_BREAK_CLASS_OTHER,
    GRAPHEME_BREAK_CLASS_ZWJ,
    GRAPHEME_BREAK_CLASS_E_BASE,
    GRAPHEME_BREAK_CLASS_E_BASE_GAZ,
    GRAPHEME_BREAK_CLASS_E_MODIFIER,
    GRAPHEME_BREAK_CLASS_GLUE_AFTER_ZWJ,
};

enum indic_conjunct_break : uint8_t {
    INDIC_CONJUNCT_BREAK_CONSONANT,
    INDIC_CONJUNCT_BREAK_EXTEND,
    INDIC_CONJUNCT_BREAK_LINKER,
    INDIC_CONJUNCT_BREAK_NONE,
};

enum line_break_class : uint8_t {
    LINE_BREAK_CLASS_AI,
    LINE_BREAK_CLASS_AK,
    LINE_BREAK_CLASS_AL,
    LINE_BREAK_CLASS_AP,
    LINE_BREAK_CLASS_AS,
    LINE_BREAK_CLASS_B2,
    LINE_BREAK_CLASS_BA,
    LINE_BREAK_CLASS_BB,
    LINE_BREAK_CLASS_BK,
    LINE_BREAK_CLASS_CB,
    LINE_BREAK_CLASS_CJ,
    LINE_BREAK_CLASS_CL,
    LINE_BREAK_CLASS_CM,
    LINE_BREAK_CLASS_CP,
    LINE_BREAK_CLASS_CR,
    LINE_BREAK_CLASS_EB,
    LINE_BREAK_CLASS_EM,
    LINE_BREAK_CLASS_EX,
    LINE_BREAK_CLASS_GL,
    LINE_BREAK_CLASS_H2,
    LINE_BREAK_CLASS_H3,
    LINE_BREAK_CLASS_HH,
    LINE_BREAK_CLASS_HL,
    LINE_BREAK_CLASS_HY,
    LINE_BREAK_CLASS_ID,
    LINE_BREAK_CLASS_IN,
    LINE_BREAK_CLASS_IS,
    LINE_BREAK_CLASS_JL,
    LINE_BREAK_CLASS_JT,
    LINE_BREAK_CLASS_JV,
    LINE_BREAK_CLASS_LF,
    LINE_BREAK_CLASS_NL,
    LINE_BREAK_CLASS_NS,
    LINE_BREAK_CLASS_NU,
    LINE_BREAK_CLASS_OP,
    LINE_BREAK_CLASS_PO,
    LINE_BREAK_CLASS_PR,
    LINE_BREAK_CLASS_QU,
    LINE_BREAK_CLASS_RI,
    LINE_BREAK_CLASS_SA,
    LINE_BREAK_CLASS_SG,
    LINE_BREAK_CLASS_SP,
    LINE_BREAK_CLASS_SY,
    LINE_BREAK_CLASS_VF,
    LINE_BREAK_CLASS_VI,
    LINE_BREAK_CLASS_WJ,
    LINE_BREAK_CLASS_XX,
    LINE_BREAK_CLASS_ZW,
    LINE_BREAK_CLASS_ZWJ,
};

enum east_asian_width : uint8_t {
    EAST_ASIAN_WIDTH_A,
    EAST_ASIAN_WIDTH_F,
    EAST_ASIAN_WIDTH_H,
    EAST_ASIAN_WIDTH_N,
    EAST_ASIAN_WIDTH_NA,
    EAST_ASIAN_WIDTH_W,
};

enum gen_script_script : uint8_t {
    GEN_SCRIPT_SCRIPT_ADLAM,
    GEN_SCRIPT_SCRIPT_CAUCASIAN_ALBANIAN,
    GEN_SCRIPT_SCRIPT_AHOM,
    GEN_SCRIPT_SCRIPT_ARABIC,
    GEN_SCRIPT_SCRIPT_IMPERIAL_ARAMAIC,
    GEN_SCRIPT_SCRIPT_ARMENIAN,
    GEN_SCRIPT_SCRIPT_AVESTAN,
    GEN_SCRIPT_SCRIPT_BALINESE,
    GEN_SCRIPT_SCRIPT_BAMUM,
    GEN_SCRIPT_SCRIPT_BASSA_VAH,
    GEN_SCRIPT_SCRIPT_BATAK,
    GEN_SCRIPT_SCRIPT_BENGALI,
    GEN_SCRIPT_SCRIPT_BERIA_ERFE,
    GEN_SCRIPT_SCRIPT_BHAIKSUKI,
    GEN_SCRIPT_SCRIPT_BOPOMOFO,
    GEN_SCRIPT_SCRIPT_BRAHMI,
    GEN_SCRIPT_SCRIPT_BRAILLE,
    GEN_SCRIPT_SCRIPT_BUGINESE,
    GEN_SCRIPT_SCRIPT_BUHID,
    GEN_SCRIPT_SCRIPT_CHAKMA,
    GEN_SCRIPT_SCRIPT_CANADIAN_ABORIGINAL,
    GEN_SCRIPT_SCRIPT_CARIAN,
    GEN_SCRIPT_SCRIPT_CHAM,
    GEN_SCRIPT_SCRIPT_CHEROKEE,
    GEN_SCRIPT_SCRIPT_CHORASMIAN,
    GEN_SCRIPT_SCRIPT_COPTIC,
    GEN_SCRIPT_SCRIPT_CYPRO_MINOAN,
    GEN_SCRIPT_SCRIPT_CYPRIOT,
    GEN_SCRIPT_SCRIPT_CYRILLIC,
    GEN_SCRIPT_SCRIPT_DEVANAGARI,
    GEN_SCRIPT_SCRIPT_DIVES_AKURU,
    GEN_SCRIPT_SCRIPT_DOGRA,
    GEN_SCRIPT_SCRIPT_DESERET,
    GEN_SCRIPT_SCRIPT_DUPLOYAN,
    GEN_SCRIPT_SCRIPT_EGYPTIAN_HIEROGLYPHS,
    GEN_SCRIPT_SCRIPT_ELBASAN,
    GEN_SCRIPT_SCRIPT_ELYMAIC,
    GEN_SCRIPT_SCRIPT_ETHIOPIC,
    GEN_SCRIPT_SCRIPT_GARAY,
    GEN_SCRIPT_SCRIPT_GEORGIAN,
    GEN_SCRIPT_SCRIPT_GLAGOLITIC,
    GEN_SCRIPT_SCRIPT_GUNJALA_GONDI,
    GEN_SCRIPT_SCRIPT_MASARAM_GONDI,
    GEN_SCRIPT_SCRIPT_GOTHIC,
    GEN_SCRIPT_SCRIPT_GRANTHA,
    GEN_SCRIPT_SCRIPT_GREEK,
    GEN_SCRIPT_SCRIPT_GUJARATI,
    GEN_SCRIPT_SCRIPT_GURUNG_KHEMA,
    GEN_SCRIPT_SCRIPT_GURMUKHI,
    GEN_SCRIPT_SCRIPT_HANGUL,
    GEN_SCRIPT_SCRIPT_HAN,
    GEN_SCRIPT_SCRIPT_HANUNOO,
    GEN_SCRIPT_SCRIPT_HATRAN,
    GEN_SCRIPT_SCRIPT_HEBREW,
    GEN_SCRIPT_SCRIPT_HIRAGANA,
    GEN_SCRIPT_SCRIPT_ANATOLIAN_HIEROGLYPHS,
    GEN_SCRIPT_SCRIPT_PAHAWH_HMONG,
    GEN_SCRIPT_SCRIPT_NYIAKENG_PUACHUE_HMONG,
    GEN_SCRIPT_SCRIPT_KATAKANA_OR_HIRAGANA,
    GEN_SCRIPT_SCRIPT_OLD_HUNGARIAN,
    GEN_SCRIPT_SCRIPT_OLD_ITALIC,
    GEN_SCRIPT_SCRIPT_JAVANESE,
    GEN_SCRIPT_SCRIPT_JURCHEN,
    GEN_SCRIPT_SCRIPT_KAYAH_LI,
    GEN_SCRIPT_SCRIPT_KATAKANA,
    GEN_SCRIPT_SCRIPT_KAWI,
    GEN_SCRIPT_SCRIPT_KHAROSHTHI,
    GEN_SCRIPT_SCRIPT_KHMER,
    GEN_SCRIPT_SCRIPT_KHOJKI,
    GEN_SCRIPT_SCRIPT_KHITAN_SMALL_SCRIPT,
    GEN_SCRIPT_SCRIPT_KANNADA,
    GEN_SCRIPT_SCRIPT_KIRAT_RAI,
    GEN_SCRIPT_SCRIPT_KAITHI,
    GEN_SCRIPT_SCRIPT_TAI_THAM,
    GEN_SCRIPT_SCRIPT_LAO,
    GEN_SCRIPT_SCRIPT_LATIN,
    GEN_SCRIPT_SCRIPT_LEPCHA,
    GEN_SCRIPT_SCRIPT_LIMBU,
    GEN_SCRIPT_SCRIPT_LINEAR_A,
    GEN_SCRIPT_SCRIPT_LINEAR_B,
    GEN_SCRIPT_SCRIPT_LISU,
    GEN_SCRIPT_SCRIPT_LYCIAN,
    GEN_SCRIPT_SCRIPT_LYDIAN,
    GEN_SCRIPT_SCRIPT_MAHAJANI,
    GEN_SCRIPT_SCRIPT_MAKASAR,
    GEN_SCRIPT_SCRIPT_MANDAIC,
    GEN_SCRIPT_SCRIPT_MANICHAEAN,
    GEN_SCRIPT_SCRIPT_MARCHEN,
    GEN_SCRIPT_SCRIPT_MEDEFAIDRIN,
    GEN_SCRIPT_SCRIPT_MENDE_KIKAKUI,
    GEN_SCRIPT_SCRIPT_MEROITIC_CURSIVE,
    GEN_SCRIPT_SCRIPT_MEROITIC_HIEROGLYPHS,
    GEN_SCRIPT_SCRIPT_MALAYALAM,
    GEN_SCRIPT_SCRIPT_MODI,
    GEN_SCRIPT_SCRIPT_MONGOLIAN,
    GEN_SCRIPT_SCRIPT_MRO,
    GEN_SCRIPT_SCRIPT_MEETEI_MAYEK,
    GEN_SCRIPT_SCRIPT_MULTANI,
    GEN_SCRIPT_SCRIPT_MYANMAR,
    GEN_SCRIPT_SCRIPT_NAG_MUNDARI,
    GEN_SCRIPT_SCRIPT_NANDINAGARI,
    GEN_SCRIPT_SCRIPT_OLD_NORTH_ARABIAN,
    GEN_SCRIPT_SCRIPT_NABATAEAN,
    GEN_SCRIPT_SCRIPT_NEWA,
    GEN_SCRIPT_SCRIPT_NKO,
    GEN_SCRIPT_SCRIPT_NUSHU,
    GEN_SCRIPT_SCRIPT_OGHAM,
    GEN_SCRIPT_SCRIPT_OL_CHIKI,
    GEN_SCRIPT_SCRIPT_OL_ONAL,
    GEN_SCRIPT_SCRIPT_OLD_TURKIC,
    GEN_SCRIPT_SCRIPT_ORIYA,
    GEN_SCRIPT_SCRIPT_OSAGE,
    GEN_SCRIPT_SCRIPT_OSMANYA,
    GEN_SCRIPT_SCRIPT_OLD_UYGHUR,
    GEN_SCRIPT_SCRIPT_PALMYRENE,
    GEN_SCRIPT_SCRIPT_PAU_CIN_HAU,
    GEN_SCRIPT_SCRIPT_PROTO_CUNEIFORM,
    GEN_SCRIPT_SCRIPT_OLD_PERMIC,
    GEN_SCRIPT_SCRIPT_PHAGS_PA,
    GEN_SCRIPT_SCRIPT_INSCRIPTIONAL_PAHLAVI,
    GEN_SCRIPT_SCRIPT_PSALTER_PAHLAVI,
    GEN_SCRIPT_SCRIPT_PHOENICIAN,
    GEN_SCRIPT_SCRIPT_MIAO,
    GEN_SCRIPT_SCRIPT_INSCRIPTIONAL_PARTHIAN,
    GEN_SCRIPT_SCRIPT_REJANG,
    GEN_SCRIPT_SCRIPT_HANIFI_ROHINGYA,
    GEN_SCRIPT_SCRIPT_RUNIC,
    GEN_SCRIPT_SCRIPT_SAMARITAN,
    GEN_SCRIPT_SCRIPT_OLD_SOUTH_ARABIAN,
    GEN_SCRIPT_SCRIPT_SAURASHTRA,
    GEN_SCRIPT_SCRIPT_SEAL,
    GEN_SCRIPT_SCRIPT_SIGN_WRITING,
    GEN_SCRIPT_SCRIPT_SHAVIAN,
    GEN_SCRIPT_SCRIPT_SHARADA,
    GEN_SCRIPT_SCRIPT_SIDDHAM,
    GEN_SCRIPT_SCRIPT_SIDETIC,
    GEN_SCRIPT_SCRIPT_KHUDAWADI,
    GEN_SCRIPT_SCRIPT_SINHALA,
    GEN_SCRIPT_SCRIPT_SOGDIAN,
    GEN_SCRIPT_SCRIPT_OLD_SOGDIAN,
    GEN_SCRIPT_SCRIPT_SORA_SOMPENG,
    GEN_SCRIPT_SCRIPT_SOYOMBO,
    GEN_SCRIPT_SCRIPT_SUNDANESE,
    GEN_SCRIPT_SCRIPT_SUNUWAR,
    GEN_SCRIPT_SCRIPT_SYLOTI_NAGRI,
    GEN_SCRIPT_SCRIPT_SYRIAC,
    GEN_SCRIPT_SCRIPT_TAGBANWA,
    GEN_SCRIPT_SCRIPT_TAKRI,
    GEN_SCRIPT_SCRIPT_TAI_LE,
    GEN_SCRIPT_SCRIPT_NEW_TAI_LUE,
    GEN_SCRIPT_SCRIPT_TAMIL,
    GEN_SCRIPT_SCRIPT_TANGUT,
    GEN_SCRIPT_SCRIPT_TAI_VIET,
    GEN_SCRIPT_SCRIPT_TAI_YO,
    GEN_SCRIPT_SCRIPT_TELUGU,
    GEN_SCRIPT_SCRIPT_TIFINAGH,
    GEN_SCRIPT_SCRIPT_TAGALOG,
    GEN_SCRIPT_SCRIPT_THAANA,
    GEN_SCRIPT_SCRIPT_THAI,
    GEN_SCRIPT_SCRIPT_TIBETAN,
    GEN_SCRIPT_SCRIPT_TIRHUTA,
    GEN_SCRIPT_SCRIPT_TANGSA,
    GEN_SCRIPT_SCRIPT_TODHRI,
    GEN_SCRIPT_SCRIPT_TOLONG_SIKI,
    GEN_SCRIPT_SCRIPT_TOTO,
    GEN_SCRIPT_SCRIPT_TULU_TIGALARI,
    GEN_SCRIPT_SCRIPT_UGARITIC,
    GEN_SCRIPT_SCRIPT_VAI,
    GEN_SCRIPT_SCRIPT_VITHKUQI,
    GEN_SCRIPT_SCRIPT_WARANG_CITI,
    GEN_SCRIPT_SCRIPT_WANCHO,
    GEN_SCRIPT_SCRIPT_OLD_PERSIAN,
    GEN_SCRIPT_SCRIPT_CUNEIFORM,
    GEN_SCRIPT_SCRIPT_YEZIDI,
    GEN_SCRIPT_SCRIPT_YI,
    GEN_SCRIPT_SCRIPT_ZANABAZAR_SQUARE,
    GEN_SCRIPT_SCRIPT_INHERITED,
    GEN_SCRIPT_SCRIPT_COMMON,
    GEN_SCRIPT_SCRIPT_UNKNOWN,
};

struct grapheme_break_class_option {
    bool some;
    enum grapheme_break_class value;
};

struct grapheme_state {
    struct grapheme_break_class_option previous;
    bool ri_odd;
    bool linker;
    bool pictographic;
    bool pictographic_zwj;
};

// The direction of a bidirectional paired bracket.
enum bidi_bracket_type : uint8_t {
    BIDI_BRACKET_TYPE_OPEN = 1,
    BIDI_BRACKET_TYPE_CLOSE = 2,
};

struct packed {
    size_t bits;
    struct u8_list data;
};

struct trie {
    size_t leaf_shift;
    size_t page_shift;
    struct packed top;
    struct packed middle;
    struct packed leaves;
    struct u32_list changes;
};

struct bidi_class_list {
    enum bidi_class *at;
    uint32_t count, room;
};

struct line_break_class_option {
    bool some;
    enum line_break_class value;
};

struct bidi_class_x23 {
    enum bidi_class at[23];
};

struct grapheme_break_class_x18 {
    enum grapheme_break_class at[18];
};

struct indic_conjunct_break_x4 {
    enum indic_conjunct_break at[4];
};

struct line_break_class_x49 {
    enum line_break_class at[49];
};

struct east_asian_width_x6 {
    enum east_asian_width at[6];
};

struct gen_script_script_x179 {
    enum gen_script_script at[179];
};

struct gen_script_script_x542 {
    enum gen_script_script at[542];
};

struct scalar_bidi_bracket_type_pair {
    uint32_t first;
    enum bidi_bracket_type second;
};

struct scalar_bidi_bracket_type_pair_option {
    bool some;
    struct scalar_bidi_bracket_type_pair value;
};

struct gen_script_script_list {
    enum gen_script_script *at;
    uint32_t count, room;
};

struct bidi_class_option_list {
    struct bidi_class_option *at;
    uint32_t count, room;
};

struct bidi_class_option {
    bool some;
    enum bidi_class value;
};

struct bidi_class_bidi_class_pair {
    enum bidi_class first;
    enum bidi_class second;
};

struct bidi_class_x128 {
    enum bidi_class at[128];
};

struct u8_bidi_bracket_type_pair {
    uint8_t first;
    enum bidi_bracket_type second;
};

struct u8_bidi_bracket_type_pair_option {
    bool some;
    struct u8_bidi_bracket_type_pair value;
};

struct line_break_class_x128 {
    enum line_break_class at[128];
};

struct gen_script_script_option {
    bool some;
    enum gen_script_script value;
};

struct grapheme_break_class_list {
    enum grapheme_break_class *at;
    uint32_t count, room;
};

struct indic_conjunct_break_list {
    enum indic_conjunct_break *at;
    uint32_t count, room;
};

struct line_break_class_list {
    enum line_break_class *at;
    uint32_t count, room;
};

struct east_asian_width_list {
    enum east_asian_width *at;
    uint32_t count, room;
};

#include "support.h"

// ---- text/tables/src/gen_bidi.rs ---------------------------------------------------------------

extern const struct bidi_class_list BIDI_VALUES;
extern const struct trie BIDI;
extern const struct trie BIDI_GLYPH;
extern const struct i32_list GLYPH_DELTAS;
// ---- text/tables/src/gen_grapheme.rs -----------------------------------------------------------

extern const struct grapheme_break_class_list GRAPHEME_VALUES;
extern const struct indic_conjunct_break_list INCB_VALUES;
extern const struct trie PICTOGRAPHIC;
extern const struct trie GEN_GRAPHEME_GRAPHEME;
// ---- text/tables/src/gen_lb.rs -----------------------------------------------------------------

extern const struct line_break_class_list LINE_BREAK_VALUES;
extern const struct east_asian_width_list WIDTH_VALUES;
extern const struct trie LINE_BREAK;
extern const struct trie GEN_LB_WIDTH;
// ---- text/tables/src/gen_script.rs -------------------------------------------------------------

extern const struct gen_script_script_list SCRIPT_VALUES;
extern const struct trie SCRIPT;
extern const struct trie SCRIPT_EXTENSIONS;
extern const struct u16_list SCRIPT_EXT_OFFSETS;
extern const struct gen_script_script_list SCRIPT_EXT_SCRIPTS;
// ---- text/tables/src/grapheme.rs ---------------------------------------------------------------

// Consumes one scalar and reports a boundary immediately before it.
bool grapheme_state_advance(struct grapheme_state *self, uint32_t ch);
// ---- text/tables/src/lib.rs --------------------------------------------------------------------

size_t packed_get(const struct packed *self, size_t index);
size_t trie_get(const struct trie *self, uint32_t ch);
// The UAX #14 line break class before rule LB1 resolution.
enum line_break_class text_tables_line_break_class(uint32_t ch);
// The UCD East Asian Width value.
enum east_asian_width text_tables_east_asian_width(uint32_t ch);
// Whether the UCD marks this code point as Extended_Pictographic.
bool text_tables_is_extended_pictographic(uint32_t ch);
// Whether the general category is unassigned (Cn).
bool text_tables_is_unassigned_cn(uint32_t ch);
// Whether the general category is initial or final punctuation (Pi or Pf).
bool text_tables_is_pi_or_pf(uint32_t ch);
// Whether the general category is a nonspacing or spacing mark (Mn or Mc).
bool text_tables_is_mn_or_mc(uint32_t ch);
// The UCD Indic Conjunct Break value.
enum indic_conjunct_break text_tables_indic_conjunct_break(uint32_t ch);
// The UCD bidirectional class.
enum bidi_class text_tables_bidi_class(uint32_t ch);
// The partner and type of a UAX #9 paired bracket.
struct scalar_bidi_bracket_type_pair_option text_tables_bidi_bracket(uint32_t ch);
// The UCD Grapheme Cluster Break value.
enum grapheme_break_class text_tables_grapheme_break_class(uint32_t ch);
// The UCD Script value.
enum gen_script_script text_tables_script(uint32_t ch);
// Script_Extensions, including the implicit singleton for a Script value.
struct gen_script_script_list text_tables_script_extensions(uint32_t ch);
#endif
