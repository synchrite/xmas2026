"""Put README.md, the operator's manual, at the foot of the web page (docs/index.html).

The page keeps its own screen, buttons and print code; only the part between
<!-- manual --> and <!-- /manual --> is rewritten.  Run by tools/package.py on every
build, or by hand:  python tools/readme_page.py [page.html ...]
"""
import os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO = 'https://github.com/synchrite/xmas2026/blob/xmas-program/'


def manual_html():
    import markdown
    md = open(os.path.join(ROOT, 'README.md'), encoding='utf8').read()
    # the page has its own heading and is the web version: start at the first numbered section
    md = md[md.index('\n## '):]
    html = markdown.markdown(md, extensions=['tables', 'fenced_code'])

    def link(m):
        href = m.group(1)
        if href.startswith('docs/') and not href.endswith('.md'):
            href = href[5:]                     # the page itself lives in docs/
        elif not re.match(r'[a-z]+:', href):
            href = REPO + href                  # other files: on GitHub
        return 'href="%s"' % href
    html = re.sub(r'href="([^"]+)"', link, html)
    html = html.replace('<a href="https://synchrite.github.io/xmas2026/', '<a href="')
    return html


def inject(page, html):
    text = open(page, encoding='utf8').read()
    new = re.sub(r'(<!-- manual -->).*?(<!-- /manual -->)', lambda m: m.group(1) + '\n' + html + '\n' + m.group(2),
                 text, count=1, flags=re.S)
    if new != text:
        open(page, 'w', encoding='utf8', newline='\n').write(new)
    return new != text


def main(pages):
    try:
        html = manual_html()
    except ImportError:
        print('readme_page: python-markdown is not installed; the manual on the page is left as it was')
        return
    for p in pages:
        if os.path.exists(p):
            print('readme_page: %s %s' % (p, 'updated' if inject(p, html) else 'unchanged'))


if __name__ == '__main__':
    main(sys.argv[1:] or [os.path.join(ROOT, 'docs', 'index.html')])
