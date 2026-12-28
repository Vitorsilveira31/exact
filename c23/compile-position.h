// View and route templates resume at their original source position.
typedef struct {
    char *p, *cursor;
    int line, indent;
    const char *path;
    char *limit;
} Position;
static Position position(void) { return (Position){p, cursor, line, indent, path, limit}; }
static void restore(Position at) {
    p = at.p;
    cursor = at.cursor;
    line = at.line;
    indent = at.indent;
    path=at.path;
    limit=at.limit;
}
