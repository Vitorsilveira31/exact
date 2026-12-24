// The Windows carrier admits the encoded plan even on a non-Windows build host.
use exact_kernel_style::NodeType;

fn main() {
    let mut args = std::env::args().skip(1);
    let file = args.next().unwrap();
    let bytes = std::fs::read(file).unwrap();
    if args.next().is_some() {
        if let Err(message) = exact_windows::Program::decode(&bytes, "/") {
            println!("{message}");
        }
    } else {
        let plan = exact_plan::Plan::decode(&bytes).unwrap();
        for node in plan.nodes.iter() {
            print!(
                "{}",
                match node.node_type {
                    x if x == NodeType::View as u8 => 'V',
                    x if x == NodeType::ScrollView as u8 => 'S',
                    _ => '-',
                }
            );
        }
    }
}
