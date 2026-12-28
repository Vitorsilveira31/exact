//! The style parser gives a declaration a value for each mode in the builds whose engine
//! keeps one.
#[path = "../../plan/build/product.rs"]
#[allow(dead_code)]
mod product;

fn main() {
    println!("cargo:rerun-if-changed=../../plan/build/product.rs");
    println!("cargo:rerun-if-changed=../../plan/src/code_links.rs");
    product::marked("exact_theme_modes", product::code_links::THEME_MODES);
    product::selected("../../plan");
}
