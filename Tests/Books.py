"""Offline fixtures for the real worker. No books from the user's library."""
import base64
import json
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path

exe, out, samples = map(Path, sys.argv[1:])
root = out / 'Books'
other = out / 'Book tests'
for folder in (root, other):
    folder.mkdir(exist_ok=True)


def png(rgb, w=240, h=320):
    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body))
    pixels = (b'\x00' + bytes(rgb) * w) * h
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(pixels)) + chunk(b'IEND', b''))


def rar(files):
    # A small, valid RAR 4 container with stored images and checked headers.
    def header(code, flags, body):
        b = struct.pack('<BHH', code, flags, 7 + len(body)) + body
        return struct.pack('<H', zlib.crc32(b) & 65535) + b
    data = b'Rar!\x1a\x07\x00' + header(0x73, 0, bytes(6))
    for name, img in files:
        raw_name = name.encode('ascii')
        body = struct.pack('<IIBIIBBHI', len(img), len(img), 3, zlib.crc32(img), 0, 20, 48, len(raw_name), 0o100644)
        data += header(0x74, 0x8000, body + raw_name) + img
    return data + header(0x7b, 0x4000, b'')


colors = [(18, 83, 111), (188, 97, 43), (50, 122, 72)]
images = [('10.png', png(colors[2])), ('1.png', png(colors[0])), ('2.png', png(colors[1]))]
with zipfile.ZipFile(root / '潮汐圖鑑.cbz', 'w', zipfile.ZIP_DEFLATED) as z:
    for name, img in images:
        z.writestr('pages/' + name, img)
    z.writestr('__MACOSX/hidden.png', images[0][1])
    z.writestr('../ignore.png', images[0][1])
    z.writestr('ComicInfo.xml', '<ComicInfo/>')
(root / '色彩筆記.cbr').write_bytes(rar(images))
captions = ['第一章　潮水退去以前', '第二章　日落的方向', '第三章　燈塔來信', '第四章　海上的郵局',
            '第五章　小島的名字', '第六章　冬日航線', '第七章　再見海岸']
