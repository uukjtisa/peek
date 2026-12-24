"""Makes what a release carries beside peek.exe: build/update.json, which Peek reads to know there is a newer version, and the zip with everything in it.

  python scripts/update-file.py          after the final build; then attach peek.exe, update.json, the packs and the zip to the release v<version>
"""
import glob, hashlib, json, os, re, zipfile
version = re.search(r'PEEK_VERSION L"([\d.]+)"', open('src/app/version.h', encoding='utf-8').read()).group(1)
exe = open('build/peek.exe', 'rb').read(); home = 'https://github.com/uukjtisa/peek/releases/'; at = f'{home}download/v{version}/'
sha = lambda b: hashlib.sha256(b).hexdigest()
assert version.encode('utf-16-le') in exe, 'build/peek.exe is another version'
assert len(exe) < 10 << 20, 'peek.exe grew past 10 MB: something belongs in a part'
packs = {os.path.basename(f): open(f, 'rb').read() for f in sorted(glob.glob('build/parts/*.pack'))}
listed = re.findall(r'L"(\w+)", \d+, "?L?"?([0-9a-fA-F]{64})', open('build/made/parts_list.h', encoding='utf-8').read())
assert sorted(n + '.pack' for n, _ in listed) == sorted(packs), 'build/parts is not what the exe was built with'
for n, b in packs.items():
    assert any(sha(b).encode(c) in exe for c in ('ascii', 'utf-16-le')), n + ' is not the one peek.exe belongs with. Build again'
# `parts` came with 0.24.0. Older versions read `assets` only, so the first entry has to stay as it is.
json.dump({'tag_name': 'v' + version, 'html_url': home + 'tag/v' + version, 'draft': False, 'prerelease': False,
    'assets': [{'name': 'peek.exe', 'size': len(exe), 'digest': 'sha256:' + sha(exe), 'browser_download_url': at + 'peek.exe'}],
    'parts': [{'name': n[:-5], 'size': len(b), 'digest': 'sha256:' + sha(b), 'url': at + n} for n, b in packs.items()]},
    open('build/update.json', 'w', encoding='utf-8', newline='\n'), indent=1)
for old in glob.glob('build/Peek-*-full.zip'): os.remove(old)
whole = f'build/Peek-{version}-full.zip'
with zipfile.ZipFile(whole, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.writestr('Peek/peek.exe', exe); [z.writestr('Peek/Parts/' + n, b) for n, b in packs.items()]
    z.writestr('Peek/README.txt', 'Unpack this folder anywhere and open peek.exe.\r\nThe Parts folder holds the document tools, RedDot and the games, so nothing has to be downloaded later.\r\n')
print('build/update.json for', version, len(exe), 'bytes,', len(packs), 'parts,', whole, os.path.getsize(whole), 'bytes')
