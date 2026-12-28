//! The cells that the fast path gives the items of a grid.
use super::support::PlacedGridItem;
use super::MAX_SIMPLE_COLS;
use crate::placement::{placement, GridPlacement};
use exact_layout::*;

/// Gives the items of a grid in row flow their cells, while that takes no search for free ones
/// (CSS Grid 2 §8.5): either no item names its row, or each names its rows and its columns.
pub(super) struct Placer {
    explicit: [i64; 2],
    columns: i64,
    items: usize,
    dense: bool,
    names_rows: Option<bool>,
    /// An item takes a cell that only a search finds, and so may those after it.
    searches: bool,
    /// The template names no track, so an item can take one before or after those of the others.
    implicit: bool,
    /// The columns are as wide as their content, which an item over several of them would share.
    /// Only the general solver sizes that.
    fits_content: bool,
    /// An item is over several rows.
    pub spans_rows: bool,
    /// The rows that the last item is over after its first.
    pub more_rows: u16,
    row: i64,
    column: i64,
}

/// Where an item of a grid goes.
pub(super) enum Cell {
    /// Its first row, its first column and the one after its last.
    At(usize, usize, usize),
    /// `search_cells` finds it.
    Searched,
}

impl Placer {
    pub fn new(grid: &BoxStyle, columns: usize, items: usize, fits_content: bool) -> Self {
        Self {
            explicit: [&grid.grid.columns, &grid.grid.rows].map(|tracks| tracks.len() as i64),
            columns: columns as i64,
            items,
            dense: grid.grid_container.auto_flow.packing == GridPacking::Dense,
            names_rows: None,
            searches: false,
            implicit: is_implicit(grid),
            fits_content,
            spans_rows: false,
            more_rows: 0,
            row: 0,
            column: 0,
        }
    }

    pub fn names_rows(&self) -> bool {
        self.names_rows == Some(true)
    }

    /// `None` if the item is outside the columns of a template, or in a row far past the others,
    /// which would take a track for each one between, or if one item is over several rows and one
    /// needs a search.
    #[inline]
    pub fn next(&mut self, item: &GridItemStyle) -> Option<Cell> {
        let [(column, span), (row, rows)] =
            [0, 1].map(|axis| placement(item.placement[axis], self.explicit[axis]));
        let first = column.unwrap_or(0);
        let far = |row: i64| row < 0 || row > self.explicit[1] + self.items as i64;
        if first < 0 || first + span > self.columns || row.is_some_and(far) {
            return self.next_implicit(span, rows);
        }
        if rows != 1 || self.spans_rows {
            return self.next_over_rows((row?, rows), column, span);
        }
        let named = row.is_some();
        self.searches |= *self.names_rows.get_or_insert(named) != named;
        let fits = self.column + span <= self.columns;
        let start = column.unwrap_or(if fits && !named { self.column } else { 0 });
        // An item after others may find a cell of its row taken. Dense packing could fill the
        // cells that this one skips.
        self.searches |= match row {
            Some(_) => column.is_none() && self.items != 1,
            None => self.dense && start != self.column,
        };
        if self.searches {
            return Some(Cell::Searched);
        }
        let row = row.unwrap_or(self.row + i64::from(start < self.column));
        let end = start + span;
        let full = end == self.columns;
        self.row = row + i64::from(full);
        self.column = if full { 0 } else { end };
        Some(Cell::At(row as usize, start as usize, end as usize))
    }

    /// `next` for an item in a track that the others do not reach. The search bounds how far.
    #[cold]
    #[inline(never)]
    fn next_implicit(&mut self, span: i64, rows: i64) -> Option<Cell> {
        self.searches = true;
        let sized = span == 1 || !self.fits_content;
        (self.implicit && sized && rows == 1 && !self.spans_rows).then_some(Cell::Searched)
    }

    /// `next` for an item over several rows and those after it. `None` if one needs a search.
    #[cold]
    #[inline(never)]
    fn next_over_rows(
        &mut self,
        (row, rows): (i64, i64),
        column: Option<i64>,
        span: i64,
    ) -> Option<Cell> {
        if self.searches
            || self.names_rows == Some(false)
            || column.is_none() && self.items != 1
            || row + rows - 1 > self.explicit[1] + self.items as i64
        {
            return None;
        }
        (self.names_rows, self.spans_rows) = (Some(true), true);
        self.more_rows = (rows - 1) as u16;
        let start = column.unwrap_or(0) as usize;
        Some(Cell::At(row as usize, start, start + span as usize))
    }
}

/// Whether a grid has no template and at most one size for the tracks that it adds in an axis, so
/// that these are alike wherever they are.
fn is_implicit(grid: &BoxStyle) -> bool {
    grid.grid.columns.is_empty()
        && grid.grid.rows.is_empty()
        && grid
            .grid_container
            .auto_tracks
            .iter()
            .all(|sizes| sizes.len() <= 1)
}

/// Gives `items`, which `Placer` has let through, the cells that take a search for free ones, and
/// returns the number of columns and the last row. `None` if they need more columns than a
/// template has, or there are many rows to search.
#[cold]
#[inline(never)]
pub(super) fn search_cells(
    tree: &dyn LayoutTree,
    grid: NodeKey,
    columns: usize,
    items: &mut [PlacedGridItem],
) -> Option<[usize; 2]> {
    // The one column of a grid without a template is implicit, and lines count back from it.
    let tracks = &tree.style(grid).grid;
    let (rows, explicit) = (tracks.rows.len(), [tracks.columns.len(), tracks.rows.len()]);
    let mut cells = GridPlacement::new(tree, grid, explicit, BoxChildren::measured).ok()?;
    // An item in a far row leaves many to search.
    let mut steps = 256 + 32 * items.len();
    while !cells.step(tree).ok()? {
        steps = steps.checked_sub(1)?;
    }
    // The items of one row can need a column after those of the template.
    let count = [0, 1].map(|axis| (cells.end[axis] - cells.first[axis]) as usize);
    let implicit = is_implicit(tree.style(grid)) && count[0] <= MAX_SIMPLE_COLS;
    if count[0] != columns && !implicit
        || count[1] > rows + items.len()
        || cells.items.len() != items.len()
    {
        return None;
    }
    debug_assert!(cells.first == [0; 2] || implicit);
    let mut last = 0;
    for (item, cell) in items.iter_mut().zip(&cells.items) {
        debug_assert_eq!(item.node, cell.node);
        let [cols, rows] = [0, 1].map(|axis| cell.range(axis, cells.first[axis]));
        debug_assert_eq!(rows.len(), 1);
        (item.row, last) = (rows.start as u16, last.max(rows.start));
        (item.col_start, item.col_end) = (cols.start as u8, cols.end as u8);
    }
    Some([count[0], last])
}
