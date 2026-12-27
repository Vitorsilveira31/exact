static int history_site = -1;
static Type history_provider(int i) {
    if (history_site >= 0) fail("duplicate synthetic history");
    history_site = i;
    Type expected[] = {NUMBER, NUMBER, NUMBER, STRING, NUMBER, BOOL, STRING | OPTIONAL};
    char *args = "";
    for (int j = 0; j < 7; ++j) {
        if (j) need(",");
        args = format("%s%s%s", args, j ? "," : "", as(expression(0), expected[j]));
    }
    Type result = provider_result();
    provider_shape(result, "History", 9);
    Shape *s = &shapes[result - RECORD];
    Type row = NUMBER;
    for (int j = 0; j < s->count; ++j)
        if (eq(s->fields[j], "rows")) row = (Type)(s->types[j] & ~ARRAY);
    if (row < RECORD || row >= ARRAY) fail("expected message rows");
    provider_shape(row, "Message", 5);
    provider_field(row, "id", STRING);
    provider_field(row, "sender", STRING);
    provider_field(row, "body", STRING);
    provider_field(row, "meta", STRING);
    provider_field(row, "outgoing", BOOL);
    provider_field(result, "rows", row | ARRAY);
    provider_field(result, "materialized", NUMBER);
    provider_field(result, "revision", NUMBER);
    provider_field(result, "changed", NUMBER);
    provider_field(result, "bodyBytes", NUMBER);
    provider_field(result, "earlier", STRING);
    provider_field(result, "later", STRING);
    provider_field(result, "hasEarlier", BOOL);
    provider_field(result, "hasLater", BOOL);
    shapes[row - RECORD].period = -1;
    provider_reads[i] = format("history_read(%s)", args);
    return result;
}
