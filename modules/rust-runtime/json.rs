//! The text of a call to an app's Rust provider and of its answer (LLP 1172.008.003 D3). The build
//! compiles this file into the provider's own crate, whose lock belongs to the app, so it uses
//! only `std`.
use super::module::{base64, Fields, Json};
use std::{fmt::Write, iter::Peekable, str::Chars};

/// The arguments of a call, which are scalars and lists.
pub fn read(text: &str) -> Option<Fields> {
    Reader::fields(text)
}

pub fn write(value: &Json) -> Result<String, String> {
    let mut text = String::new();
    append(value, &mut text).ok_or("invalid number in the result")?;
    Ok(text)
}

/// Nothing when a number is infinite or NaN, which JSON cannot carry.
fn append(value: &Json, out: &mut String) -> Option<()> {
    match value {
        Json::Null | Json::Option(None) => out.push_str("null"),
        Json::Option(Some(value)) => append(value, out)?,
        Json::Bool(value) => out.push_str(if *value { "true" } else { "false" }),
        Json::Number(value) => {
            value.is_finite().then_some(())?;
            let _ = write!(out, "{value}");
        }
        Json::String(value) => quote(value, out),
        Json::Bytes(bytes, _) => quote(&base64(bytes), out),
        Json::List(items) => {
            out.push('[');
            for (index, item) in items.iter().enumerate() {
                if index > 0 {
                    out.push(',');
                }
                append(item, out)?;
            }
            out.push(']');
        }
        Json::Object(fields) => {
            out.push('{');
            for (index, (name, value)) in fields.iter().enumerate() {
                if index > 0 {
                    out.push(',');
                }
                quote(name, out);
                out.push(':');
                append(value, out)?;
            }
            out.push('}');
        }
    }
    Some(())
}

fn quote(text: &str, out: &mut String) {
    out.push('"');
    for c in text.chars() {
        match c {
            '"' | '\\' => out.extend(['\\', c]),
            '\0'..='\x1f' => {
                let _ = write!(out, "\\u{:04x}", c as u32);
            }
            _ => out.push(c),
        }
    }
    out.push('"');
}

/// Reads the record of scalars and lists that the session sends with a call.
struct Reader<'a>(Peekable<Chars<'a>>);

impl Reader<'_> {
    fn fields(text: &str) -> Option<Fields> {
        let mut reader = Reader(text.chars().peekable());
        let mut fields = Fields::new();
        reader.expect('{')?;
        if reader.token()? != '}' {
            loop {
                reader.expect('"')?;
                let name = reader.string()?;
                reader.expect(':')?;
                let value = reader.value()?;
                fields.insert(name, value);
                match reader.token()? {
                    ',' => reader.0.next(),
                    _ => break,
                };
            }
        }
        reader.expect('}')?;
        reader.token().is_none().then_some(fields)
    }

    /// The next character that is not a space, still unread.
    fn token(&mut self) -> Option<char> {
        while self.0.next_if(|c| c.is_ascii_whitespace()).is_some() {}
        self.0.peek().copied()
    }

    fn expect(&mut self, wanted: char) -> Option<()> {
        self.token();
        (self.0.next()? == wanted).then_some(())
    }

    fn value(&mut self) -> Option<Json> {
        match self.token()? {
            '"' => {
                self.0.next();
                return self.string().map(Json::String);
            }
            '[' => {
                self.0.next();
                return self.list();
            }
            _ => {}
        }
        let mut word = String::new();
        while let Some(c) = self
            .0
            .next_if(|c| !matches!(c, ',' | ']' | '}') && !c.is_whitespace())
        {
            word.push(c);
        }
        match word.as_str() {
            "null" => Some(Json::Null),
            "true" => Some(Json::Bool(true)),
            "false" => Some(Json::Bool(false)),
            _ => word.parse().ok().map(Json::Number),
        }
    }

    /// The rest of a list whose first bracket was read.
    fn list(&mut self) -> Option<Json> {
        let mut items = Vec::new();
        while self.token()? != ']' {
            if !items.is_empty() {
                self.expect(',')?;
            }
            items.push(self.value()?);
        }
        self.0.next();
        Some(Json::List(items))
    }

    /// The rest of a string whose first quote was read.
    fn string(&mut self) -> Option<String> {
        let mut out = String::new();
        loop {
            match self.0.next()? {
                '"' => return Some(out),
                '\\' => out.push(match self.0.next()? {
                    'b' => '\x08',
                    'f' => '\x0c',
                    'n' => '\n',
                    'r' => '\r',
                    't' => '\t',
                    'u' => self.code_point()?,
                    c => c,
                }),
                c => out.push(c),
            }
        }
    }

    /// A character outside the first plane arrives as two units.
    fn code_point(&mut self) -> Option<char> {
        let high = self.unit()?;
        if !(0xd800..0xdc00).contains(&high) {
            return char::from_u32(high);
        }
        if (self.0.next()?, self.0.next()?) != ('\\', 'u') {
            return None;
        }
        let low = self.unit()?;
        if !(0xdc00..0xe000).contains(&low) {
            return None;
        }
        char::from_u32(0x10000 + ((high - 0xd800) << 10) + (low - 0xdc00))
    }

    fn unit(&mut self) -> Option<u32> {
        (0..4).try_fold(0, |unit, _| Some(unit << 4 | self.0.next()?.to_digit(16)?))
    }
}
