# Copies the built peek.exe to where Peek is installed (~/.local/bin when it isn't yet) and adds a Start menu entry. Changes no file associations.
$ErrorActionPreference = 'Stop'
$exe = Join-Path (Split-Path $PSScriptRoot) 'build\peek.exe'
$first = Join-Path $HOME '.local\bin'
$listed = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Peek'
$place = (Get-ItemProperty $listed -ErrorAction SilentlyContinue).InstallLocation
$dir = if ($place -and (Test-Path (Join-Path $place 'peek.exe'))) { $place } else { $first }
$to = Join-Path $dir 'peek.exe'
New-Item -ItemType Directory -Force $dir | Out-Null
# A running program can't be overwritten, but it can be renamed: an open Peek carries on, and the next start is the new one.
$old = Join-Path $dir 'peek.previous.exe'
if (Test-Path $old) { try { Remove-Item $old -Force -ErrorAction Stop } catch { $old = Join-Path $dir "peek.previous-$PID.exe" } }
if (Test-Path $to) { Move-Item $to $old }
try { Copy-Item $exe $to } catch { if (Test-Path $old) { Move-Item $old $to }; throw }
# The parts this exe was built with (document tools, RedDot, games), so nothing has to be downloaded. Peek only uses one whose fingerprint it knows.
$parts = Join-Path $env:LOCALAPPDATA 'Peek\Parts'
New-Item -ItemType Directory -Force $parts | Out-Null
foreach ($pack in Get-ChildItem (Join-Path (Split-Path $PSScriptRoot) 'build\parts') -Filter *.pack) {
    $name = '{0}-{1}.pack' -f $pack.BaseName, (Get-FileHash $pack.FullName -Algorithm SHA256).Hash.Substring(0, 8).ToLower()
    $there = Join-Path $parts $name
    if (-not (Test-Path $there)) { Copy-Item $pack.FullName "$there.part"; Move-Item "$there.part" $there }
}
$link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Peek.lnk'))
$link.TargetPath = $to; $link.WorkingDirectory = $HOME; $link.Description = 'A small browser for pages and mockups'; $link.Save()
# Peek was moved with its setup, but programs that are already running still know the first place. The copy there hands everything to the installed one.
$copy = Join-Path $first 'peek.exe'
if ($dir -ne $first -and (Test-Path $copy)) {
    Set-ItemProperty $listed -Name MovedFrom -Value $first
    $aside = Join-Path $first "peek.previous-$PID.exe"
    Move-Item $copy $aside -Force
    Copy-Item $exe $copy
    Remove-Item $aside -Force -ErrorAction SilentlyContinue
}
"Installed $(& $to --version | Out-String)".Trim() + " to $to"
