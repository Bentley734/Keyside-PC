[CmdletBinding(SupportsShouldProcess=$true)]
param([string]$VodkaDir = (Join-Path $env:LOCALAPPDATA 'VODKA'))
$ErrorActionPreference='Stop'
function Assert-KeysidePath([string]$Path, [bool]$Folder) {
    $item = Get-Item -LiteralPath $Path -Force
    if ($item.PSProvider.Name -ne 'FileSystem' -or $item.PSIsContainer -ne $Folder -or
        ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected a regular file or directory at $Path."
    }
}
$runner = Get-Item -LiteralPath $VodkaDir -Force
Assert-KeysidePath $runner.FullName $true
for ($parent = $runner.Parent; $parent; $parent = $parent.Parent) {
    Assert-KeysidePath $parent.FullName $true
}
$root = $runner.FullName
$source = Join-Path $PSScriptRoot 'plugins\Keyside.asi'
if (!(Test-Path -LiteralPath $source -PathType Leaf)) {
    $source = Join-Path $PSScriptRoot 'build\Keyside.asi'
}
if (!(Test-Path -LiteralPath $source -PathType Leaf)) { throw 'Extract the Keyside ZIP or run Build.cmd first.' }
Assert-KeysidePath (Split-Path -Parent $source) $true
Assert-KeysidePath $source $false
foreach ($part in 'profiles','plugins','vise_core.dll','vise.ini','profiles\natives.1.0.2.1.json') {
    if (!(Test-Path -LiteralPath (Join-Path $root $part))) { throw "Missing $part under $root. Select your VISE runner folder." }
    Assert-KeysidePath (Join-Path $root $part) ($part -in 'profiles','plugins')
}
$plugins = Join-Path $root 'plugins'
$disabled = Join-Path $plugins '.disabled'
if (Test-Path -LiteralPath $disabled) {
    Assert-KeysidePath $disabled $true
}
if (!(Select-String -LiteralPath (Join-Path $root 'vise.ini') -Pattern '^\s*enable_overlay\s*=\s*(true|1|yes)\b' -Quiet)) {
    throw 'Enable the VISE overlay in vise.ini before playing with Keyside.'
}
foreach ($folder in $plugins,(Join-Path $root 'mods')) {
    if (!(Test-Path -LiteralPath $folder)) { continue }
    Assert-KeysidePath $folder $true
    foreach ($file in Get-ChildItem -LiteralPath $folder -File -Force) {
        if ($file.Name -match '^homestead\.(dll|asi)$') {
            Write-Warning 'Disable Homestead to avoid overlapping listings and competing changes to Key Lento. Keep its data folder for photos.'
        } elseif ($file.Name -match '^home[-_ ]?sweet[-_ ]?home\.(dll|asi)$') {
            Write-Warning 'Disable Home Sweet Home (HomeSweetHome) before using Keyside. Both can change the Key Lento house.'
        }
    }
}
$dest = Join-Path $plugins 'Keyside.asi'
$inactive = Join-Path $disabled 'Keyside.asi'
$known = @{
    '5D16DEEBB033651CF24BB0480DF21A2C963A050F42998B320619441476E7EDB5' = '0.3.1-test.1'
    '543B7E14F35E75D5ABFB68FD01F6B87E4BA066CB31DFC1A1B1CC63C4011FD8A3' = '0.3.0-test.1'
    '9E0F3100FCD1AC2C7DBC0005297FBFFDE20A1F135E1600CBB611DE90C7403EC0' = '0.3.0'
    '5F7D7303182D75A7B4461947F13B78215D14BA9B6442F7ED4979AC627857CA0C' = '0.1.0'
    '4AD3FF7BAD8C73EB6DC99D770E594EF3AEBDEB45A2F438222EF96FB056BBA4BC' = '0.2.0'
}
$newHash=(Get-FileHash -LiteralPath $source).Hash
$existing = $null
$action = 'Install Keyside 0.3.2-test.1 as a new VISE plugin'
if (Test-Path -LiteralPath $dest) {
    if (Test-Path -LiteralPath $inactive) {
        throw 'Both active and disabled copies of Keyside exist. Move one outside plugins first.'
    }
    $existing = $dest
} elseif (Test-Path -LiteralPath $inactive) {
    $existing = $inactive
}
if ($existing) {
    Assert-KeysidePath $existing $false
    $existingHash = (Get-FileHash -LiteralPath $existing).Hash
    if ($newHash -eq $existingHash -and $existing -eq $dest) {
        Write-Output 'This build is already installed.'
        return
    }
    if ($newHash -eq $existingHash) {
        $action = 'Re-enable Keyside 0.3.2-test.1'
    } else {
        $version = $known[$existingHash]
        if (!$version) {
            throw "An unrecognized build exists at $existing. With the game closed, move that file outside plugins first."
        }
        $backup = Join-Path $root "Keyside-v$version.asi.disabled"
        if (Test-Path -LiteralPath $backup) { throw "A backup already exists at $backup. Move it before upgrading." }
        $action = "Back up $existing to $backup and enable Keyside 0.3.2-test.1"
    }
}
if ($PSCmdlet.ShouldProcess($dest,$action)) {
    $running = Get-Process -Name 'vodka','game_scarlett_master' -ErrorAction SilentlyContinue |
        Where-Object { !$_.Path -or (Split-Path -Parent $_.Path) -eq $root -or $_.ProcessName -eq 'game_scarlett_master' }
    if ($running) { throw 'Close the game and VODKA before installing.' }
    if ($existing -and $newHash -eq $existingHash) {
        if ((Get-FileHash -LiteralPath $existing).Hash -ne $newHash) { throw 'The disabled copy changed.' }
        [IO.File]::Move($existing,$dest)
    } else {
        $staging=Join-Path $root ("Keyside-" + [guid]::NewGuid().ToString('N') + '.tmp')
        [IO.File]::Copy($source,$staging,$false)
        $moved = $false
        try {
            if ((Get-FileHash -LiteralPath $staging).Hash -ne $newHash) { throw 'Staged plugin verification failed.' }
            if ($existing) {
                Assert-KeysidePath $existing $false
                if ((Get-FileHash -LiteralPath $existing).Hash -ne $existingHash) { throw 'The existing plugin changed.' }
                # Both moves refuse to overwrite a file created after the checks above.
                [IO.File]::Move($existing,$backup)
                $moved = $true
                if ((Get-FileHash -LiteralPath $backup).Hash -ne $existingHash) { throw "Check the backup at $backup." }
            }
            [IO.File]::Move($staging,$dest)
        } catch {
            if ($moved -and !(Test-Path -LiteralPath $existing)) { [IO.File]::Move($backup,$existing) }
            throw
        } finally {
            if (Test-Path -LiteralPath $staging) { [IO.File]::Delete($staging) }
        }
        if ($moved) { Write-Output "Previous plugin saved to $backup" }
    }
    if ($newHash -ne (Get-FileHash -LiteralPath $dest).Hash) {
        throw "File verification failed. Check $dest before starting."
    }
    Write-Output "Installed $dest. In free roam, open Keyside on iFruit."
}
