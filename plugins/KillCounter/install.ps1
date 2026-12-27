# Installs the built KillCounter into a mod. Saved settings are not touched.
#   .\install.ps1
#   .\install.ps1 -Mod MyMod
[CmdletBinding()]
param(
	[string]$Mod = 'Test',
	[string]$GameDir = 'C:\Program Files (x86)\Diablo II Resurrected'
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\common\Install-Plugin.ps1')
$to = Install-PluginDll -Plugin 'KillCounter' -Dll 'd2rl-shimizoki-kill-counter.dll' -Mod $Mod -GameDir $GameDir

$tables = Join-Path $to 'd2rl-shimizoki-kill-counter.mpq\data\global\excel\d2rloader\shimizoki-kill-counter'
New-Item -ItemType Directory -Force $tables | Out-Null
# Reward tables are only copied if they are not there, so edits stay.
foreach ($name in 'rewards.txt', 'rewardshc.txt') {
	$new = Join-Path $tables $name
	if (Test-Path $new) { continue }
	Copy-Item (Join-Path $PSScriptRoot "data\global\excel\d2rloader\shimizoki-kill-counter\$name") $new
	"Reward table $new"
}
