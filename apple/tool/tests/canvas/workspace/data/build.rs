fn main() {
    println!("cargo:rerun-if-changed=../colour.txt");
    let colour = std::fs::read_to_string("../colour.txt").unwrap();
    println!("cargo:rustc-env=COLOUR={}", colour.trim());
}
