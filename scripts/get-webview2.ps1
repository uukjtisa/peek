# Downloads the WebView2 SDK headers and static loader into third_party/webview2.
$ErrorActionPreference = 'Stop'
$version = '1.0.4402.50'
$sha256 = 'CE932A5FC2E49A050839434EEC3D31F8FF0B7CB8E2FFCC79CB541B256F4B1F2B'
$root = Split-Path $PSScriptRoot
$zip = Join-Path ([IO.Path]::GetTempPath()) "webview2-$version.zip"
$out = Join-Path ([IO.Path]::GetTempPath()) "webview2-$version"
Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $zip
if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha256) { throw 'The WebView2 SDK download does not match its known hash.' }
Expand-Archive $zip $out -Force
New-Item -ItemType Directory -Force (Join-Path $root 'third_party') | Out-Null
Copy-Item (Join-Path $out 'build\native') (Join-Path $root 'third_party\webview2') -Recurse -Force
