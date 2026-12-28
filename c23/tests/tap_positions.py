"""Exercise positioned double taps on the original Contract through ex_gesture."""
import argparse
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
original = (root.parent / 'contract/tests/fixtures/tap-positions.contract').read_text()
probe = r'''
#include "exact.h"
#include <assert.h>
#include <math.h>
#include <string.h>

int main(void) {
    ex_init();
    int photos[2], count=0, result=-1;
    for (int i=0;i<ex_count();++i) {
        if (ex_gesture_mask(i)&(1<<EX_DOUBLE_CLICK)) {
            assert(count<2);
            photos[count++]=i;
        }
        if (!strcmp(ex_id(i),"result")) result=i;
    }
    assert(count==2 && result>=0 && !strcmp(ex_text(result),"0"));
    assert(!ex_gesture(result,EX_DOUBLE_CLICK,23,4,1,0,0,0));
    assert(!ex_gesture(photos[0],EX_LONG_PRESS,23,4,1,0,0,0));
    assert(!ex_gesture(photos[0],EX_DOUBLE_CLICK,NAN,4,1,0,0,0));
    assert(!strcmp(ex_text(result),"0"));
    assert(ex_gesture(photos[0],EX_DOUBLE_CLICK,100.5,-7,1,0,0,0));
    assert(!strcmp(ex_text(result),FIRST));
    assert(ex_gesture(photos[1],EX_DOUBLE_CLICK,12.25,42.5,1,0,0,0));
    assert(!strcmp(ex_text(result),SECOND));
}
'''


def exercise(compiler, rust, work):
    app = work / 'app.contract'
    app.with_suffix('.json').write_text('{"app":{"name":"Tap","id":"dev.exact.tap"}}')
    runner = work / 'tap.c'
    runner.write_text(probe)
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))

    def check(source, host, error=None):
        app.write_text(source)
        if rust:
            env = os.environ.copy()
            if host == 'web' and 'EXACT_WEB_TAP_MOTION_WASM' in env:
                env['EXACT_WEB_MOTION_WASM'] = env['EXACT_WEB_TAP_MOTION_WASM']
            reference = subprocess.run([rust, 'check', host, app], capture_output=True, env=env)
            assert reference.returncode == int(bool(error)), (source, reference)
            if error:
                assert error.encode() in reference.stdout + reference.stderr, reference
        result = subprocess.run([compiler, '--check', host, app], capture_output=True)
        assert result.returncode == int(bool(error)), (source, result)
        if error:
            assert error.encode() in result.stderr, result

    check(original, 'linux', 'gesture')
    for host in ('android', 'web'):
        for source, first, second in [(original, '100.5', '19.25'),
                                      (original.replace('offsetX', 'offsetY'), '-7', '49.5')]:
            check(source, host)
            with (work / 'app.h').open('wb') as header:
                subprocess.run([compiler, '--target', host, app], stdout=header, check=True)
            exe = work / 'tap'
            subprocess.run([*cc, '-I', work, '-I', root, root / 'exact.c', runner,
                            f'-DFIRST="{first}"', f'-DSECOND="{second}"', '-o', exe, '-lm'], check=True)
            subprocess.run([exe], check=True)
        for spec in ('', 'gesture="pan"', 'gesture=("a" == "b" ? "tap(taps=2)" : "pan")'):
            check(original.replace('gesture="tap(taps=2)"', spec), host, 'lower-gesture-handler')
        check(original.replace('action(TapEvent)', 'action(number)'), host, 'type-action-signature')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('compiler', type=Path)
    parser.add_argument('--rust', type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as tmp:
        exercise(args.compiler.resolve(), args.rust, Path(tmp))
