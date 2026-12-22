#!/usr/bin/env python3
"""mkd3d9.py -- the compiles of d3d9.ren (docs/MODERN.md, M-21).

d3d9.ren is d3d.ren's source compiled again with /D LITHTECH_D3D9. This
script reads the d3d project's compile rules that ext/tools/dsp2mk.py wrote
(out/build/Shogo.mk) and writes the same rules (the same source, compiler,
environment and flags) for an object in src/engine/d3d9/Release/, with
/D LITHTECH_D3D9 added. It also writes P_d3d9_TWINS, the list of these
objects. build/build.mk includes the output in the modern build only.

    python3 build/mkd3d9.py <Shogo.mk> <out.mk>
"""

import re
import sys

RULE = re.compile(r'^\$\(eval \$\(call compile,src/engine/d3d/Release/([A-Za-z0-9_]+)\.obj,'
                  r'(src/engine/d3d,.*) /FoRelease\\ /c,wine-drives\)\)$')


def main():
    src, out = sys.argv[1], sys.argv[2]
    rules, objs = [], []
    with open(src) as f:
        for line in f:
            m = RULE.match(line.rstrip('\n'))
            if not m:
                continue
            name, rest = m.group(1), m.group(2)
            obj = 'src/engine/d3d9/Release/%s.obj' % name
            objs.append(obj)
            rules.append('$(eval $(call compile,%s,%s /D LITHTECH_D3D9 /Fo..\\d3d9\\Release\\ /c,wine-drives))'
                         % (obj, rest))
    if not objs:
        sys.exit('mkd3d9.py: no d3d compile rules in %s' % src)
    with open(out, 'w') as f:
        f.write('# Written by build/mkd3d9.py from %s. Do not edit.\n' % src)
        f.write('\n'.join(rules) + '\n')
        f.write('P_d3d9_TWINS := %s\n' % ' '.join(objs))


if __name__ == '__main__':
    main()
