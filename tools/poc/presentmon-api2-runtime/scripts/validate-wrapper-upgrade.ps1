<#
.SYNOPSIS
    Executes the ClawHUD PresentMon wrapper MSI upgrade matrix and API smoke check.

.DESCRIPTION
    Runs the wrapper packages through real elevated msiexec transactions and
    validates the installed runtime payload and API version:

      1. previous -> current : the committed wrapper is upgraded in place. Exactly
                             one wrapper product remains, at the current version,
                             and the shared service + API2 middleware stay valid.
      2. current -> current : repair / reinstall must not create a duplicate
                              product.
      3. (optional, only with -NewerCleanup3Msi) newer -> current : a genuine
         downgrade between two MajorUpgrade-authored wrappers must be rejected.

    Downgrade rejection is NOT asserted for the legacy 1.0.0.0 wrapper: that
    package predates the <MajorUpgrade> authoring and has no Upgrade table, so it
    cannot detect or reject a newer installed product. See the active runtime
    provenance for the shipped-wrapper history.

    Run on a throwaway VM or a machine where reinstalling the PresentMon shared
    runtime is acceptable. NOT run by CI or by normal ClawHUD builds. Requires an
    elevated PowerShell session.

.PARAMETER PreviousMsi
    The previous committed ClawHUD wrapper (ProductVersion 2.6.0).

.PARAMETER CurrentMsi
    The current wrapper under test (ProductVersion = the bundled runtime pin).

.PARAMETER NewerCleanup3Msi
    Optional. A genuinely newer MajorUpgrade-authored wrapper, used only for the
    downgrade-rejection step.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string]$PreviousMsi,
    [Parameter(Mandatory)] [string]$CurrentMsi,
    [string]$ExpectedPreviousVersion = '2.6.0',
    [string]$ExpectedCurrentVersion = '2.6.1',
    [string]$ExpectedPreviousMsiSha256 = '72efde8ac2f5f49d52a790d826d7666ca2f9d15e36add483370cc8e6ceeaf90e',
    [string]$NewerCleanup3Msi = ''
)

$ErrorActionPreference = 'Stop'

if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'validate-wrapper-upgrade.ps1 must be run from an elevated PowerShell session.'
}

$previous = (Resolve-Path $PreviousMsi).Path
$current = (Resolve-Path $CurrentMsi).Path
$newer = if ($NewerCleanup3Msi) { (Resolve-Path $NewerCleanup3Msi).Path } else { '' }
$smokeTest = Join-Path (Split-Path -Parent $current) 'smoke-test\PresentMonApi2SmokeTest.exe'
if (-not (Test-Path -LiteralPath $smokeTest -PathType Leaf)) {
    throw "The API smoke client was not found beside the current MSI build: $smokeTest"
}
$installedRoot = Join-Path $env:ProgramFiles 'Intel\PresentMonSharedService'

function Get-MsiProductVersion([string]$path) {
    $installer = New-Object -ComObject WindowsInstaller.Installer
    $database = $installer.OpenDatabase($path, 0)
    $view = $database.OpenView('SELECT `Value` FROM `Property` WHERE `Property`=''ProductVersion''')
    $view.Execute()
    $record = $view.Fetch()
    if (-not $record) { throw "ProductVersion is missing from MSI: $path" }
    return $record.StringData(1)
}

$previousMsiVersion = Get-MsiProductVersion $previous
$currentMsiVersion = Get-MsiProductVersion $current
$previousMsiHash = (Get-FileHash -LiteralPath $previous -Algorithm SHA256).Hash.ToLowerInvariant()
if ($previousMsiVersion -ne $ExpectedPreviousVersion) {
    throw "previous MSI version is $previousMsiVersion, expected $ExpectedPreviousVersion"
}
if ($previousMsiHash -ne $ExpectedPreviousMsiSha256.ToLowerInvariant()) {
    throw "previous MSI is not the committed pre-#297 wrapper: SHA-256 $previousMsiHash, expected $ExpectedPreviousMsiSha256"
}
if ($currentMsiVersion -ne $ExpectedCurrentVersion) {
    throw "current MSI version is $currentMsiVersion, expected $ExpectedCurrentVersion"
}

function Invoke-Msi([string]$path) {
    $log = [System.IO.Path]::GetTempFileName()
    $p = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
        '/i', ('"' + $path + '"'), '/qn', '/norestart', '/l*v', ('"' + $log + '"'))
    Write-Host "  msiexec /i $([System.IO.Path]::GetFileName($path)) -> exit $($p.ExitCode)  (log: $log)"
    return [pscustomobject]@{ ExitCode = $p.ExitCode; LogPath = $log }
}

function Assert-MsiCompletedWithoutReboot($result, [string]$operation) {
    if ($result.ExitCode -eq 3010) {
        throw "$operation returned 3010 (reboot required); reboot and validate readiness before continuing. This is not an immediate upgrade pass. MSI log: $($result.LogPath)"
    }
    if ($result.ExitCode -ne 0) {
        throw "$operation failed with MSI exit $($result.ExitCode). MSI log: $($result.LogPath)"
    }
}

