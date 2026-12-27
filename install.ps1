# Installs a built plugin into a mod: runs the install.ps1 of that plugin with the other arguments.
#   .\install.ps1 TZTweaks
#   .\install.ps1 RepositionPOI -Mod Test
#   .\install.ps1 KillCounter -ReplaceOriginal
param(
	[Parameter(Mandatory)][ValidateSet('DropTweaks', 'KillCounter', 'RepositionPOI', 'SpriteTest', 'TZTweaks')][string]$Plugin,
	[string]$Mod,
	[string]$GameDir,
	[switch]$ReplaceOriginal
)
$ErrorActionPreference = 'Stop'
$null = $PSBoundParameters.Remove('Plugin')
& (Join-Path $PSScriptRoot "plugins\$Plugin\install.ps1") @PSBoundParameters
