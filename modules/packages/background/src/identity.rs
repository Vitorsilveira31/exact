pub const PACKAGE_ID: &str = "@exact/background";
pub const SYNC: &str = "sync";
pub const CALLS: &[&str] = &[
    "queryAvailability",
    "registerSync",
    "requestSync",
    "unregisterSync",
];
/// The option that names an entry of `background_tasks` in app.json.
pub const TASK: &str = "taskId";

/// The ids of the tasks that the system schedules. The app's own module runs one of kind `module`.
pub fn scheduled(manifest: &serde_json::Value) -> impl Iterator<Item = &str> {
    let tasks = manifest["background_tasks"]
        .as_array()
        .into_iter()
        .flatten();
    tasks
        .filter(|task| task["kind"] != "module")
        .filter_map(|task| task["id"].as_str())
}
