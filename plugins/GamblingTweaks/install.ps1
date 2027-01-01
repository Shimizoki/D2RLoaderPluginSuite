# Installs the built GamblingTweaks into a mod. Saved settings are not touched.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$null = Install-PluginDll -Plugin 'GamblingTweaks' -Dll 'd2rl-shimizoki-gambling-tweaks.dll' -Mod $Mod -GameDir $GameDir
