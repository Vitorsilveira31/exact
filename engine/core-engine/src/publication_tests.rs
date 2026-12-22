use super::Staged;

impl Staged {
    /// Seed: leave out the last changed side row, from the revision and the projection.
    pub(crate) fn drop_last_row(&mut self) {
        struct Last<'a>(&'a mut exact_scene::Sides, bool);
        impl exact_scene::Visit for Last<'_> {
            fn side<R: exact_scene::Side>(&mut self) {
                if !self.1 {
                    self.1 = R::of_mut(self.0).pop_last().is_some();
                }
            }
        }
        exact_scene::each_side(&mut Last(&mut self.rows, false));
    }
}

#[cfg(all(exact_native, not(any(exact_host_appkit, target_os = "linux"))))]
#[test]
fn plain_sites_fit_the_authored_vector() {
    use core::mem::{size_of, size_of_val};

    let plan = contract::compile("component App\n  view\n    text \"Hello\"\n").unwrap();
    let engine = crate::failure_tests::grid_engine(&plan, 1, 420.);
    let sites = &engine.view.sites;
    let bytes = size_of_val(&sites.authored) + size_of_val(&sites.repeated);
    assert_eq!(bytes, size_of::<Vec<(super::Kind, super::Site)>>());
    assert!(sites.repeated.is_none());
}