function Assert-ActionOrder([string]$logPath) {
    $text = Get-Content -LiteralPath $logPath -Raw
    $stop = [regex]::Match($text, 'Action start \d{2}:\d{2}:\d{2}: StopServices\.')
    $files = [regex]::Match($text, 'Action start \d{2}:\d{2}:\d{2}: InstallFiles\.')
    $installService = [regex]::Match($text, 'Action start \d{2}:\d{2}:\d{2}: InstallServices\.')
    $start = [regex]::Match($text, 'Action start \d{2}:\d{2}:\d{2}: StartServices\.')
    $removeMatches = [regex]::Matches($text, 'Action start \d{2}:\d{2}:\d{2}: RemoveExistingProducts\.')
    $remove = if ($removeMatches.Count) { $removeMatches[$removeMatches.Count - 1] } else { $null }
    if (-not $stop.Success -or -not $files.Success -or -not $installService.Success -or
        -not $start.Success -or -not $remove -or
        -not ($stop.Index -lt $files.Index -and $files.Index -lt $installService.Index -and
            $installService.Index -lt $start.Index -and $start.Index -lt $remove.Index)) {
        throw "MSI log does not show StopServices < InstallFiles < InstallServices < StartServices < RemoveExistingProducts. Review $logPath"
    }
    Write-Host "  action order: StopServices($($stop.Index)) < InstallFiles($($files.Index)) < InstallServices($($installService.Index)) < StartServices($($start.Index)) < RemoveExistingProducts($($remove.Index))"
}

function Get-WrapperProducts {
    Get-ItemProperty `
        'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*',
        'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' `
        -ErrorAction SilentlyContinue |
      Where-Object DisplayName -eq 'ClawHUD PresentMon Shared Runtime' |
      Select-Object PSChildName, DisplayVersion
}

function Assert-SingleWrapperProduct([string]$version) {
    $p = @(Get-WrapperProducts)
    if ($p.Count -ne 1 -or $p[0].DisplayVersion -ne $version) {
        throw "expected exactly one wrapper product at $version, got: $($p | Out-String)"
    }
}

function Assert-RuntimeHealthy([string]$ExpectedVersion = $ExpectedCurrentVersion) {
    $svc = Get-Service PresentMonSharedService -ErrorAction SilentlyContinue
    if (-not $svc) { throw 'PresentMonSharedService is not registered.' }
    if ($svc.Status -ne 'Running') { throw "PresentMonSharedService is not running: $($svc.Status)" }
    $serviceProcess = Get-CimInstance Win32_Service -Filter "Name='PresentMonSharedService'"
    if (-not $serviceProcess -or $serviceProcess.ProcessId -eq 0) {
        throw 'PresentMonSharedService is RUNNING without a service process ID.'
    }
    $mw = (Get-ItemProperty 'HKLM:\SOFTWARE\INTEL\PresentMon\Service' -Name sharedMiddlewarePath -ErrorAction SilentlyContinue).sharedMiddlewarePath
    if (-not $mw -or -not (Test-Path $mw)) { throw "middleware path missing: $mw" }
    if ((Get-Item $mw).Name -ne 'PresentMonAPI2.dll') { throw "unexpected middleware file: $mw" }
    $manifest = Join-Path $installedRoot 'ddETWExternal.xml'
    if (-not (Test-Path -LiteralPath $manifest -PathType Leaf)) { throw "NVIDIA ETW manifest is missing: $manifest" }
    $payload = @(
        (Join-Path $installedRoot 'PresentMonService.exe'),
        $mw,
        $manifest
    )
    foreach ($path in $payload) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "runtime payload is missing: $path" }
        $file = Get-Item -LiteralPath $path
        $version = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($path).FileVersion
        $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
        Write-Host "  payload: $($file.Name) version=$version sha256=$hash"
        if ($file.Name -in @('PresentMonService.exe', 'PresentMonAPI2.dll') -and
            $version -notlike "$ExpectedVersion.*") {
            throw "unexpected runtime file version for $($file.Name): $version"
        }
    }
    $uciPayload = @(Get-ChildItem -LiteralPath $installedRoot -Recurse -File |
        Where-Object { $_.Name -match '(?i)(uci|unified-collector-interface)' })
    if ($uciPayload.Count -ne 0) { throw "UCI runtime files must not be installed: $($uciPayload.FullName -join ', ')" }
    Write-Host '  UCI runtime payload: absent'
    $smokeArgs = @()
    if ($ExpectedVersion -ne $ExpectedCurrentVersion) {
        $smokeArgs += '--compatible-build'
    }
    $smokeOutput = & $smokeTest @smokeArgs
    $smokeExitCode = $LASTEXITCODE
    $smokeOutput | ForEach-Object { Write-Host "  smoke: $_" }
    if ($smokeExitCode -ne 0) { throw "API 3.4 loader smoke test failed with exit code $smokeExitCode." }
    $servicePath = Join-Path $installedRoot 'PresentMonService.exe'
    $serviceVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($servicePath).FileVersion
    $middlewareVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($mw).FileVersion
    $apiBuild = ($smokeOutput | Where-Object { $_ -match '^pmGetApiVersion ' }) -join ''
    Write-Host "  runtime OK: service=$($svc.Status) pid=$($serviceProcess.ProcessId) serviceVersion=$serviceVersion middlewareVersion=$middlewareVersion api=$apiBuild"
    return [pscustomobject]@{
        ProcessId = $serviceProcess.ProcessId
        ServiceVersion = $serviceVersion
        MiddlewareVersion = $middlewareVersion
        ApiBuild = $apiBuild
    }
}

