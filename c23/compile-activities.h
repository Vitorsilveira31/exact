// The Android projection in apps/activity-fixture/app.json shows these
// five fields. Parse each value as an expression in the original send.
static char *optional_arg(Type type) {
    if (take("none")) return type == STRING ? "\"\"" : "-1";
    need("some");
    need("(");
    char *value = as(expression(0), type);
    need(")");
    return value;
}
static char *activity_send(int reply, const char *op) {
    bool start = eq(op, "startActivity"), update = eq(op, "updateActivity");
    char *key = as(expression(0), STRING);
    need(",");
    if(caltrain) {
        Expr obj=expression(0);
        if(obj.type<RECORD || obj.type>=ARRAY)fail("expected activity record");
        if(!update && !start){need(",");need("\"immediate\"");}
        return format("train_activity(&pending.activities,&pending.replies[%d],%d,%d,%s,%s);",
           reply,reply,start?1:update?2:3,key,obj.code);
    }
    Type t = record_type();
    provider_shape(t, "FixtureState", 5);
    const char *fields[] = {"label", "detail", "short", "at", "done"};
    char *values[5] = {0};
    need("(");
    for (int j = 0; j < 5; ++j) {
        if (j) need(",");
        char *field = name();
        int k = 0;
        while (k < 5 && !eq(fields[k], field))
            ++k;
        if (k == 5 || values[k]) fail("unknown or duplicate activity field");
        Type field_type = k < 3 ? STRING : NUMBER;
        provider_field(t, field, (Type)(field_type | (k ? OPTIONAL : 0)));
        need("=");
        time_value = k == 3;
        values[k] = k ? optional_arg(field_type) : as(expression(0), STRING);
        time_value = false;
    }
    need(")");
    char *alert = "\"\"", *code = start ? "1" : "2";
    if (update) {
        need(",");
        alert = optional_arg(STRING);
        need(",");
        need("none");
    } else if (!start) {
        need(",");
        if (take("\"immediate\""))
            code = "3";
        else {
            need("\"default\"");
            code = "4";
        }
    }
    return format(
        "activity_request(&pending.activities,&pending.replies[%d],%d,%s,%s,%s,%s,%s,%s,%s,%s);", reply,
        reply, code, key, values[0], values[1], values[2], values[3], values[4], alert);
}
