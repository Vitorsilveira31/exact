fn main() -> std::process::ExitCode {
    contract::root::built_in(env!("CARGO_MANIFEST_DIR"), 2);
    exact_android_tool::command::run(1)
}
