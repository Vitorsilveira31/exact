//! An app file, or a part of it, that a request sends as its body (LLP 1185.002 D4).

/// The longest `app:/` path a request names, in bytes.
pub const MAX_APP_FILE_PATH: usize = 4096;

/// Why the fetch option `option` cannot name the app file `path`.
pub fn app_path_refusal(option: &str, path: &str) -> Option<String> {
    let segment = |s: &str| s == "." || s == "..";
    if !path.starts_with("app:/") {
        Some(format!("{option} must be an app:/ path"))
    } else if path.len() > MAX_APP_FILE_PATH {
        Some(format!("{option}: a path is at most 4096 bytes"))
    } else if path.contains('\0') || path[5..].split('/').any(segment) {
        Some(format!("{option}: an app:/ path has no . or .. segment"))
    } else {
        None
    }
}

/// The bytes of the app file `path` from `start` up to `end`, or up to the end of the file.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct AppFilePart {
    pub path: String,
    pub start: u64,
    /// Exclusive.
    pub end: Option<u64>,
}

impl AppFilePart {
    /// The whole file.
    pub fn whole(path: impl Into<String>) -> Self {
        Self {
            path: path.into(),
            start: 0,
            end: None,
        }
    }

    /// Why the call that names this part is refused, before any file is opened.
    pub fn refusal(&self) -> Option<String> {
        let Self { path, start, end } = self;
        app_path_refusal("exactBodyFrom", path).or_else(|| {
            end.filter(|end| end < start)
                .map(|end| format!("exactBodyFrom: start {start} is after end {end}"))
        })
    }

    /// The bytes to send from a file that has `size` bytes.
    pub fn length(&self, size: u64) -> Result<u64, String> {
        let end = self.end.unwrap_or(size);
        if self.start <= end && end <= size {
            return Ok(end - self.start);
        }
        let end = self.end.map_or("the end".into(), |end| end.to_string());
        Err(format!(
            "exactBodyFrom: {} has {size} bytes, not the bytes from {} to {end}",
            self.path, self.start
        ))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn part(start: u64, end: Option<u64>) -> AppFilePart {
        let path = "app:/tmp/video.mp4".into();
        AppFilePart { path, start, end }
    }

    #[test]
    fn a_part_lies_inside_the_file() {
        assert_eq!(part(0, None).length(10), Ok(10));
        assert_eq!(part(4, None).length(10), Ok(6));
        assert_eq!(part(4, Some(10)).length(10), Ok(6));
        assert_eq!(part(10, None).length(10), Ok(0));
        assert_eq!(part(3, Some(3)).length(10), Ok(0));
        let past = part(4, Some(11)).length(10).unwrap_err();
        assert!(
            past.contains("10 bytes") && past.contains("4 to 11"),
            "{past}"
        );
        assert!(part(11, None).length(10).unwrap_err().contains("11"));
    }

    #[test]
    fn a_call_names_an_app_file_and_an_ordered_range() {
        assert_eq!(part(5, Some(5)).refusal(), None);
        let backwards = part(5, Some(4)).refusal().unwrap();
        assert!(backwards.contains('5') && backwards.contains('4'));
        for path in ["/tmp/a", "app:/../a", "app:/tmp/./a", "app:/tmp/a\0b"] {
            assert!(AppFilePart::whole(path).refusal().is_some(), "{path}");
        }
        let long = format!("app:/{}", "a".repeat(MAX_APP_FILE_PATH));
        assert!(AppFilePart::whole(long).refusal().unwrap().contains("4096"));
    }
}
