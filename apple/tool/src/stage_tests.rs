use super::*;
use std::sync::Mutex;

#[test]
fn a_stage_speaks_only_when_it_lasts() {
    let lines = Mutex::new(vec![]);
    let (told, tell) = mpsc::channel();
    let say = |line: String| {
        lines.lock().unwrap().push(line);
        let _ = told.send(());
    };
    let (none, long) = (Duration::ZERO, Duration::from_secs(600));
    assert_eq!(stage_with([long, long], "compiling", say, || 1), 1);
    assert!(lines.lock().unwrap().is_empty());
    // The lines come while the work still runs.
    let heard = || tell.recv_timeout(Duration::from_secs(30)).is_ok();
    assert!(stage_with([none, long], "compiling", say, heard));
    assert_eq!(
        *lines.lock().unwrap(),
        ["compiling...", "compiling took 0 s"]
    );
    lines.lock().unwrap().clear();
    while tell.try_recv().is_ok() {}
    let brief = Duration::from_millis(1);
    assert!(stage_with([none, brief], "linking", say, || heard() && heard()));
    let lines = lines.lock().unwrap();
    assert_eq!(lines[..2], ["linking...", "linking: 0 s"]);
    assert_eq!(lines.last().unwrap(), "linking took 0 s");
}
