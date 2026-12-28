//! The banner that `app.json` declares for Android TV.

use super::Manifest;
use std::path::Path;

impl Manifest {
    /// Whether the app opts in to Android TV.
    pub fn television(&self) -> bool {
        self.banner_path().is_some()
    }

    fn banner_path(&self) -> Option<&str> {
        self.json["host"]["android"]["television"]["banner"].as_str()
    }

    /// The picture that a TV's home screen shows for the app.
    pub fn television_banner(&self, app_dir: &Path) -> Result<Option<Vec<u8>>, String> {
        let Some(path) = self.banner_path() else {
            return Ok(None);
        };
        let refuse = |why: &str| format!("app.json: the TV banner {path:?} {why}");
        let bytes = Self::read_app_file(app_dir, path).map_err(|why| refuse(&why))?;
        let image = png::Decoder::new(std::io::Cursor::new(&bytes)).read_info();
        let image = image.map_err(|why| refuse(&format!("is not a PNG: {why}")))?;
        if image.info().size() != (320, 180) {
            return Err(refuse("must be 320 by 180 pixels"));
        }
        super::decode_png(&bytes).map_err(|why| refuse(&format!("cannot be decoded: {why}")))?;
        Ok(Some(bytes))
    }
}
