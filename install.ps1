# Installs a built plugin into a mod. Saved settings are not touched.
#   .\install.ps1 TZTweaks
#   .\install.ps1 RepositionPOI -Mod Test
param(
	[Parameter(Mandatory)][ValidateSet('TZTweaks', 'RepositionPOI', 'DropTweaks', 'SpriteTest')][string]$Plugin,
	[string]$Mod = 'Test'
)
$ErrorActionPreference = 'Stop'
$dll = @{
	TZTweaks      = 'd2rl-shimizoki-tz-tweaks.dll'
	RepositionPOI = 'd2rl-shimizoki-reposition-poi.dll'
	DropTweaks    = 'd2rl-shimizoki-drop-tweaks.dll'
	SpriteTest    = 'd2rl-shimizoki-sprite-test.dll'
}[$Plugin]
$from = Join-Path $PSScriptRoot "build\plugins\$Plugin\Release\$dll"
$to = "C:\Program Files (x86)\Diablo II Resurrected\mods\$Mod\d2rloader\plugins"
if (!(Test-Path $from)) { throw "Build it first: $from" }
if (Get-Process D2R, D2RLoader -ErrorAction SilentlyContinue) { throw 'Close the game first, then run this again.' }
if (!(Test-Path $to)) { throw "Plugin folder not found: $to" }
Copy-Item $from $to -Force
$target = Join-Path $to $dll
if ((Get-FileHash $from).Hash -ne (Get-FileHash $target).Hash) { throw "Copy failed: $target" }
"Installed $target"
