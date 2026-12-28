"""Exercise the original route_params.rs leading-zero case and its typed variants."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

from id_types import replace, route_cases


def examples():
    text = next(s for name, s, _ in route_cases() if name == 'route IDs with leading zeroes')
    yield text, [
        ('/item/001', '001/007'),
        ('/item/%30%30%32?related=003', '002/003'),
    ]
    number = replace(text, '"/item/:id"', '"/item/:id: int"')
    number = replace(number, 'string = "007"', 'uint = 7').replace('Id<Note>', 'Id<Note,number>')
    yield number, [
        ('/item/-1', '-1/7'),
        ('/item/%2D2?related=0', '-2/0'),
        ('/item/0?related=%39', '0/9'),
        ('/item/-9007199254740991?related=9007199254740991', '-9007199254740991/9007199254740991'),
        ('/item/-0', None),
        ('/item/01', None),
        ('/item/9007199254740992', None),
        ('/item/1?related=-5', None),
        ('/item/1?related=%2532', None),
        ('/item/1?related=9007199254740992', None),
        ('/item/2?related=5', '2/5'),
    ]
    choice = replace(text, '"/item/:id"', '"/item/:id: Sort"')
    yield replace(choice, 'string = "007"', 'bool = true'), [
        ('/item/New', 'New/true'),
        ('/item/Old?related=false', 'Old/false'),
        ('/item/Unknown', None),
        ('/item/New?related=yes', None),
    ]


def check(compiler, tmp):
    root = Path(__file__).resolve().parents[1]
    cc = shlex.split(os.getenv('HOSTCC', 'cc')) + shlex.split(os.getenv('CFLAGS', '-std=c23'))
    app, header, test = tmp / 'app.contract', tmp / 'app.h', tmp / 'check'
    driver = tmp / 'visit.c'
    driver.write_text(r'''#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
    ex_init();
    assert(ex_ready());
    for (int j=1;j<argc;++j) {
        printf("%d ",ex_go(argv[j]));
        assert(ex_ready());
        int matches=0;
        for (int i=0;i<ex_count();++i) if (ex_visible(i) && !strcmp(ex_id(i),"ids")) {
            ++matches;
            puts(ex_text(i));
        }
        assert(matches==1);
    }
}
''')
    for source, visits in examples():
        app.write_text(source)
        for target in ['web', 'linux', 'android']:
            header.write_bytes(subprocess.check_output([compiler, '--target', target, app]))
            subprocess.run([*cc, '-I', tmp, '-I', root, root / 'exact.c', driver, '-o', test, '-lm'], check=True)
            output = subprocess.check_output([test, *(path for path, _ in visits)], text=True)
            current = ''
            for (path, expected), line in zip(visits, output.splitlines(), strict=True):
                # A refused visit leaves the previous screen and its values intact.
                if expected is not None:
                    current = expected
                assert line == f'{int(expected is not None)} {current}', (target, path, current, line)
    print('Typed path and query parameters passed on Web, Linux and Android')


if __name__ == '__main__':
    with TemporaryDirectory() as tmp:
        check(Path(sys.argv[1]).resolve(), Path(tmp))
