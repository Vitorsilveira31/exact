//! Copies the bytes of list elements that a live module answers again.
//!
//! Only an element that can never encode differently is kept: a frozen ordinary object or
//! array whose declared fields and items are own data, and just as fixed all the way down.
//! Elements are found by identity. The realm roots those of each source's last reply, so the
//! collector updates their addresses when it moves them.

use super::{
    encode_reply, write_js_value, ReplyDecodeErr, ReplyWriter, RuntimeFault, Shape, MAX_DEPTH,
};
use ibex_heap::{ArrayCell, CellHeader, CellKind, ElementsKind, ObjectCell};
use ibex_value::{HeapPtr32, Value as JsValue};
use ibex_vm::object::{
    alloc_array, array_get, array_has, array_len, array_push, array_set, read_own_slot,
};
use ibex_vm::shape::PROP_ACCESSOR;
use ibex_vm::Vm;
use std::collections::BTreeMap;
use std::ops::Range;

/// A trait object, so that apps without a stateful actor do not link the implementation.
pub(super) trait RowReuse {
    fn find(
        &mut self,
        vm: &mut Vm,
        root: usize,
        shape: &Shape,
        depth: usize,
        out: &mut ReplyWriter,
    ) -> Result<Found, ReplyDecodeErr>;

    /// Remember the element at `root` for the next reply.
    fn keep(
        &mut self,
        vm: &mut Vm,
        root: usize,
        shape: &Shape,
        depth: usize,
        kept: Kept,
    ) -> Result<(), ReplyDecodeErr>;
}

pub(super) enum Found {
    Copied,
    /// Read it, and remember it as this. `None` is an element that is not frozen.
    Read(Option<Kept>),
}

/// What the last reply knows of a frozen element. Proving that one cannot change costs about
/// as much as encoding it, so only an element that comes back is examined.
#[derive(Clone)]
pub(super) enum Kept {
    Seen,
    Changeable,
    Bytes(Range<usize>),
}

pub(super) fn write_element(
    vm: &mut Vm,
    val: JsValue,
    shape: &Shape,
    depth: usize,
    out: &mut ReplyWriter,
    #[cfg(debug_assertions)] diagnostic: &mut Option<&mut String>,
) -> Result<(), ReplyDecodeErr> {
    let mut remember = None;
    if val.is_object() {
        if let Some(rows) = out.rows.take() {
            // The caller pops this root with its own when an error returns early.
            let root = vm.push_root(val);
            let found = rows.find(vm, root, shape, depth, out)?;
            out.rows = Some(rows);
            match found {
                Found::Read(Some(kept)) => remember = Some((root, kept)),
                found => {
                    vm.pop_roots(root);
                    if matches!(found, Found::Copied) {
                        return Ok(());
                    }
                }
            }
        }
    }
    let start = out.out.len();
    let val = remember.as_ref().map_or(val, |(root, _)| vm.root_at(*root));
    write_js_value(
        vm,
        val,
        Some(shape),
        depth,
        out,
        #[cfg(debug_assertions)]
        diagnostic,
    )?;
    if let Some((root, mut kept)) = remember {
        if let Kept::Bytes(bytes) = &mut kept {
            *bytes = start..out.out.len();
        }
        let rows = out.rows.as_mut().unwrap();
        rows.keep(vm, root, shape, depth, kept)?;
        vm.pop_roots(root);
    }
    Ok(())
}

struct Row {
    /// Compared by address. The window's `_shape` keeps every address in use alive.
    shape: *const Shape,
    depth: usize,
    kept: Kept,
}

/// One source's last reply that kept rows.
struct Window {
    _shape: Shape,
    /// The reply, when a row has its bytes.
    bytes: Vec<u8>,
    rows: Vec<Row>,
}

/// The rows of each source's last reply, for one realm.
pub(crate) struct Rows {
    /// Root slot of an array that holds, for each window, an array of its elements in the
    /// order of `Window::rows`. It is made with the first row.
    held: usize,
    windows: Vec<Option<Window>>,
    sources: BTreeMap<String, usize>,
    /// Elements the last reply copied.
    #[cfg(test)]
    pub(crate) copied: usize,
}

impl Rows {
    /// Takes the next root slot of `vm` for the life of the realm.
    pub(crate) fn new(vm: &mut Vm) -> Self {
        Self {
            held: vm.push_root(JsValue::UNDEFINED),
            windows: Vec::new(),
            sources: BTreeMap::new(),
            #[cfg(test)]
            copied: 0,
        }
    }

    /// The bytes that `encode_js_reply_to_plan_bytes` gives for `val`.
    pub(crate) fn encode(
        &mut self,
        vm: &mut Vm,
        source: &str,
        val: JsValue,
        shape: &Shape,
        max_reply_bytes: usize,
    ) -> Result<Vec<u8>, ReplyDecodeErr> {
        let at = match self.sources.get(source) {
            Some(&at) => at,
            None => {
                self.sources.insert(source.to_owned(), self.windows.len());
                self.windows.push(None);
                self.windows.len() - 1
            }
        };
        let val_root = vm.push_root(val);
        let result = self.encode_rooted(vm, at, val_root, shape, max_reply_bytes);
        vm.pop_roots(val_root);
        result
    }

