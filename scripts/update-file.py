"""Makes build/update.json, which every release carries beside peek.exe. Peek reads it to know there is a newer version.

  python scripts/update-file.py          after the final build; then attach both files to the release v<version>
"""
import hashlib, json, re
version = re.search(r'PEEK_VERSION L"([\d.]+)"', open('src/app/version.h', encoding='utf-8').read()).group(1)
exe = open('build/peek.exe', 'rb').read(); home = 'https://github.com/uukjtisa/peek/releases/'
assert version.encode('utf-16-le') in exe, 'build/peek.exe is another version'
json.dump({'tag_name': 'v' + version, 'html_url': home + 'tag/v' + version, 'draft': False, 'prerelease': False, 'assets': [
    {'name': 'peek.exe', 'size': len(exe), 'digest': 'sha256:' + hashlib.sha256(exe).hexdigest(), 'browser_download_url': f'{home}download/v{version}/peek.exe'}]},
    open('build/update.json', 'w', encoding='utf-8', newline='\n'), indent=1)
print('build/update.json for', version, len(exe), 'bytes')
