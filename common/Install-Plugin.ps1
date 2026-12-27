# Shared by the install.ps1 of each plugin: copies the built DLL into a mod and checks the copy.
# Returns the plugin folder of the mod. Saved settings are not touched.
function Install-PluginDll {
	param(
		[Parameter(Mandatory)][string]$Plugin,
		[Parameter(Mandatory)][string]$Dll,
		[Parameter(Mandatory)][string]$Mod,
		[Parameter(Mandatory)][string]$GameDir
	)
	$from = Join-Path (Split-Path $PSScriptRoot) "build\plugins\$Plugin\Release\$Dll"
	$to = Join-Path $GameDir "mods\$Mod\d2rloader\plugins"
	if (!(Test-Path $from)) { throw "Build it first: $from" }
	if (Get-Process D2R, D2RLoader -ErrorAction SilentlyContinue) { throw 'Close the game first, then run this again.' }
	if (!(Test-Path $to)) { throw "Plugin folder not found: $to" }
	Copy-Item $from $to -Force
	$target = Join-Path $to $Dll
	if ((Get-FileHash $from).Hash -ne (Get-FileHash $target).Hash) { throw "Copy failed: $target" }
	Write-Host "Installed $target"
	$to
}
