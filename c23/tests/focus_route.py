"""Replay the two focus routes and authored payloads in the upstream Linux tests."""
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
compiler = Path(sys.argv[1]).resolve()
cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
editor = (root.parent / 'host/linux/tests/desktop/editor.rs').read_text()
groups = editor.split('fn seeded_field_groups_receive_the_original_target_in_order()', 1)[1]
pairs = editor.split('const PAIRS: &str = ', 1)[1]


def moves(text, start, count):
    table = text.split(start, 1)[1].split('] {', 1)[0]
    steps = re.findall(r'\("([^"]*)", "([^"]*)", "([^"]*)"\)', table)
    assert len(steps) == count
    return steps


def steps(group):
    if group:
        expected = ''
        for node, focus, blur in moves(groups, '(name, entered, left)) in [', 4):
            for entering, addition in [(1, focus), (0, blur)]:
                yield f'ex_field_focus(find("{node}"), -1, {entering});'
                expected += addition
                yield f'check({json.dumps(expected)});'
    else:
        expected = 'Log'
        for old, new, heard in moves(pairs, '(from, to, heard) in [', 9):
            # As in the original test, only a, b and c are editors.
            if len(old) == 1:
                yield f'ex_field_focus(find("{old}"), find("{new}"), 0);'
            if len(new) == 1:
                yield f'ex_field_focus(find("{new}"), find("{old}"), 1);'
            expected += heard
            yield f'check({json.dumps(expected)});'


prefix = r'''#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int find(const char *id) {
    if (!*id) return -1;
    for (int i=0;i<ex_count();++i)
        if (!strcmp(ex_dom_id(i),id) || !strcmp(ex_id(i),id)) return i;
    fprintf(stderr,"missing field %s\n",id);
    exit(1);
}
static void check(const char *expected) {
    const char *actual=ex_text(find("log"));
    if (!strcmp(actual,expected)) return;
    fprintf(stderr,"expected %s, got %s\n",expected,actual);
    exit(1);
}
int main(void) {
    ex_init();
    if (!ex_ready()) return 1;
'''

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    for group, source in [(True, groups), (False, pairs)]:
        contract = source.split('r#"', 1)[1].split('"#;', 1)[0]
        (work / 'app.contract').write_text(contract)
        (work / 'test.c').write_text(prefix + '\n'.join(steps(group)) + '\n}\n')
        for host in ['linux', 'android']:
            header = subprocess.check_output([compiler, '--target', host, work / 'app.contract'])
            (work / 'app.h').write_bytes(header)
            subprocess.run([*cc, '-I', root, '-I', tmp, root / 'exact.c', work / 'test.c',
                            '-lm', '-o', work / 'check'], check=True)
            subprocess.run([work / 'check'], check=True)
print('Focus and blur order, retired groups and nine paired transitions passed on both models')
