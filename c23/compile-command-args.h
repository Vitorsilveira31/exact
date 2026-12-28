// Only literal arguments are constrained here. The host handles computed
// values. Inspect the source before field_init consumes the full expression.
static bool command_literal_end(int groups) {
    while (groups-- > 0) if (!take(")")) return false;
    space();
    return *p==',' || *p==')';
}
static bool command_number(double *value) {
    bool negative=false;
    int groups=0;
    while (take("-") || take("(")) {
        if (p[-1]=='-') negative=!negative;
        else ++groups;
    }
    if (!digit(*p)) return false;
    *value=strtod(p,&p);
    if (negative) *value=-*value;
    while (groups-- > 0) if (!take(")")) return false;
    space();
    return true;
}
static void check_sound_range(const char *key) {
    double low, high;
    if (eq(key,"gain")) { low=0; high=1; }
    else if (eq(key,"playbackRate")) { low=0.25; high=4; }
    else if (eq(key,"pan")) { low=-1; high=1; }
    else return;
    char *start=p;
    double n;
    if (command_number(&n) && command_literal_end(0) && (n<low || n>high))
        fail("[type-play-sound] %s must be between %g and %g",key,low,high);
    p=start;
}
static void check_sound_source(void) {
    char *start=p;
    int groups=0;
    while (take("(")) ++groups;
    if (*p=='"') {
        char *src=string();
        if (command_literal_end(groups)) {
            int i=0;
            while (i<sound_count && !eq(src,declared_sounds[i])) ++i;
            if (i==sound_count) fail("[type-sound-undeclared] declare the sound before playing it");
        }
    }
    p=start;
}

// MIDI 1.0 message lengths from contract/types/src/checks/midi.rs. A single
// computed item makes the whole list the host's responsibility.
static void check_midi_literal(void) {
    int groups=0;
    while (take("(")) ++groups;
    if (!take("[")) return;
    bool invalid=false, empty=true;
    int remaining=0;
    while (!take("]")) {
        double n;
        if (!command_number(&n)) return;
        empty=false;
        if (!(n>=0 && n<=255 && n==(int)n)) invalid=true;
        else if (remaining) {
            if (n>=128) invalid=true;
            --remaining;
        } else if ((n>=0x80 && n<=0xbf) || (n>=0xe0 && n<=0xef) || n==0xf2) remaining=2;
        else if ((n>=0xc0 && n<=0xdf) || n==0xf1 || n==0xf3) remaining=1;
        else if (!(n==0xf6 || n==0xf8 || (n>=0xfa && n<=0xfc) || n==0xfe || n==0xff)) invalid=true;
        if (*p!=']' && !take(",")) return;
    }
    if (command_literal_end(groups) && (invalid || empty || remaining))
        fail("[type-send-midi] expected whole MIDI 1.0 messages with explicit status bytes");
}
static char *haptic_field(void);
