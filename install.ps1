# Installs a built plugin into a mod. Saved settings are not touched.
#   .\install.ps1 TZTweaks
#   .\install.ps1 RepositionPOI -Mod Test
#   .\install.ps1 KillCounter -ReplaceOriginal   (also turns off Monster Kill Counter and takes over its settings)
param(
	[Parameter(Mandatory)][ValidateSet('TZTweaks', 'RepositionPOI', 'DropTweaks', 'SpriteTest', 'KillCounter')][string]$Plugin,
	[string]$Mod = 'Test',
	[switch]$ReplaceOriginal
)
$ErrorActionPreference = 'Stop'
$dll = @{
	TZTweaks      = 'd2rl-shimizoki-tz-tweaks.dll'
	RepositionPOI = 'd2rl-shimizoki-reposition-poi.dll'
	DropTweaks    = 'd2rl-shimizoki-drop-tweaks.dll'
	SpriteTest    = 'd2rl-shimizoki-sprite-test.dll'
	KillCounter   = 'd2rl-shimizoki-kill-counter.dll'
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

if ($Plugin -eq 'KillCounter') {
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
		if (!(Test-Path $source)) { $source = Join-Path $PSScriptRoot "plugins\KillCounter\data\global\excel\d2rloader\shimizoki-kill-counter\$($pair[0])" }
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
}
