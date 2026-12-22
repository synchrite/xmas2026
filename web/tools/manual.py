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
        print('notes: %s %s' % (p, 'updated' if notes(p) else 'unchanged'))

def notes(page):
    """The two notebook pages of keys from the DOS site's page (docs/index.html), with their style, set
    under the picture between <!-- notes --> and <!-- /notes -->, so the two pages say the same."""
    src = open(os.path.join(ROOT, 'docs', 'index.html'), encoding='utf-8').read()
    css = re.search(r'\n(  \.notes \{.*?\n  #notes-slot \.notes \{[^\n]*\n)', src, re.S)
    body = re.search(r'(<aside class="notes l".*?</div></aside>\s*<aside class="notes r".*?</div></aside>)', src, re.S)
    if not css or not body:
        print('notes: the notebook pages were not found in docs/index.html')
        return False
    block = '<!-- notes -->\n<style>\n%s</style>\n<div id="notes-slot">\n%s\n</div>\n<!-- /notes -->' % (css.group(1), body.group(1))
    html = open(page, encoding='utf-8').read()
    new = re.sub(r'<!-- notes -->.*?<!-- /notes -->', lambda m: block, html, flags=re.S)
    if new == html:
        return False
    open(page, 'w', encoding='utf-8', newline='\n').write(new)
    return True

if __name__ == '__main__':
    main(sys.argv[1:] or [os.path.join(ROOT, 'web', 'site', 'index.html')])
