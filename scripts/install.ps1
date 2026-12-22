# Copies the built peek.exe to ~/.local/bin and adds a Start menu entry. Changes no file associations.
$ErrorActionPreference = 'Stop'
$exe = Join-Path (Split-Path $PSScriptRoot) 'build\peek.exe'
$dir = Join-Path $HOME '.local\bin'
$to = Join-Path $dir 'peek.exe'
New-Item -ItemType Directory -Force $dir | Out-Null
# A running program can't be overwritten, but it can be renamed: an open Peek carries on, and the next start is the new one.
$old = Join-Path $dir 'peek.previous.exe'
if (Test-Path $old) { try { Remove-Item $old -Force -ErrorAction Stop } catch { $old = Join-Path $dir "peek.previous-$PID.exe" } }
if (Test-Path $to) { Move-Item $to $old }
try { Copy-Item $exe $to } catch { if (Test-Path $old) { Move-Item $old $to }; throw }
$link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Peek.lnk'))
$link.TargetPath = $to; $link.WorkingDirectory = $HOME; $link.Description = 'A small browser for pages and mockups'; $link.Save()
"Installed $(& $to --version | Out-String)".Trim() + " to $to"
