# Removes the files Install.ps1 added. Your dog's saved settings stay unless you pass -RemoveSettings.
param([string]$Target = "$env:LOCALAPPDATA\Programs\DesktopDog", [string]$StartMenu = [Environment]::GetFolderPath('Programs'), [switch]$RemoveSettings)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path "$Target\DesktopDog.exe")) { throw "Desktop Dog was not found in $Target" }
if (Get-Process DesktopDog -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq "$Target\DesktopDog.exe" }) { throw 'Desktop Dog is running. Exit it from its tray icon, then run this again.' }
$files = @('DesktopDog.exe', 'README.txt', 'PERFORMANCE.txt', 'Uninstall.ps1', 'assets\golden.dog', 'assets\bichon.dog', 'assets\corgi.dog') | ForEach-Object { "$Target\$_" }
$files += "$StartMenu\Desktop Dog.lnk"
if ($RemoveSettings) { $files += "$env:LOCALAPPDATA\DesktopDog\dog.ini" }
$files | Where-Object { Test-Path $_ } | Remove-Item
foreach ($d in "$Target\assets", $Target) { if ((Test-Path $d) -and -not (Get-ChildItem $d -Force)) { Remove-Item $d } }   # only when empty
Remove-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name DesktopDog -ErrorAction SilentlyContinue
'Desktop Dog was removed.'
