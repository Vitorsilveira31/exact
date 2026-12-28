// The optional unit and style are literal Contract vocabulary. Parse them
// here so a host only ships the formatting code used by the program.
static bool elapsed_used,duration_used,relative_used,timestamp_used;

static Expr elapsed_call(bool relative) {
    char *ms=as(expression(0),NUMBER);
    number_formats=elapsed_used=true;
    if (relative) {
        relative_used=true;
        int i=-1;
        if (take(",")) {
            static const char *units[]={"\"seconds\"","\"minutes\"","\"hours\"","\"days\"","\"months\"","\"years\""};
            for (i=0;i<6 && !take(units[i]);++i) {}
            if (i==6) fail("relativeTime expects a plural unit from seconds through years");
        }
        need(")");
        return (Expr){STRING,format("relative_time(%s,%s,%d)",buffer(),ms,i)};
    }
    duration_used=true;
    need(",");
    bool full=take("\"long\"");
    if (!full) need("\"short\"");
    int unit=0;
    if (take(",")) {
        if (take("\"minutes\"")) unit=1;
        else if (take("\"hours-minutes-seconds\"")) unit=2;
        else need("\"hours-minutes\"");
    }
    need(")");
    return (Expr){STRING,format("duration_text(%s,%s,%d,%d)",buffer(),ms,full,unit)};
}

static Expr timestamp_call(void) {
    char *day=as(expression(0),STRING);
    need(",");
    char *time=as(expression(0),STRING);
    need(",");
    char *zone=as(expression(0),STRING);
    need(")");
    char literal[CAP];
    if (decoded_bytes(zone,literal)) {
        if (!known_zone(literal))
            return (Expr){NUMBER|OPTIONAL,format("((void)(%s),(void)(%s),(const Json *)NULL)",day,time)};
    } else dynamic_zones=true;
    if (builder_count>=256) fail("too many calendar values");
    dates_used=utc_offsets=timestamp_used=true;
    return (Expr){NUMBER|OPTIONAL,format("timestamp_at(&objects[%d].root,%s,%s,%s)",builder_count++,day,time,zone)};
}
