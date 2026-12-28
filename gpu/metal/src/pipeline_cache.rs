//! Only the immutable render state is shared. Each handle keeps its own
//! bindings, depth state and lazy indirect pipeline.
use super::*;

// The verified seal covers the vertex layout and every stage library. The
// archive key selects functions and attachment state within that variant.
pub(super) type Key = ([u8; 32], ShaderKey, archive::PipelineKey);
type State = Obj<dyn MTLRenderPipelineState>;
const LIMIT: usize = 128;

pub(super) struct PipelineCache<K = Key, S = State>(VecDeque<(K, S)>);

impl<K, S> Default for PipelineCache<K, S> {
    fn default() -> Self {
        Self(VecDeque::new())
    }
}

impl<K: PartialEq, S: Clone> PipelineCache<K, S> {
    pub fn get(&self, key: &K) -> Option<S> {
        self.0
            .iter()
            .rev()
            .find(|(k, _)| k == key)
            .map(|(_, state)| state.clone())
    }

    pub fn insert(&mut self, key: K, state: S) {
        if let Some(index) = self.0.iter().rposition(|(k, _)| *k == key) {
            self.0.remove(index);
        } else if self.0.len() == LIMIT {
            self.0.pop_front();
        }
        self.0.push_back((key, state));
    }

    pub fn commit(&mut self, staged: Self) {
        for (key, state) in staged.0 {
            self.insert(key, state);
        }
    }
}

#[test]
fn a_full_cache_drops_the_state_unused_for_longest() {
    let mut cache = PipelineCache::<usize, usize>::default();
    let commit = |cache: &mut PipelineCache<_, _>, key| {
        let mut staged = PipelineCache::default();
        staged.insert(key, key);
        cache.commit(staged);
    };
    for key in 0..LIMIT {
        commit(&mut cache, key);
    }
    commit(&mut cache, 0);
    commit(&mut cache, LIMIT);
    assert_eq!(cache.0.len(), LIMIT);
    assert_eq!(cache.get(&1), None);
    for key in [0, 2, LIMIT] {
        assert_eq!(cache.get(&key), Some(key));
    }
}
