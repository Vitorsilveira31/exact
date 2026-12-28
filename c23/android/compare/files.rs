//! In-memory document tree for the separate Android Files layout diagnostic.
use exact_plan::Value;

const CONTENT: &str = "Hello from Files.";

// Record slots follow the Entry and Directory declarations in apps/files/app.contract.
fn entry(index: usize, name: &str, folder: bool, bytes: usize) -> Value {
    Value::record(vec![
        Value::str(&format!("f{}", index + 1)),
        Value::str(name),
        Value::Bool(folder),
        Value::Bool(!folder),
        Value::Number(bytes as f64),
        Value::Number(0.0),
        Value::Number(index as f64),
        Value::Number(0.0),
        Value::str(""),
    ])
}

fn directory() -> Value {
    let entries = vec![
        entry(0, "Alpha.txt", false, CONTENT.len()),
        entry(1, "Books", true, 0),
        entry(2, "Notes.csv", false, 2048),
    ];
    Value::record(vec![
        Value::str("Demo"),
        Value::str(""),
        Value::str(""),
        Value::Number(0.0),
        Value::Number(entries.len() as f64),
        Value::Bool(false),
        Value::Number(0.0),
        Value::list(entries),
    ])
}

pub fn answer(source: &str, args: &[u8]) -> Option<Value> {
    let expected = match source {
        "folder" => vec![
            Value::str(""),
            Value::Number(0.0),
            Value::str(""),
            Value::Bool(false),
            Value::Bool(false),
            Value::Number(0.0),
            Value::str(""),
        ],
        "fileText" => vec![Value::str("f1")],
        _ => return None,
    };
    if args != Value::list(expected).to_bytes() {
        return None;
    }
    Some(if source == "folder" {
        directory()
    } else {
        Value::str(CONTENT)
    })
}
