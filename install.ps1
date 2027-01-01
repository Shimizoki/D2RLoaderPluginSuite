# Installs a built plugin into a mod: runs the install.ps1 of that plugin with the other arguments.
#   .\install.ps1 TZTweaks
#   .\install.ps1 RepositionPOI -Mod Test
param(
	[Parameter(Mandatory)][ValidateSet('CharacterProfiles', 'D2RLUI', 'DropTweaks', 'ExperienceTweaks', 'FastLoad', 'GamblingTweaks', 'KillCounter', 'RepositionPOI', 'TZTweaks')][string]$Plugin,
	[string]$Mod,
	[string]$GameDir
)
$ErrorActionPreference = 'Stop'
$null = $PSBoundParameters.Remove('Plugin')
& (Join-Path $PSScriptRoot "plugins\$Plugin\install.ps1") @PSBoundParameters
