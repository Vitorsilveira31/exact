use super::api::{
    AddArgs, Context, FailArgs, FindArgs, Operations, Order, Photo, Summary, SummaryArgs,
};

/// Its words stay between calls.
#[derive(Default)]
pub struct Provider {
    words: Vec<String>,
}

impl Operations for Provider {
    fn find(&mut self, _: &Context, args: FindArgs) -> Result<String, String> {
        if self.words.is_empty() {
            self.words = ["apple", "banana", "cherry"].map(String::from).into();
        }
        let mut found = self.words.iter().filter(|w| w.starts_with(&args.query));
        found.next().cloned().ok_or("no word".into())
    }

    fn add(&mut self, _: &Context, args: AddArgs) -> Result<f64, String> {
        let limit = args.limit.map_or(usize::MAX, |limit| limit as usize);
        self.words.extend(args.words.into_iter().take(limit));
        Ok(self.words.len() as f64)
    }

    fn summary(&mut self, _: &Context, args: SummaryArgs) -> Result<Summary, String> {
        Ok(Summary {
            words: self.words.clone(),
            photo: Photo {
                mask: Some(args.pixels.iter().map(|byte| !byte).collect()),
                pixels: args.pixels,
            },
            order: Order::AsGiven,
            total: None,
        })
    }

    fn fail(&mut self, _: &Context, args: FailArgs) -> Result<(), String> {
        match &*args.how {
            "panic" => panic!("a provider's bug"),
            "loop" => loop {
                std::hint::spin_loop();
            },
            "clock" => drop(std::time::Instant::now()),
            "memory" => drop(std::hint::black_box(vec![1_u8; 300 << 20])),
            other => return Err(other.into()),
        }
        Ok(())
    }
}
