#[path = "../../plan/build/product.rs"]
mod product;

fn main() {
    product::selected("../../plan");
    product::marked("exact_request_bodies", product::code_links::REQUEST_BODIES);
    product::marked("exact_first_day", product::code_links::FIRST_DAY);
}