    fn encode_rooted(
        &mut self,
        vm: &mut Vm,
        at: usize,
        val: usize,
        shape: &Shape,
        max_reply_bytes: usize,
    ) -> Result<Vec<u8>, ReplyDecodeErr> {
        let held = vm.root_at(self.held).as_ptr();
        let last_held = held.map_or(JsValue::UNDEFINED, |held| array_get(vm, held, at));
        let mut pass = Pass {
            last: self.windows[at].as_ref(),
            last_held: vm.push_root(last_held),
            index: Vec::new(),
            index_epoch: None,
            held: vm.push_root(JsValue::UNDEFINED),
            rows: Vec::new(),
            #[cfg(test)]
            copied: 0,
        };
        let mut out = ReplyWriter::new(max_reply_bytes);
        out.rows = Some(&mut pass);
        let val = vm.root_at(val);
        encode_reply(
            vm,
            val,
            Some(shape),
            &mut out,
            #[cfg(debug_assertions)]
            None,
        )?;
        let bytes = out.out;
        #[cfg(test)]
        {
            self.copied = pass.copied;
        }
        let Pass { held, rows, .. } = pass;
        if rows.is_empty() && self.windows[at].is_none() {
            return Ok(bytes);
        }
        if vm.root_at(self.held).is_undefined() {
            let all = alloc_array(vm, at + 1, ElementsKind::HoleyValues).map_err(|_| full(vm))?;
            vm.set_root(self.held, JsValue::from_object(all));
        }
        let all = vm.root_at(self.held).as_ptr().unwrap();
        // The old window's rows and elements go together, or not at all.
        array_set(vm, all, at, vm.root_at(held)).map_err(|_| full(vm))?;
        self.windows[at] = (!rows.is_empty()).then(|| Window {
            _shape: shape.clone(),
            bytes: if rows.iter().any(|row| matches!(row.kept, Kept::Bytes(_))) {
                bytes.clone()
            } else {
                Vec::new()
            },
            rows,
        });
        Ok(bytes)
    }
}

/// An element's address, declared type and depth.
type Key = (u32, *const Shape, usize);

/// One reply being written.
struct Pass<'a> {
    last: Option<&'a Window>,
    /// Root slot of the elements of `last`.
    last_held: usize,
    /// The places of those elements in order of `Key`.
    index: Vec<(Key, usize)>,
    /// The number of collections when `index` was made. Each can move elements, and a getter
    /// can cause one during a reply.
    index_epoch: Option<u64>,
    /// Root slot of the elements of `rows`.
    held: usize,
    rows: Vec<Row>,
    #[cfg(test)]
    copied: usize,
}

impl Pass<'_> {
    fn last_kept(&mut self, vm: &Vm, row: JsValue, shape: &Shape, depth: usize) -> Option<Kept> {
        let last = self.last?;
        let held = vm.root_at(self.last_held).as_ptr()?;
        let epoch = vm.heap.minor_gcs + vm.heap.major_gcs;
        if self.index_epoch != Some(epoch) {
            self.index_epoch = Some(epoch);
            self.index.clear();
            let rows = last.rows.iter().enumerate();
            self.index.extend(rows.filter_map(|(i, kept)| {
                let address = array_get(vm, held, i).as_ptr()?.raw();
                Some(((address, kept.shape, kept.depth), i))
            }));
            self.index.sort_unstable();
        }
        let key: Key = (row.as_ptr()?.raw(), shape, depth);
        let at = self.index.partition_point(|(kept, _)| *kept < key);
        let &(kept, i) = self.index.get(at)?;
        // An address alone could name a newer object.
        (kept == key && array_get(vm, held, i) == row).then(|| last.rows[i].kept.clone())
    }
}

