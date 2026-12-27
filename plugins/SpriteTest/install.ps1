# Installs the built SpriteTest into a mod. Saved settings are not touched.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$null = Install-PluginDll -Plugin 'SpriteTest' -Dll 'd2rl-shimizoki-sprite-test.dll' -Mod $Mod -GameDir $GameDir