paragraphs = [
    '早上六時，渡輪還沒靠岸。阿澄把單車停在堤邊，從帆布袋裡取出一本藍色的簿子。',
    '昨晚風很大，吹走了碼頭柱子上的時刻表。候船的人圍着售票亭，討論下一班船會從哪裏來。',
    '「去南面的小島嗎？」一位穿白襯衣的伯伯問。',
    '阿澄點了點頭。那座島在地圖上只有一顆米粒那麼大，祖父卻花了四十年，替島上的每一條路都取了名字。',
    '她翻到最後一頁。原來一直夾在書裏的車票背面，還有一行鉛筆字。',
    '等潮水退了，我們在石橋下見。',
]
container = ('<?xml version="1.0" encoding="UTF-8"?><container version="1.0" '
             'xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles>'
             '<rootfile full-path="OPS/book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
xhtml = '<html xmlns="http://www.w3.org/1999/xhtml"><head><title>{}</title></head><body>{}</body></html>'


def epub(path, encrypted=False, invalid=False):
    with zipfile.ZipFile(path, 'w') as z:
        z.writestr('mimetype', 'application/epub+zip', compress_type=zipfile.ZIP_STORED)
        z.writestr('META-INF/container.xml', container)
        if encrypted:
            z.writestr('META-INF/encryption.xml', '<encryption><EncryptedData><EncryptionMethod Algorithm="protected"/></EncryptedData></encryption>')
        manifest, spine, nav = [], [], []
        for i, caption in enumerate(captions):
            name = 'Text/section %d.xhtml' % (9-i)
            manifest.append('<item id="s%d" href="%s" media-type="application/xhtml+xml"/>' % (i, name.replace(' ', '%20')))
            spine.append('<itemref idref="s%d"/>' % i)
            nav.append('<li><a href="%s#chapter">%s</a></li>' % (name.replace(' ', '%20'), caption))
            # Include an unlabelled heading to exercise the EPUB 3 navigation fallback.
            body = ('<h1 id="chapter">%s</h1>' % caption) if i != 2 else ''
            body += '<script>throw new Error()</script><img src="https://invalid.example/remote.png"/>'
            body += ''.join('<p>%s</p>' % p for p in paragraphs * (6 if i < 2 else 1))
            if i == 3:
                body += '<img src="../Art/colour.png"/>'
            z.writestr('OPS/' + name, xhtml.format('', body), compress_type=zipfile.ZIP_DEFLATED)
        z.writestr('OPS/nav.xhtml', xhtml.format('目錄', '<nav><ol>%s</ol></nav>' % ''.join(nav)))
        z.writestr('OPS/Art/colour.png', images[1][1])
        opf = ('<package version="3.0" xmlns="http://www.idpf.org/2007/opf" xmlns:dc="http://purl.org/dc/elements/1.1/">'
               '<metadata><dc:title>海岸來信</dc:title></metadata><manifest>'
               '<item id="menu" properties="nav" href="nav.xhtml" media-type="application/xhtml+xml"/>'
               '<item id="art" href="Art/colour.png" media-type="image/png"/>%s</manifest>'
               '<spine>%s</spine></package>' % (''.join(reversed(manifest)), ''.join(spine)))
        if invalid:
            opf = opf.replace('Text/section%209.xhtml', '../../outside.xhtml')
        z.writestr('OPS/book.opf', opf)


epub(root / '海岸來信.epub')
epub(other / 'locked.epub', encrypted=True)
epub(other / 'missing.epub', invalid=True)

# Only the NCX supplies the chapter names. Its links use a different base
# directory from the OPF, while the spine reverses the order of the manifest.
with zipfile.ZipFile(other / 'classic.epub', 'w') as z:
    z.writestr('mimetype', 'application/epub+zip')
    z.writestr('META-INF/container.xml', container)
    z.writestr('OPS/book.opf',
               '<package version="2.0" xmlns="http://www.idpf.org/2007/opf"><manifest>'
               '<item id="toc" href="Guide/toc.ncx" media-type="application/x-dtbncx+xml"/>'
               '<item id="b" href="Text/b.xhtml" media-type="application/xhtml+xml"/>'
               '<item id="a" href="Text/a.xhtml" media-type="application/xhtml+xml"/>'
               '</manifest><spine toc="toc"><itemref idref="a"/><itemref idref="b"/></spine></package>')
    z.writestr('OPS/Guide/toc.ncx',
               '<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/"><navMap>'
               '<navPoint><navLabel><text>靠岸</text></navLabel><content src="../Text/a.xhtml#start"/></navPoint>'
               '<navPoint><navLabel><text>遠行</text></navLabel><content src="../Text/b.xhtml"/></navPoint>'
               '</navMap></ncx>')
    z.writestr('OPS/Text/a.xhtml', xhtml.format('A', '<p id="start">船到了。</p>'))
    z.writestr('OPS/Text/b.xhtml', xhtml.format('B', '<p>我們走吧。</p>'))

text = '\n'.join(captions[i] + '\n' + '\n'.join(paragraphs) for i in range(7))
(root / '遠方的渡輪.txt').write_text(text, encoding='utf-8')
(other / 'Big5.txt').write_bytes('第一章 春天\n第一封信\n第二章 秋天\n回家'.encode('big5'))
(other / 'unicode.txt').write_bytes(text.encode('utf-16'))
fb = ('<?xml version="1.0" encoding="UTF-8"?><FictionBook xmlns="http://www.gribuser.ru/xml/fictionbook/2.0" '
      'xmlns:l="http://www.w3.org/1999/xlink"><description><title-info><book-title>風向日記</book-title></title-info></description>'
      '<body><section><title><p>北風</p></title><p>海面飄著細雨。</p><image l:href="#a"/></section>'
      '<section><title><p>南風</p></title><p>遠處開來一艘小船。</p></section></body><binary id="a" content-type="image/png">' +
      base64.b64encode(images[2][1]).decode() + '</binary></FictionBook>')
(root / '風向日記.fb2').write_text(fb, encoding='utf-8')
(other / 'broken.fb2').write_text('<!DOCTYPE a [<!ENTITY x "x">]><FictionBook>&x;</FictionBook>')
(other / 'broken.cbz').write_bytes(b'not a zip')
(other / 'broken.mobi').write_bytes(b'not a mobi')
(other / 'empty.txt').write_text('  \n ')
shutil.copyfile(samples / 'sample-cp1252.mobi', root / 'Legacy.mobi')
shutil.copyfile(samples / 'sample-ncx.mobi', root / 'Index.azw3')
shutil.copyfile(samples / 'sample-unicode-huffdic.mobi', root / 'Unicode.azw')


class Worker:
    def __init__(self, path):
        self.path = path
        self.process = subprocess.Popen([exe, '--worker', path], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.i = 0

    def __enter__(self):
        self.info = self.read()[0]
        return self

    def __exit__(self, *args):
        self.process.stdin.close()
        self.process.wait(timeout=5)
        self.process.stdout.close()

    def read(self):
        line = self.process.stdout.readline()
        assert line, (self.path.name, self.process.poll())
        msg = json.loads(line)
        raw = self.process.stdout.read(msg.get('bytes', 0))
        return msg, raw

    def send(self, **msg):
        self.i += 1
        self.process.stdin.write(json.dumps(dict(msg, id=self.i)).encode() + b'\n')
        self.process.stdin.flush()
        answer, raw = self.read()
        assert answer.get('id') == self.i and 'error' not in answer, answer
        return answer, raw

    def draw(self, page):
        dims, _ = self.send(op='page', page=page)
        frame, raw = self.send(page=page, w=184, h=252, x=0, y=0, width=dims['w'], height=dims['h'])
        assert frame['event'] == 'frame' and len(raw) == 184 * 252 * 4
        assert max(raw[3::4]) == 255
        return raw


for p in sorted(root.iterdir()):
    if p.name.startswith('.'):
        continue
    with Worker(p) as worker:
        info = worker.info
        assert info['event'] == 'ready', (p, info)
        book = info['book']
        chapters = book['chapters']
        assert chapters and info['pages'] >= len(chapters)
        first = worker.draw(1)
        if book['comic']:
            assert not book['reflow'] and info['pages'] == 3
            assert [c['name'] for c in chapters] == ['1.png', '2.png', '10.png']
            for i, color in enumerate(colors):
                assert list(worker.draw(i+1)[:3]) == list(color)
        elif p.suffix == '.epub':
            assert [c['name'] for c in chapters] == captions and book['bookTitle'] == '海岸來信', chapters
            assert list(worker.draw(chapters[4]['page']-1)[:3]) == list(colors[0])
            assert first != worker.draw(2)
            assert min(first[4*184*12:4*184*221:4]) < 155
            page = chapters[1]['page'] + 1
            bigger, _ = worker.send(op='reflow', page=page, font=40)
            assert bigger['pages'] > info['pages'] and bigger['book']['fontSize'] == 40
            ch = bigger['book']['chapters']
            assert ch[1]['page'] <= bigger['page'] < ch[2]['page']
            assert worker.draw(bigger['page']) != first
            normal, _ = worker.send(op='reflow', page=bigger['page'], font=28)
            assert normal['pages'] == info['pages'] and normal['book']['chapters'] == chapters
        elif p.suffix == '.fb2':
            assert [c['name'] for c in chapters] == ['北風','南風']
            assert list(worker.draw(2)[:3]) == list(colors[1])
        elif p.suffix == '.txt':
            assert len(chapters) == 7
        elif p.suffix == '.azw3':
            assert book['kindle8'] and len(chapters) == 4
        elif p.suffix in ('.mobi', '.azw'):
            assert info['pages'] > 5
        worker.draw(info['pages'])
        thumb = subprocess.check_output([exe, '--thumbnail', p], timeout=20)
        assert thumb.startswith(b'\x89PNG')
        print('PASS', p.suffix, info['pages'], 'pages', len(chapters), 'sections, image output and thumbnail', flush=True)

with Worker(other / 'classic.epub') as worker:
    assert worker.info['book']['chapters'] == [{'name': '靠岸', 'page': 1}, {'name': '遠行', 'page': 2}]
    assert worker.draw(1) != worker.draw(2)
print('PASS EPUB 2 NCX labels, relative references and spine order')
for name, n in [('Big5.txt', 2), ('unicode.txt', 7)]:
    with Worker(other / name) as worker:
        assert len(worker.info['book']['chapters']) == n, worker.info
for path in [other / s for s in ('locked.epub','missing.epub','broken.fb2','broken.cbz','broken.mobi','empty.txt')] + list(samples.glob('sample-drm-*.mobi')):
    with Worker(path) as worker:
        assert worker.info['event'] == 'error', worker.info
        if path.name.startswith(('locked','sample-drm')):
            assert 'DRM' in worker.info['error'], worker.info
assert not (out / 'ignore.png').exists()
print('PASS UTF-16, Big5, protected books, corrupt content and unsafe paths')
