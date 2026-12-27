// Shared by the private Stream Fixture and Large Live List loopback tests.
static bool send_bytes(GOutputStream *out, const void *data, gsize length) {
    return g_output_stream_write_all(out, data, length, NULL, NULL, NULL);
}

static void upgrade_websocket(GOutputStream *out, const char *key) {
    // RFC 6455 handshake for libcurl's standard client.
    char *challenge = g_strconcat(key, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", NULL);
    GChecksum *hash = g_checksum_new(G_CHECKSUM_SHA1);
    g_checksum_update(hash, (const guchar *)challenge, -1);
    g_free(challenge);
    guchar bytes[20];
    gsize length = sizeof bytes;
    g_checksum_get_digest(hash, bytes, &length);
    g_checksum_free(hash);
    char *accept = g_base64_encode(bytes, length);
    char *headers = g_strdup_printf("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                                    "Connection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", accept);
    send_bytes(out, headers, strlen(headers));
    g_free(headers);
    g_free(accept);
}
