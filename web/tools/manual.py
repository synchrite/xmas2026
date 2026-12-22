"""Puts README.md, the operator's manual, at the foot of the web port's page (web/site/index.html),
with tools/readme_page.py as the DOS site does.  That page lives on synchrite.github.io/xmas2026-web, so
links to the DOS site's own files (the disk images, the song player, ...) go to synchrite.github.io/xmas2026."""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import readme_page

SITE = 'https://synchrite.github.io/xmas2026/'

def main(pages):
    try:
        html = readme_page.manual_html()
    except ImportError:
        print('manual: python-markdown is not installed; the manual on the page is left as it was')
        return
    html = re.sub(r'href="(?![a-z]+:|#)([^"]+)"', lambda m: 'href="%s%s"' % (SITE, m.group(1)), html)
    for p in pages:
        print('manual: %s %s' % (p, 'updated' if readme_page.inject(p, html) else 'unchanged'))

if __name__ == '__main__':
    main(sys.argv[1:] or [os.path.join(ROOT, 'web', 'site', 'index.html')])
