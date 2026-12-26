#!/usr/bin/env python3
"""Put the emulator's core, the firmware patch and the apps into phone/assets.js.

    phone/build.py emupod_wasm.wasm [Extra.app:/Apps/Games/Extra.app ...]
"""
import base64, glob, json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
read = lambda p: base64.b64encode(open(p, 'rb').read()).decode()
apps = {'/' + os.path.relpath(p, ROOT + '/ipod'): read(p)
        for p in sorted(glob.glob(ROOT + '/ipod/Apps/**/*.*', recursive=True)) if p.endswith(('.app', '.sys'))}
apps.update((to, read(p)) for p, to in (a.split(':') for a in sys.argv[2:]))
with open(HERE + '/assets.js', 'w') as f:
    f.write('// Made by build.py\nexport const WASM = %s;\nexport const PATCH = %s;\nexport const BUNDLED = %s;\n' % (
        json.dumps(read(sys.argv[1])), json.dumps(json.load(open(ROOT + '/firmware/loader_patch.json'))), json.dumps(apps, indent=1)))
print('\n'.join(apps), os.path.getsize(HERE + '/assets.js') // 1024, 'KB')
