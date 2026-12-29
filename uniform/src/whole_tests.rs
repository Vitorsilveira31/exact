use super::*;

const SCROLLER: u32 = 7;

fn quad(group: u32, top: f32) -> Item {
    let (edges, corners) = ([0., top, 64., top + 8.], Corners::default());
    Item::Quad(Quad {
        outer: Shape { edges, corners },
        hole: Shape::default(),
        group,
        colour: [0, 0, 128, 255],
    })
}

/// A page of boxes, each by its group, where 1 scrolls and 2 is in 1. The parts are in a group and over so
/// many boxes.
fn page_of(boxes: &[u32], parts: &[(usize, usize)]) -> Page {
    let group = |node, within, scrolls| Group {
        node,
        within,
        clip: [0., 0., 64., 64.],
        corners: Corners::default(),
        scrolls,
    };
    let items = boxes.iter().zip(0..);
    let part = |(node, &(group, over)): (u32, &(usize, usize))| Apart { node, group, over };
    Page {
        items: items
            .map(|(group, at)| quad(*group, at as f32 * 8.))
            .collect(),
        groups: vec![
            group(0, 0, false),
            group(SCROLLER, 0, true),
            group(8, 1, false),
        ],
        fades: vec![],
        apart: (100..).zip(parts).map(part).collect(),
        lacks: vec![],
    }
}

/// How many boxes each pass draws, the last on the screen, and which parts are in the stretched content.
fn drawn(boxes: &[u32], parts: &[(usize, usize)], pulls: bool) -> (Vec<u32>, Vec<usize>) {
    let mut tiles = Tiles::new(Renderer::new(ShaderKey([0; 32]), Format::Rgba8Unorm, 1));
    tiles.show(&page_of(boxes, parts)).unwrap();
    let pull = Pull {
        node: SCROLLER,
        corner: [0.; 2],
        size: [64.; 2],
        by: [0., 0.02],
        clip: [0, 0, 64, 64],
        again: false,
    };
    let size = Size {
        width: 64,
        height: 64,
    };
    let mut whole = Whole::new(size, [255; 3], &mut tiles);
    if pulls {
        whole.stretch(pull);
    }
    let (mut spans, _) = tiles.whole(&mut whole, [0; 2], [0, 0, 64, 64], |_| [0; 2]);
    (0..=parts.len()).for_each(|over| tiles.draw(&mut whole, &mut spans, over));
    let holds = |spans: &Spans| (0..parts.len()).filter(|part| spans.holds(*part)).collect();
    let held = holds(&spans);
    let mut copier = Copier::new(ShaderKey([1; 32]), Format::Rgba8Unorm, 1 << 16);
    let frame = whole.finish(Handle::new(1 << 20, 1), &mut copier);
    let mut passes = vec![];
    for command in &frame.commands {
        match command {
            Command::BeginRenderPass(_) => passes.push(0),
            Command::SetVertexBuffer(_, _, _, bytes) => {
                *passes.last_mut().unwrap() += (*bytes / 108) as u32;
            }
            _ => {}
        }
    }
    (passes, held)
}

#[test]
fn what_is_in_a_pulled_scroller_is_drawn_apart_from_the_rest() {
    assert_eq!(drawn(&[0, 1, 2, 0], &[], false), (vec![4], vec![]));
    assert_eq!(drawn(&[0, 1, 2, 0], &[], true), (vec![2, 2], vec![]));
    // The one between two that scroll is under the second, so it stretches with them.
    assert_eq!(drawn(&[0, 1, 0, 1, 0], &[], true), (vec![3, 2], vec![]));
    assert_eq!(drawn(&[0, 0], &[], true), (vec![2], vec![]));
}

#[test]
fn a_part_between_what_a_pulled_scroller_holds_is_held_too() {
    let boxes = [0, 1, 0, 1, 0];
    assert_eq!(drawn(&boxes, &[(1, 2)], true).1, [0]);
    assert_eq!(drawn(&boxes, &[(0, 1), (0, 3), (0, 4)], true).1, [1]);
    // Between it and the scroller's last box is one more.
    assert_eq!(drawn(&boxes, &[(1, 0)], true), (vec![4, 1], vec![0]));
    assert_eq!(drawn(&[0, 0], &[(1, 1)], true).1, [0]);
}