Write-Host '--- 1) Install/verify the committed previous package and record its live baseline ---'
$previousInstall = Invoke-Msi $previous
Assert-MsiCompletedWithoutReboot $previousInstall 'Previous wrapper install'
Assert-SingleWrapperProduct $ExpectedPreviousVersion
$baseline = Assert-RuntimeHealthy $ExpectedPreviousVersion

Write-Host "--- 2) PresentMon $ExpectedPreviousVersion -> $ExpectedCurrentVersion while the old service is running ---"
$currentUpgrade = Invoke-Msi $current
Assert-MsiCompletedWithoutReboot $currentUpgrade 'Current major upgrade'
Assert-ActionOrder $currentUpgrade.LogPath
Assert-SingleWrapperProduct $ExpectedCurrentVersion
$upgraded = Assert-RuntimeHealthy
if ($upgraded.ProcessId -eq $baseline.ProcessId) {
    throw "Service PID did not change across the upgrade (pid=$($baseline.ProcessId)); the old running service may still be in use."
}
Write-Host "  service PID: $($baseline.ProcessId) -> $($upgraded.ProcessId)"

Write-Host "--- 3) PresentMon $ExpectedCurrentVersion -> $ExpectedCurrentVersion (maintenance/reinstall, no duplicates) ---"
$currentRepair = Invoke-Msi $current
Assert-MsiCompletedWithoutReboot $currentRepair 'Current maintenance/reinstall'
Assert-SingleWrapperProduct $ExpectedCurrentVersion
Assert-RuntimeHealthy

Write-Host "--- 4) Uninstall and reinstall $ExpectedCurrentVersion ---"
$product = @(Get-WrapperProducts)
$uninstallLog = [System.IO.Path]::GetTempFileName()
$uninstall = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
    '/x', $product[0].PSChildName, '/qn', '/norestart', '/l*v', ('"' + $uninstallLog + '"'))
Write-Host "  msiexec /x $($product[0].PSChildName) -> exit $($uninstall.ExitCode) (log: $uninstallLog)"
Assert-MsiCompletedWithoutReboot ([pscustomobject]@{ExitCode=$uninstall.ExitCode; LogPath=$uninstallLog}) 'Current wrapper uninstall'
if (@(Get-WrapperProducts).Count -ne 0) { throw 'Wrapper product remains registered after uninstall.' }
$reinstall = Invoke-Msi $current
Assert-MsiCompletedWithoutReboot $reinstall 'Current wrapper reinstall'
Assert-SingleWrapperProduct $ExpectedCurrentVersion
Assert-RuntimeHealthy

if ($newer) {
    Write-Host '--- 3) newer -> current (downgrade between MajorUpgrade wrappers must be rejected) ---'
    $newerMsiVersion = Get-MsiProductVersion $newer
    if ([version]$newerMsiVersion -le [version]$ExpectedCurrentVersion) {
        throw "NewerCleanup3Msi must be newer than $ExpectedCurrentVersion, got $newerMsiVersion"
    }
    $newerInstall = Invoke-Msi $newer
    Assert-MsiCompletedWithoutReboot $newerInstall 'Newer compatible wrapper install'
    Assert-SingleWrapperProduct $newerMsiVersion
    Assert-RuntimeHealthy $newerMsiVersion
    $downgrade = Invoke-Msi $current
    if ($downgrade.ExitCode -notin 1603, 1638) {
        throw "Cleanup-3+ downgrade must be rejected with MSI exit 1603 or 1638, got $($downgrade.ExitCode)"
    }
    $downgradeMessage = 'A newer ClawHUD PresentMon Shared Runtime is already installed.'
    if (-not (Select-String -LiteralPath $downgrade.LogPath -SimpleMatch $downgradeMessage -Quiet)) {
        throw "MSI log does not show the expected downgrade protection condition: $($downgrade.LogPath)"
    }
    Assert-SingleWrapperProduct $newerMsiVersion
    Assert-RuntimeHealthy $newerMsiVersion
}
else {
    Write-Host '--- 3) skipped: pass -NewerCleanup3Msi to exercise downgrade rejection ---'
    Write-Host '        (the legacy 1.0.0.0 wrapper has no Upgrade table and cannot reject a newer product)'
}

Write-Host ''
Write-Host 'PASS: wrapper upgrade, maintenance, uninstall/reinstall, and live API readiness matrix.'
