"""Package the original Traditional Chinese reading sample as an EPUB 3 file."""
from html import escape
from pathlib import Path
from sys import argv
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

book, *sections = Path('Resources/海岸來信.txt').read_text(encoding='utf-8').strip().split('\n\n')
target = Path(argv[1])
target.parent.mkdir(parents=True, exist_ok=True)
html = ('<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops" '
        'xml:lang="zh-Hant"><head><title>{}</title></head><body>{}</body></html>')
with ZipFile(target, 'w') as archive:
    def put(name, value):
        entry = ZipInfo(name, (2026, 12, 27, 0, 0, 0))
        entry.compress_type = ZIP_STORED if name == 'mimetype' else ZIP_DEFLATED
        archive.writestr(entry, value.encode('utf-8'))

    put('mimetype', 'application/epub+zip')
    put('META-INF/container.xml', '<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
        '<rootfiles><rootfile full-path="Book/package.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
    manifest, spine, entries = [], [], []
    for i, section in enumerate(sections, 1):
        title, *paragraphs = map(escape, section.splitlines())
        put(f'Book/p{i}.xhtml', html.format(title, f'<h1>{title}</h1>' + ''.join(f'<p>{p}</p>' for p in paragraphs)))
        entries.append(f'<li><a href="p{i}.xhtml">{title}</a></li>')
        manifest.append(f'<item id="p{i}" href="p{i}.xhtml" media-type="application/xhtml+xml"/>')
        spine.append(f'<itemref idref="p{i}"/>')
    put('Book/nav.xhtml', html.format('目錄', '<nav epub:type="toc"><h1>目錄</h1><ol>' + ''.join(entries) + '</ol></nav>'))
    put('Book/package.opf', '<package version="3.0" unique-identifier="id" xmlns="http://www.idpf.org/2007/opf">'
        '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">urn:uuid:73760c44-8586-47e2-aeb0-22ffd1d71b3c</dc:identifier>'
        f'<dc:title>{escape(book)}</dc:title><dc:language>zh-Hant</dc:language>'
        '<meta property="dcterms:modified">2026-12-27T00:00:00Z</meta></metadata>'
        '<manifest><item id="toc" properties="nav" href="nav.xhtml" media-type="application/xhtml+xml"/>' +
        ''.join(manifest) + '</manifest><spine>' + ''.join(spine) + '</spine></package>')
