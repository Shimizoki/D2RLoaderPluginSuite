# Installs the built KillCounter into a mod. Saved settings are not touched.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
#   .\install.ps1 -ReplaceOriginal   (also turns off Monster Kill Counter and takes over its settings)
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected',
	[switch]$ReplaceOriginal
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$to = Install-PluginDll -Plugin 'KillCounter' -Dll 'd2rl-shimizoki-kill-counter.dll' -Mod $Mod -GameDir $GameDir

$old = Join-Path $to 'd2rl-monster-kill-counter.dll'
$tables = Join-Path $to 'd2rl-shimizoki-kill-counter.mpq\data\global\excel\d2rloader\shimizoki-kill-counter'
$oldTables = Join-Path $to 'd2rl-monster-kill-counter.mpq\data\global\excel\d2rloader\monster-kill-counter'
$config = Join-Path (Split-Path $to) 'config'
New-Item -ItemType Directory -Force $tables | Out-Null
# Reward tables and settings are only copied if they are not there, so edits stay.
foreach ($pair in @(@('rewards.txt', 'monsterkillcounter.txt'), @('rewardshc.txt', 'monsterkillcounterhc.txt'))) {
	$new = Join-Path $tables $pair[0]
	if (Test-Path $new) { continue }
	$source = Join-Path $oldTables $pair[1]
	if (!(Test-Path $source)) { $source = Join-Path $PSScriptRoot "data\global\excel\d2rloader\shimizoki-kill-counter\$($pair[0])" }
	Copy-Item $source $new
	"Reward table $new from $source"
}
$newConfig = Join-Path $config 'shimizoki-kill-counter.toml'
$oldConfig = Join-Path $config 'monster-kill-counter.toml'
if (!(Test-Path $newConfig) -and (Test-Path $oldConfig)) {
	Copy-Item $oldConfig $newConfig
	"Settings copied from $oldConfig"
}
if (Test-Path $old) {
	if ($ReplaceOriginal) {
		Move-Item $old "$old.disabled" -Force
		"Turned off Monster Kill Counter. Rename $old.disabled to turn it on again."
	} else {
		Write-Warning 'Monster Kill Counter is still installed, so this plugin will not load. Run again with -ReplaceOriginal.'
	}
}
