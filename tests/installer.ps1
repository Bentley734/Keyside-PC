# Exercise the packaged installer against text fixtures in a disposable runner.
$ErrorActionPreference = 'Stop'
$temp = (Get-Item -LiteralPath ([IO.Path]::GetTempPath())).FullName
$work = Join-Path $temp ('Keyside-test-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -Path $work -ItemType Directory
$install = Join-Path $work 'Install.ps1'
$runner = Join-Path $work 'Fake runner'
$dest = Join-Path $runner 'plugins\Keyside.asi'
$off = Join-Path $runner 'plugins\.disabled\Keyside.asi'
$backup = Join-Path $runner 'Keyside-v0.2.0.asi.disabled'
function Assert-Fixture([bool]$ok, [string]$description) {
    if (!$ok) { throw "Failed test for $description" }
}
function Assert-InstallRefused([string]$reason) {
    try { & $install -VodkaDir $runner -Confirm:$false }
    catch {
        if ($_.Exception.Message -notmatch $reason) { throw }
        return
    }
    throw "Unexpectedly accepted $reason"
}
try {
    foreach ($dir in 'plugins','Fake runner\plugins\.disabled','Fake runner\profiles','Fake runner\mods') {
        $null = [IO.Directory]::CreateDirectory((Join-Path $work $dir))
    }
    [IO.File]::WriteAllText((Join-Path $work 'plugins\Keyside.asi'),'new')
    [IO.File]::WriteAllText((Join-Path $runner 'vise.ini'),'enable_overlay = true')
    [IO.File]::WriteAllText((Join-Path $runner 'vise_core.dll'),'stub')
    [IO.File]::WriteAllText((Join-Path $runner 'profiles\natives.1.0.2.1.json'),'{}')
    $scriptText = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '..\Install.ps1')
    # Substitute fixture hashes in the temporary copy only.
    foreach ($hash in '5F7D7303182D75A7B4461947F13B78215D14BA9B6442F7ED4979AC627857CA0C',
                      '4AD3FF7BAD8C73EB6DC99D770E594EF3AEBDEB45A2F438222EF96FB056BBA4BC') {
        [IO.File]::WriteAllText($off,$hash.Substring(0,4))
        $scriptText = $scriptText.Replace($hash,(Get-FileHash -LiteralPath $off).Hash)
    }
    [IO.File]::WriteAllText($install,$scriptText)
    $conflict = Join-Path $runner 'mods\HomeSweetHome.dll'
    [IO.File]::WriteAllText($conflict,'stub')
    & $install -VodkaDir $runner -WhatIf -WarningVariable notices
    Assert-Fixture ("$notices" -match 'HomeSweetHome') 'conflict warning'
    Assert-Fixture ((Test-Path -LiteralPath $off) -and !(Test-Path -LiteralPath $dest) -and
        !(Test-Path -LiteralPath $backup)) 'dry run'
    [IO.File]::Move($conflict,"$conflict.disabled")
    & $install -VodkaDir $runner -Confirm:$false -WarningAction Stop
    Assert-Fixture ([IO.File]::ReadAllText($backup) -eq '4AD3' -and !(Test-Path -LiteralPath $off) -and
        [IO.File]::ReadAllText($dest) -eq 'new') 'disabled 0.2.0 upgrade'
    & $install -VodkaDir $runner -Confirm:$false
    [IO.File]::Move($dest,$off)
    & $install -VodkaDir $runner -Confirm:$false
    Assert-Fixture ([IO.File]::ReadAllText($dest) -eq 'new' -and !(Test-Path -LiteralPath $off)) 're-enable'
    [IO.File]::WriteAllText($dest,'5F7D')
    & $install -VodkaDir $runner -Confirm:$false
    Assert-Fixture ([IO.File]::ReadAllText((Join-Path $runner 'Keyside-v0.1.0.asi.disabled')) -eq '5F7D') 'active 0.1.0 backup'
    [IO.File]::WriteAllText($dest,'4AD3')
    Assert-InstallRefused 'backup already exists'
    [IO.File]::Delete($backup)
    & $install -VodkaDir $runner -Confirm:$false
    Assert-Fixture ([IO.File]::ReadAllText($backup) -eq '4AD3') 'active 0.2.0 backup'
    [IO.File]::WriteAllText($dest,'unknown')
    Assert-InstallRefused 'unrecognized build'
    [IO.File]::Move($dest,$off)
    Assert-InstallRefused 'unrecognized build'
    [IO.File]::WriteAllText($dest,'new')
    Assert-InstallRefused 'Both active and disabled'
    Assert-Fixture ([IO.File]::ReadAllText($off) -eq 'unknown') 'unchanged unrecognized copy'
    [IO.File]::Delete($off)
    [IO.File]::Delete($dest)
    & $install -VodkaDir $runner -Confirm:$false
    Assert-Fixture ([IO.File]::ReadAllText($dest) -eq 'new') 'new installation'
    Write-Output 'Keyside installer tests passed.'
} finally {
    $resolved = (Resolve-Path -LiteralPath $work).ProviderPath
    if ($resolved -eq $work -and (Split-Path -Leaf $resolved) -match '^Keyside-test-[0-9a-f]{32}$') {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
