"""Print the original Contract from the core engine's surface argument test."""

from pathlib import Path

root = Path(__file__).resolve().parents[2]
source = (root / "engine/core-engine/tests/surface_messages.rs").read_text(encoding="utf-8")
test = source.split("fn a_surface_gets_the_arguments_of_its_own_canvas_after_each_turn()", 1)[1]
contract, end, _ = test.split('let source = r#"', 1)[1].partition('"#;')
if not end:
    raise ValueError("Unterminated surface arguments fixture")
print(contract, end="")
