# Installs the built CharacterProfiles into a mod. Saved settings are not touched.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$null = Install-PluginDll -Plugin 'CharacterProfiles' -Dll 'd2rl-shimizoki-character-profiles.dll' -Mod $Mod -GameDir $GameDir
