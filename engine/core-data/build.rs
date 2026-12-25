#[path = "../../plan/build/product.rs"]
mod product;

fn main() {
    product::selected("../../plan");
    product::marked("exact_first_day", product::code_links::FIRST_DAY);
}
