use super::*;

impl Parser<'_> {
    pub(in super::super) fn request_method(&mut self) -> R<String> {
        match self.peek_kind().clone() {
            TokenKind::Ident(m)
                if matches!(m.as_str(), "GET" | "POST" | "PUT" | "PATCH" | "DELETE") =>
            {
                self.next();
                Ok(m)
            }
            other => self.err(
                "syntax-expected-step",
                format!(
                    "a request takes a method (GET, POST, PUT, PATCH or DELETE), found {}",
                    describe(&other)
                ),
            ),
        }
    }

    /// `file "photo.jpg" [bytes START END]` after the URL of `expect request`.
    pub(super) fn sent_file(&mut self) -> R<Option<crate::SentFile>> {
        if !self.at_ident("file") {
            return Ok(None);
        }
        self.next();
        let path = self.str_lit("the file that the request sends")?;
        let mut range = None;
        if self.at_ident("bytes") {
            self.next();
            let (start, end) = (self.byte_offset()?, self.byte_offset()?);
            if start > end {
                return self.err(
                    "syntax-expected-step",
                    "`bytes START END` needs a START that is not after END",
                );
            }
            range = Some((start, end));
        }
        Ok(Some(crate::SentFile { path, range }))
    }

    fn byte_offset(&mut self) -> R<u64> {
        const MAX_SAFE_INTEGER: f64 = 9_007_199_254_740_991.;
        match *self.peek_kind() {
            TokenKind::Number(n) if n.fract() == 0. && (0. ..=MAX_SAFE_INTEGER).contains(&n) => {
                self.next();
                Ok(n as u64)
            }
            _ => self.err(
                "syntax-expected-step",
                "`bytes` takes two whole numbers: the first byte to compare, and the one after the last",
            ),
        }
    }

    /// `request METHOD "/path" [json] [as persona]` (LLP 1116.006 D8): a
    /// write through the app's server as another person, by the driver.
    pub(super) fn request_step(&mut self, span: Span) -> R<Step> {
        let method = self.request_method()?;
        let path = self.launch_str("request", "a path under the app's server, as \"/items\",")?;
        if !(path.starts_with('/') || path.starts_with("http://") || path.starts_with("https://")) {
            return Err(SyntaxError {
                id: "syntax-expected-step",
                message: format!("`request` takes a path under the app's server, starting with `/` (\"/items\"), or a whole URL, not {path:?}"),
                span,
            });
        }
        // Any JSON value; `as` and `expect`, the only other words after the
        // path, are not JSON.
        let body = match self.peek_kind() {
            TokenKind::Punct("{" | "[" | "-") | TokenKind::Str(_) | TokenKind::Number(_) => {
                Some(self.json_value(false)?)
            }
            TokenKind::Ident(w) if matches!(w.as_str(), "true" | "false" | "null") => {
                Some(self.json_value(false)?)
            }
            _ => None,
        };
        let persona = if self.at_ident("as") {
            self.next();
            match self.peek_kind().clone() {
                TokenKind::Ident(w) | TokenKind::Str(w) if !w.is_empty() => {
                    self.next();
                    Some(w)
                }
                other => {
                    return self.err(
                        "syntax-expected-step",
                        format!(
                            "`as` takes the name of the person who sends the request, as `as grace` (`as \"token-grace\"`), found {}",
                            describe(&other)
                        ),
                    )
                }
            }
        } else {
            None
        };
        // LLP 1116.010 D3: `expect 409`, the status a refusal answers.
        let status = if self.at_ident("expect") {
            self.next();
            match self.peek_kind().clone() {
                TokenKind::Number(n) if n.fract() == 0.0 && (100.0..=599.0).contains(&n) => {
                    self.next();
                    Some(n as u16)
                }
                other => {
                    return self.err(
                        "syntax-expected-step",
                        format!(
                            "`expect` takes the status the server must answer, as `expect 409`, found {}",
                            describe(&other)
                        ),
                    )
                }
            }
        } else {
            None
        };
        Ok(Step::Request {
            method,
            path,
            body,
            persona,
            status,
            span,
        })
    }
}
