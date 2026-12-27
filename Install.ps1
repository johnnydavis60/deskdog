# Copies Desktop Dog to your user folder and adds a Start menu shortcut. Needs no administrator rights.
param([string]$Target = "$env:LOCALAPPDATA\Programs\DesktopDog", [string]$StartMenu = [Environment]::GetFolderPath('Programs'), [switch]$NoLaunch)
$ErrorActionPreference = 'Stop'
if (Get-Process DesktopDog -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq "$Target\DesktopDog.exe" }) { throw 'Desktop Dog is running. Exit it from its tray icon, then run this again.' }
New-Item -ItemType Directory -Force "$Target\assets" | Out-Null
foreach ($f in 'DesktopDog.exe', 'README.txt', 'PERFORMANCE.txt', 'Uninstall.ps1') { Copy-Item "$PSScriptRoot\$f" $Target -Force }
Copy-Item "$PSScriptRoot\assets\*.dog" "$Target\assets" -Force
$link = (New-Object -ComObject WScript.Shell).CreateShortcut("$StartMenu\Desktop Dog.lnk")
$link.TargetPath = "$Target\DesktopDog.exe"; $link.WorkingDirectory = $Target; $link.Save()
"Installed to $Target"
if (-not $NoLaunch) { Start-Process "$Target\DesktopDog.exe" }
