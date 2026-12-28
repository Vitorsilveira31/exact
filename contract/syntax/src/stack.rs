//! Shallow syntax walks keep their pending work inline. Deeper walks spill
//! onto the heap without imposing another limit on the language.

pub(crate) struct Stack<T, const N: usize> {
    inline: [T; N],
    used: usize,
    overflow: Vec<T>,
}

impl<T: Copy, const N: usize> Stack<T, N> {
    pub(crate) fn new(first: T) -> Self {
        const { assert!(N > 0) };
        Self {
            inline: [first; N],
            used: 1,
            overflow: Vec::new(),
        }
    }

    pub(crate) fn push(&mut self, item: T) {
        if self.used < N {
            self.inline[self.used] = item;
        } else {
            self.overflow.push(item);
        }
        self.used += 1;
    }

    pub(crate) fn last_mut(&mut self) -> Option<&mut T> {
        match self.used {
            0 => None,
            n if n <= N => Some(&mut self.inline[n - 1]),
            _ => self.overflow.last_mut(),
        }
    }

    pub(crate) fn pop(&mut self) -> Option<T> {
        if self.used == 0 {
            return None;
        }
        self.used -= 1;
        if self.used < N {
            Some(self.inline[self.used])
        } else {
            self.overflow.pop()
        }
    }
}
