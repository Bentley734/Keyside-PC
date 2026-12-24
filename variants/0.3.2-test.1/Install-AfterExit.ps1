# One session only. Wait for the specified instance, then use the regular installer.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][int]$GameId,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$NewHash,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$InstallerHash
)
$ErrorActionPreference='Stop'
$oldHash='5D16DEEBB033651CF24BB0480DF21A2C963A050F42998B320619441476E7EDB5'
$runner=Join-Path $env:LOCALAPPDATA 'VODKA'
$old=Join-Path $runner 'plugins\Keyside.asi'
$backup=Join-Path $runner 'Keyside-v0.3.1-test.1.asi.disabled'
$installer=Join-Path $PSScriptRoot 'Install.ps1'
$plugin=Join-Path $PSScriptRoot 'build\Keyside.asi'
$report=Join-Path $PSScriptRoot "build\install-$GameId.txt"
$log=[IO.File]::Open($report,'CreateNew','Write','Read')
$writer=[IO.StreamWriter]::new($log)
$writer.AutoFlush=$true
function Assert-KeysideUpgrade {
    if ((Get-FileHash -LiteralPath $installer).Hash -ne $InstallerHash -or
        (Get-FileHash -LiteralPath $plugin).Hash -ne $NewHash -or
        (Get-FileHash -LiteralPath $old).Hash -ne $oldHash -or
        (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'plugins\Keyside.asi')) -or
        (Test-Path -LiteralPath $backup)) {
        throw 'Keyside files changed or backup already exists. Update canceled.'
    }
}
try {
    Assert-KeysideUpgrade
    $game=Get-Process -Id $GameId -ErrorAction SilentlyContinue
    if ($game) {
        if ($game.Path -ne (Join-Path $runner 'vodka.exe')) { throw 'Game ID no longer matches the runner.' }
        $writer.WriteLine("Waiting for Vodka $GameId to exit normally.")
        $game.WaitForExit()
    }
    if (Get-Process -Name 'vodka','game_scarlett_master' -ErrorAction SilentlyContinue) {
        throw 'Another game session is already open. Update canceled.'
    }
    Assert-KeysideUpgrade
    & $installer -VodkaDir $runner -Confirm:$false | ForEach-Object { $writer.WriteLine($_) }
    if ((Get-FileHash -LiteralPath $old).Hash -ne $NewHash -or
        (Get-FileHash -LiteralPath $backup).Hash -ne $oldHash) { throw 'Upgrade verification failed.' }
    $writer.WriteLine("Verified Keyside 0.3.2-test.1 and previous plugin backup.")
} catch {
    $writer.WriteLine("Stopped. $($_.Exception.Message)")
    throw
} finally {
    $writer.Dispose()
}