impl RowReuse for Pass<'_> {
    fn find(
        &mut self,
        vm: &mut Vm,
        root: usize,
        shape: &Shape,
        depth: usize,
        out: &mut ReplyWriter,
    ) -> Result<Found, ReplyDecodeErr> {
        let row = vm.root_at(root);
        if !header(vm, row.as_ptr().unwrap()).is_frozen_cell() {
            return Ok(Found::Read(None));
        }
        let kept = match self.last_kept(vm, row, shape, depth) {
            None => Kept::Seen,
            Some(Kept::Seen) if is_fixed(vm, row, shape, depth, out)? => Kept::Bytes(0..0),
            Some(Kept::Seen | Kept::Changeable) => Kept::Changeable,
            Some(Kept::Bytes(bytes)) => {
                out.charge(vm, 1)?;
                let start = out.out.len();
                out.extend(&self.last.unwrap().bytes[bytes])?;
                self.keep(vm, root, shape, depth, Kept::Bytes(start..out.out.len()))?;
                #[cfg(test)]
                {
                    self.copied += 1;
                }
                return Ok(Found::Copied);
            }
        };
        Ok(Found::Read(Some(kept)))
    }

    fn keep(
        &mut self,
        vm: &mut Vm,
        root: usize,
        shape: &Shape,
        depth: usize,
        kept: Kept,
    ) -> Result<(), ReplyDecodeErr> {
        if vm.root_at(self.held).is_undefined() {
            let capacity = self.last.map_or(8, |last| last.rows.len() + 1);
            let held =
                alloc_array(vm, capacity, ElementsKind::PackedValues).map_err(|_| full(vm))?;
            vm.set_root(self.held, JsValue::from_object(held));
        }
        let held = vm.root_at(self.held).as_ptr().unwrap();
        array_push(vm, held, vm.root_at(root)).map_err(|_| full(vm))?;
        self.rows.push(Row { shape, depth, kept });
        Ok(())
    }
}

fn full(vm: &Vm) -> ReplyDecodeErr {
    ReplyDecodeErr::Fault(RuntimeFault::MemoryLimitExceeded {
        limit_bytes: vm.heap.max_heap_bytes,
    })
}

fn header(vm: &Vm, ptr: HeapPtr32) -> CellHeader {
    unsafe { *(vm.heap.ptr_to_raw(ptr) as *const CellHeader) }
}

fn proto_of(vm: &Vm, object: HeapPtr32) -> HeapPtr32 {
    unsafe { (*(vm.heap.ptr_to_raw(object) as *const ObjectCell)).proto }
}

/// Whether reading `val` as `shape` runs no JavaScript and always gives the same answer.
/// Allocates nothing in the VM, so `val` stays valid throughout.
fn is_fixed(
    vm: &mut Vm,
    val: JsValue,
    shape: &Shape,
    depth: usize,
    out: &mut ReplyWriter,
) -> Result<bool, ReplyDecodeErr> {
    out.charge(vm, 1)?;
    if !val.is_object() {
        return Ok(true);
    }
    let ptr = val.as_ptr().unwrap();
    let head = header(vm, ptr);
    if depth > MAX_DEPTH || !head.is_frozen_cell() {
        return Ok(false);
    }
    match (shape.without_default(), head.kind()) {
        (Shape::Option(inner), _) => is_fixed(vm, val, inner, depth + 1, out),
        (Shape::List(inner), Some(CellKind::Array)) => {
            if !has_only_items(vm, ptr) {
                return Ok(false);
            }
            for i in 0..array_len(vm, ptr) {
                if !array_has(vm, ptr, i)
                    || !is_fixed(vm, array_get(vm, ptr, i), inner, depth + 1, out)?
                {
                    return Ok(false);
                }
            }
            Ok(true)
        }
        (Shape::Record(fields), Some(CellKind::Object)) => {
            for (name, field) in fields.iter() {
                // A name that was never interned is no object's property.
                let Some(atom) = vm.roots.atoms.lookup(name) else {
                    continue;
                };
                let fixed = match vm.shapes.lookup(head.extra, atom) {
                    Some(own) if own.attrs & PROP_ACCESSOR != 0 => false,
                    Some(own) => {
                        let val = read_own_slot(vm, ptr, own.slot);
                        is_fixed(vm, val, field, depth + 1, out)?
                    }
                    None => never_inherits(vm, ptr, atom, out)?,
                };
                if !fixed {
                    return Ok(false);
                }
            }
            Ok(true)
        }
        _ => Ok(false),
    }
}

/// Freezing an array gives it a side object that holds `length`. Any other property there
/// could be an accessor in place of an item.
fn has_only_items(vm: &Vm, array: HeapPtr32) -> bool {
    let props = unsafe { (*(vm.heap.ptr_to_raw(array) as *const ArrayCell)).props };
    if props.is_null() {
        return true;
    }
    let shape = header(vm, props).extra;
    vm.shapes.get(shape).prop_count == 1 && vm.shapes.lookup(shape, vm.wk.length).is_some()
}

/// An omitted field stays omitted only while no prototype can gain it.
fn never_inherits(
    vm: &mut Vm,
    object: HeapPtr32,
    atom: u32,
    out: &mut ReplyWriter,
) -> Result<bool, ReplyDecodeErr> {
    let mut proto = proto_of(vm, object);
    while !proto.is_null() {
        out.charge(vm, 1)?;
        let head = header(vm, proto);
        if head.kind() != Some(CellKind::Object)
            || !head.is_frozen_cell()
            || vm.shapes.lookup(head.extra, atom).is_some()
        {
            return Ok(false);
        }
        proto = proto_of(vm, proto);
    }
    Ok(true)
}

#[cfg(test)]
#[path = "row_tests.rs"]
mod tests;
