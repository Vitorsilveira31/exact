// session/src/client.rs and session/src/test_driver.rs
bool cli_session_wait_test_data(struct session_client *client, struct json *diagnostic) {
    struct json wait = OBJECT({TEXT("until"), json_text(TEXT("test_data"))},
                              {TEXT("within_ms"), json_u64(30000)});
    struct json op = OBJECT({TEXT("wait"), wait});
    struct json held = {};
    if (!call_variant(client, op, TEXT("held"), &held, diagnostic))
        return false;
    if (held.kind != JSON_STRING) {
        *diagnostic = internal_diag(TEXT("the session returned a non-string held wait answer"));
        return false;
    }
    return true;
}
