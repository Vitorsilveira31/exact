use exact_data_seam::exact_canvas::{Context2d, DrawError, Frame};
use exact_data_seam::{DataError, DataSource, Value};

#[cfg(all(target_os = "ios", not(harbor)))]
compile_error!("the flags of the app's Cargo configuration are missing");

/// Draws a bar that grows with each drawing.
pub struct Feeds {
    next: u32,
}

impl Default for Feeds {
    fn default() -> Self {
        Self { next: 1 }
    }
}

impl DataSource for Feeds {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }

    fn canvas_surfaces(&self) -> Vec<(String, usize)> {
        vec![("bar".into(), 1)]
    }

    fn draw_2d(
        &mut self,
        _: &str,
        _: &[Value],
        context: &Context2d,
        frame: &Frame,
    ) -> Result<bool, DrawError> {
        context.clear_rect(0., 0., frame.width, frame.height);
        context.set_fill_style_str(env!("COLOUR"));
        context.fill_rect(0., 0., tiles::width(self.next), frame.height);
        self.next += 1;
        Ok(false)
    }
}
