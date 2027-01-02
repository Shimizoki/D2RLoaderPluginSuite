# Builds, tests and zips a release of each plugin into dist\<Plugin>-v<version>.zip.
# A zip is extracted into a d2rloader folder, so its root is plugins\, docs\ and config\.
#   .\package.ps1                                  (all released plugins)
#   .\package.ps1 -Plugin DropTweaks
#   .\package.ps1 -Publish                         (also makes a GitHub release for each; needs gh, logged in)
# The version comes from project(... VERSION x.y.z) in the CMakeLists.txt of the plugin.
# D2RLUI is the developer reference of d2rl_ui and is not released.
[CmdletBinding()]
param(
	[ValidateSet('CharacterProfiles', 'DropTweaks', 'ExperienceTweaks', 'FastLoad', 'GamblingTweaks', 'KillCounter', 'RepositionPOI', 'TZTweaks')]
	[string[]]$Plugin = @('CharacterProfiles', 'DropTweaks', 'ExperienceTweaks', 'FastLoad', 'GamblingTweaks', 'KillCounter', 'RepositionPOI', 'TZTweaks'),
	[switch]$Publish
)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem

$info = @{
	CharacterProfiles = @{ Id = 'shimizoki-character-profiles'; Title = 'Character Profiles' }
	DropTweaks    = @{ Id = 'shimizoki-drop-tweaks'; Title = 'Drop Tweaks'; Config = $true }
	ExperienceTweaks = @{ Id = 'shimizoki-experience-tweaks'; Title = 'Experience Tweaks'; Config = $true }
	FastLoad      = @{ Id = 'shimizoki-fast-load'; Title = 'Fast Load' }
	GamblingTweaks = @{ Id = 'shimizoki-gambling-tweaks'; Title = 'Gambling Tweaks'; Config = $true }
	KillCounter   = @{ Id = 'shimizoki-kill-counter'; Title = 'Kill Counter'; Config = $true }
	RepositionPOI = @{ Id = 'shimizoki-reposition-poi'; Title = 'Reposition POI'; Config = $true }
	TZTweaks      = @{ Id = 'shimizoki-tz-tweaks'; Title = 'Terror Zone Tweaks'; Config = $true }
}

function Invoke-Checked([string]$Exe, [string[]]$Arguments) {
	& $Exe @Arguments
	if ($LASTEXITCODE -ne 0) { throw "$Exe $Arguments failed with exit code $LASTEXITCODE" }
}

# A release tag points at a commit, so the zip must be built from a commit that is on GitHub.
if ($Publish) {
	if (!(Get-Command gh -ErrorAction SilentlyContinue)) { throw 'Install the GitHub CLI (winget install GitHub.cli), then: gh auth login' }
	Invoke-Checked gh @('auth', 'status')
	if (git status --porcelain) { throw 'Commit or stash your changes first.' }
	Invoke-Checked git @('fetch', 'origin')
	$commit = git rev-parse HEAD
	if (!(git branch -r --contains $commit)) { throw 'Push this commit first.' }
}

Invoke-Checked cmake @('--preset', 'msvc')
Invoke-Checked cmake @('--build', '--preset', 'release')
Invoke-Checked ctest @('--preset', 'release')

$dist = Join-Path $PSScriptRoot 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null

foreach ($name in $Plugin) {
	$id = $info[$name].Id
	$title = $info[$name].Title
	$source = Join-Path $PSScriptRoot "plugins\$name"
	if ((Get-Content (Join-Path $source 'CMakeLists.txt') -Raw) -notmatch 'project\(\S+\s+VERSION\s+([\d.]+)') {
		throw "No version in the CMakeLists.txt of $name"
	}
	$version = $Matches[1]

	# Path in the zip -> file on disk.
	$files = [ordered]@{
		"plugins/d2rl-$id.dll"           = Join-Path $PSScriptRoot "build\plugins\$name\Release\d2rl-$id.dll"
		"docs/$id/README.md"             = Join-Path $source 'README.md'
		"docs/$id/LICENSE.txt"           = Join-Path $PSScriptRoot 'LICENSE'
		"docs/$id/PluginSDK.LICENSE.txt" = Join-Path $PSScriptRoot '..\PluginSDK\SDK-0.6.0\LICENSE'
	}
	if ($name -eq 'RepositionPOI') {
		$files["docs/$id/THIRD_PARTY_NOTICES.md"] = Join-Path $PSScriptRoot 'THIRD_PARTY_NOTICES.md'
	}
	# The default settings, written by the build.
	if ($info[$name].Config) {
		$files["config/$id.toml"] = Join-Path $PSScriptRoot "build\config\$id.toml"
	}
	$data = Join-Path $source 'data'
	if (Test-Path $data) {
		foreach ($file in Get-ChildItem $data -Recurse -File) {
			$relative = $file.FullName.Substring($data.Length + 1).Replace('\', '/')
			$files["plugins/d2rl-$id.mpq/data/$relative"] = $file.FullName
		}
	}

	# Written by hand: Compress-Archive of Windows PowerShell puts backslashes in the entry names.
	$zip = Join-Path $dist "$name-v$version.zip"
	if (Test-Path $zip) { Remove-Item $zip }
	$archive = [IO.Compression.ZipFile]::Open($zip, 'Create')
	try {
		foreach ($entry in $files.GetEnumerator()) {
			$null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $entry.Value, $entry.Key)
		}
	} finally {
		$archive.Dispose()
	}
	Write-Host "Packaged $zip"

	if (!$Publish) { continue }
	$tag = "$name-v$version"
	if (git ls-remote --tags origin "refs/tags/$tag") {
		Write-Warning "$tag is already released; raise the version to release $name again."
		continue
	}
	$notes = @(
		"$title $version for D2RLoader 1.4.2 or newer and D2R 3.4.0 (build 95032)."
		''
		'**Install:** close the game, then extract the zip into the `d2rloader` folder of your mod (`mods\<mod>\d2rloader\`).'
	)
	if ($info[$name].Config) {
		$notes += ''
		$notes += "**Updating:** the zip has the default settings in ``config\$id.toml``. To keep yours, do not replace that file."
	}
	if ($name -eq 'KillCounter') {
		$notes += ''
		$notes += '**Updating:** the zip has the default reward tables. If you edited `rewards.txt` or `rewardshc.txt`, keep your copies.'
		$notes += 'Remove `d2rl-monster-kill-counter.dll` first; the two do not load together.'
	}
	$notesFile = Join-Path $dist "$tag.md"
	Set-Content $notesFile $notes -Encoding utf8
	Invoke-Checked gh @('release', 'create', $tag, $zip, '--title', "$title v$version", '--notes-file', $notesFile, '--target', $commit)
}
