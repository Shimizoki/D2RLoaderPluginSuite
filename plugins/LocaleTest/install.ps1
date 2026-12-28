# Installs the built LocaleTest into a mod. It is temporary: delete the DLL from the mod after the test.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$null = Install-PluginDll -Plugin 'LocaleTest' -Dll 'd2rl-shimizoki-locale-test.dll' -Mod $Mod -GameDir $GameDir
