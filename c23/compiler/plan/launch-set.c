// plan/src/launch_set.rs
#include "plan.h"

// launch_set.rs:735-852
bool launch_set_is_readonly_graphql_document(struct slice doc) {
    uint32_t i = slice_starts(doc, TEXT("\xEF\xBB\xBF")) ? 3 : 0;
    size_t depth = 0;
    bool has_query = false;
    while (i < doc.length) {
        unsigned char b = doc.at[i];
        // Whitespace and GraphQL insignificant commas.
        if (b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == ',') {
            i++;
            continue;
        }
        // Comments `# ... \n`.
        if (b == '#') {
            while (i < doc.length && doc.at[i] != '\n' && doc.at[i] != '\r')
                i++;
            continue;
        }
        // Block string `""" ... """` or quoted string `"..."`.
        if (b == '"') {
            if (slice_starts(slice_from(doc, i), TEXT("\"\"\""))) {
                i += 3;
                bool closed = false;
                while (i < doc.length) {
                    // Per GraphQL Spec (October 2021 §2.9.4), `\"""` is the only escape
                    // sequence in a block string and `\` does not escape `\`.
                    if (slice_starts(slice_from(doc, i), TEXT("\\\"\"\""))) {
                        i += 4;
                        continue;
                    }
                    if (slice_starts(slice_from(doc, i), TEXT("\"\"\""))) {
                        i += 3;
                        closed = true;
                        break;
                    }
                    i++;
                }
                if (!closed)
                    return false;
            } else {
                i++;
                bool closed = false;
                while (i < doc.length) {
                    if (doc.at[i] == '\\') {
                        if (i + 1 >= doc.length)
                            return false;
                        i += 2;
                        continue;
                    }
                    if (doc.at[i] == '"') {
                        i++;
                        closed = true;
                        break;
                    }
                    i++;
                }
                if (!closed)
                    return false;
            }
            continue;
        }
        if (b == '{') {
            if (depth == 0)
                has_query = true;
            depth++;
            i++;
            continue;
        }
        if (b == '}') {
            if (depth == 0)
                return false;
            depth--;
            i++;
            continue;
        }
        if (b == '(' || b == '[') {
            depth++;
            i++;
            continue;
        }
        if (b == ')' || b == ']') {
            if (depth == 0)
                return false;
            depth--;
            i++;
            continue;
        }
        // Identifier token.
        if (is_ascii_letter(b) || b == '_') {
            uint32_t start = i;
            while (i < doc.length && (is_ascii_alphanumeric(doc.at[i]) || doc.at[i] == '_'))
                i++;
            if (depth == 0) {
                struct slice word = slice_range(doc, start, i);
                if (slice_is(word, "query"))
                    has_query = true;
                else if (slice_in(word, "mutation", "subscription"))
                    return false;
            }
            continue;
        }
        i++;
    }
    return depth == 0 && has_query;
}
