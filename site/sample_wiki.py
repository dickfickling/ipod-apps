#!/usr/bin/env python3
"""Pack site/articles.txt for the Wikipedia app, by way of tools/wikipedia.py, into site/files/Wikipedia."""
import bz2, html, os, re, shutil, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(HERE, '../tools'))
import wikipedia as w
if __name__ == '__main__':
    pages = re.findall(r'^= ([^=\n][^\n]*) =\n(.*?)(?=^= [^=]|\Z)', open(HERE + '/articles.txt').read(), re.S | re.M)
    with tempfile.TemporaryDirectory() as t:
        head = bz2.compress(b'<mediawiki><siteinfo></siteinfo>\n')
        body = bz2.compress(''.join('<page><title>%s</title><ns>0</ns><revision><text>%s</text></revision></page>\n' % (html.escape(a), html.escape(b, False)) for a, b in pages).encode())
        open(t + '/dump', 'wb').write(head + body)
        with bz2.open(t + '/list', 'wt') as f:
            for i, (a, _) in enumerate(pages): f.write('%d:%d:%s\n' % (len(head), i + 1, a))
        w.build(t + '/dump', t + '/list', t + '/out', 'A small sample', 'December 2026', False, 1)
        os.makedirs(HERE + '/files/Wikipedia', exist_ok=True)
        for f in os.listdir(t + '/out'): shutil.copyfile(t + '/out/' + f, HERE + '/files/Wikipedia/' + f + '.bin')
