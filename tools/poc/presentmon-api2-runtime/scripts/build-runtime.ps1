[CmdletBinding()]
param(
    [string]$BuildRoot = 'D:\temp\ClawHUD-presentmon-api2-runtime-build-2.6.1',
    [string]$UpstreamRoot = 'D:\temp\PresentMon-v2.6.1-clawhud-poc',
    [string]$Configuration = 'Release',
    [string]$WixBin = ''
)

$ErrorActionPreference = 'Stop'
$scriptRoot = Split-Path -Parent $PSScriptRoot
$repoRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $scriptRoot))

# Single source of truth: the wrapper MSI ProductVersion tracks the bundled
# PresentMon runtime revision pinned in CMakeLists.txt (PRESENTMON_VERSION).
$cmakeLists = Join-Path $repoRoot 'CMakeLists.txt'
$presentMonVersion = (Select-String -Path $cmakeLists -Pattern 'set\(PRESENTMON_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"\)').Matches[0].Groups[1].Value
if (-not $presentMonVersion) { throw "PRESENTMON_VERSION was not found in $cmakeLists." }
Write-Output "PresentMonRuntimeVersion=$presentMonVersion"

$prepare = Join-Path $PSScriptRoot 'prepare-upstream.ps1'
$upstream = & $prepare -UpstreamRoot $UpstreamRoot
if ($upstream.Tag -ne "v$presentMonVersion") {
    throw "Pinned upstream tag is $($upstream.Tag), but CMake pins v$presentMonVersion."
}
New-Item -ItemType Directory -Path $BuildRoot -Force | Out-Null
$stagedUpstream = Join-Path $BuildRoot 'upstream-staging'
$patchPath = Join-Path $scriptRoot 'patches\presentmon-v2.6.1-service-lifecycle.patch'
$reuseStage = $false
if (Test-Path -LiteralPath $stagedUpstream) {
    $resolvedStage = (Resolve-Path -LiteralPath $stagedUpstream).Path
    $resolvedBuild = [System.IO.Path]::GetFullPath($BuildRoot).TrimEnd('\')
    if (-not $resolvedStage.StartsWith($resolvedBuild + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to remove staging checkout outside BuildRoot: $resolvedStage"
    }
    $stageHead = (git -C $resolvedStage rev-parse HEAD 2>$null | Out-String).Trim()
    $stageChanges = @(git -C $resolvedStage status --porcelain=v1 --untracked-files=all 2>$null)
    git -C $resolvedStage apply --reverse --check $patchPath 2>$null
    $patchAlreadyApplied = $LASTEXITCODE -eq 0
    if ($stageHead -eq $upstream.Commit -and $patchAlreadyApplied -and
        $stageChanges.Count -eq 1 -and
        $stageChanges[0].Trim() -eq 'M IntelPresentMon/PMInstallerLib/Library.wxs') {
        $reuseStage = $true
    }
    else {
        git -C $upstream.Path worktree prune --expire now
        $registeredWorktrees = @(git -C $upstream.Path worktree list --porcelain | Where-Object { $_.StartsWith('worktree ') })
        $stageRegistered = @($registeredWorktrees | Where-Object {
            [System.IO.Path]::GetFullPath($_.Substring(8)).Equals(
                [System.IO.Path]::GetFullPath($resolvedStage), [StringComparison]::OrdinalIgnoreCase)
        }).Count -gt 0
        if ($stageRegistered) {
            git -C $upstream.Path worktree remove --force $resolvedStage
            if ($LASTEXITCODE -ne 0) { throw "Failed to remove previous staging worktree $resolvedStage." }
        }
        if (Test-Path -LiteralPath $resolvedStage) {
            Get-ChildItem -LiteralPath $resolvedStage -Force -Recurse |
                Where-Object { $_.Attributes -band [IO.FileAttributes]::ReparsePoint } |
                ForEach-Object {
                    if ($_.PSIsContainer) { [System.IO.Directory]::Delete($_.FullName, $false) }
                    else { [System.IO.File]::Delete($_.FullName) }
                }
            Remove-Item -LiteralPath $resolvedStage -Recurse -Force
        }
    }
}
if (-not $reuseStage) {
    git -C $upstream.Path worktree add --detach $stagedUpstream $upstream.Commit
    if ($LASTEXITCODE -ne 0) { throw "Failed to create a clean build staging worktree at $stagedUpstream." }
    $sharedVcpkg = Join-Path $upstream.Path 'build\vcpkg'
    $sharedInstalled = Join-Path $upstream.Path 'vcpkg_installed'
    if (-not (Test-Path -LiteralPath (Join-Path $sharedVcpkg 'vcpkg.exe')) -or
        -not (Test-Path -LiteralPath (Join-Path $sharedInstalled 'x64-windows-static\include'))) {
        throw 'Pinned vcpkg tools/dependencies are missing from the validated source checkout.'
    }
    New-Item -ItemType Directory -Path (Join-Path $stagedUpstream 'build') -Force | Out-Null
    New-Item -ItemType Junction -Path (Join-Path $stagedUpstream 'build\vcpkg') -Target $sharedVcpkg | Out-Null
    New-Item -ItemType Junction -Path (Join-Path $stagedUpstream 'vcpkg_installed') -Target $sharedInstalled | Out-Null
    git -C $stagedUpstream apply --check $patchPath
    if ($LASTEXITCODE -ne 0) { throw 'The reviewed service lifecycle patch does not apply cleanly to the pinned upstream source.' }
    git -C $stagedUpstream apply $patchPath
    if ($LASTEXITCODE -ne 0) { throw 'Failed to apply the reviewed service lifecycle patch to the staging checkout.' }
}
if (Select-String -LiteralPath (Join-Path $stagedUpstream 'IntelPresentMon\PMInstallerLib\Library.wxs') `
        -Pattern 'TryStartSharedService|WixQuietExec' -Quiet) {
    throw 'The staged upstream service module still contains the ignored-failure start custom action.'
}
if ($env:PMON_UCI_SDK_DIR) {
    throw 'PMON_UCI_SDK_DIR must be unset for the ClawHUD runtime build.'
}
# The pinned upstream source contains UTF-8 text.  PresentMon's PresentData
# project treats C4819 as an error, so suppress only that source-encoding
# warning through the compiler environment without modifying the upstream
# checkout.
if ($env:CL -notmatch '(^|\s)/wd4819(\s|$)') {
    $env:CL = ('/wd4819 ' + $env:CL).Trim()
}
$msbuild = & 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe' -version '[17.0,18.0)' -latest -products '*' -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe | Select-Object -Last 1
if (-not $msbuild) { throw 'MSBuild was not found through vswhere.' }

$wixCandidates = @(
    $WixBin,
    'C:\Program Files (x86)\WiX Toolset v3.11\bin',
    'C:\Program Files (x86)\WiX Toolset v3.14\bin',
    'D:\Program Files (x86)\WiX Toolset v3.11\bin'
)
$wixBin = $wixCandidates | Where-Object { $_ -and (Test-Path (Join-Path $_ 'candle.exe')) } | Select-Object -First 1
if (-not $wixBin) { throw 'WiX 3.x candle.exe was not found. Install WiX Toolset 3.11+ before building this POC.' }
$programFilesX86 = [Environment]::GetEnvironmentVariable('ProgramFiles(x86)')
$wixTargets = @(
    (Join-Path $wixBin 'Wix.targets'),
    (Join-Path $programFilesX86 'MSBuild\Microsoft\WiX\v3.x\Wix.targets')
) | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
if (-not $wixTargets) { throw 'WiX v3 MSBuild targets were not found beside candle.exe or under the shared MSBuild extensions directory.' }
$vcpkgRoot = Join-Path $stagedUpstream 'build\vcpkg'
if (-not (Test-Path -LiteralPath (Join-Path $vcpkgRoot 'vcpkg.exe'))) { throw "Pinned vcpkg tool was not found at $vcpkgRoot. Install the upstream manifest dependencies at the pinned baseline first." }
$vcpkgInstalledDir = Join-Path $stagedUpstream 'vcpkg_installed'
if (-not (Test-Path -LiteralPath (Join-Path $vcpkgInstalledDir 'x64-windows-static\include'))) { throw "Pinned vcpkg dependencies were not found at $vcpkgInstalledDir." }
$pocVcpkgProps = Join-Path $scriptRoot 'scripts\PresentMonVcpkg.props'
if (-not (Test-Path -LiteralPath $pocVcpkgProps)) { throw "POC vcpkg MSBuild compatibility props were not found at $pocVcpkgProps." }

$solutionDir = "$stagedUpstream\"
# The v2.6.1 manifest dependencies are installed before this script with the
# same VS 2022 toolset. Do not trigger a nested manifest install per project.
$common = @(
    '/m'
    ('/p:Configuration=' + $Configuration)
    '/p:Platform=x64'
    ('/p:PresentMonProductVersion=' + $presentMonVersion)
    ('/p:WixToolPath=' + $wixBin)
    ('/p:WixExtDir=' + $wixBin)
    ('/p:WixInstallPath=' + (Split-Path -Parent $wixBin))
    ('/p:WixTasksPath=' + (Join-Path $wixBin 'WixTasks.dll'))
    ('/p:WixTargetsPath=' + $wixTargets)
    ('/p:VcpkgRoot=' + "$vcpkgRoot\")
    ('/p:VcpkgInstalledDir=' + "$vcpkgInstalledDir\")
    '/p:VcpkgTriplet=x64-windows-static'
    '/p:VcpkgEnableManifest=false'
    '/p:VcpkgManifestInstall=false'
    '/p:DisableSpecificWarnings=4819'
    '/p:TreatWarningAsError=false'
    ('/p:CustomVcpkgProps=' + $pocVcpkgProps)
    ('/p:ForceImportAfterCppProps=' + $pocVcpkgProps)
    ('/p:SolutionDir=' + $solutionDir)
)

function Invoke-MSBuild([string]$project, [string[]]$extra = @()) {
    & $msbuild $project @common @extra
    if ($LASTEXITCODE -ne 0) { throw "MSBuild failed for $project with exit code $LASTEXITCODE." }
}

# These projects are the minimum upstream graph needed by the shared module.
Invoke-MSBuild (Join-Path $stagedUpstream 'IntelPresentMon\ServiceMergeModule\ServiceMergeModule.wixproj')
Invoke-MSBuild (Join-Path $stagedUpstream 'IntelPresentMon\PresentMonAPI2Loader\PresentMonAPI2Loader.vcxproj')

$uciFragment = Join-Path $stagedUpstream 'IntelPresentMon\PMInstallerLib\Generated\UciDist.wxs'
if (-not (Test-Path -LiteralPath $uciFragment)) { throw "The generated UCI fragment was not found: $uciFragment" }
if (Select-String -LiteralPath $uciFragment -Pattern '<File(?:\s|>)' -Quiet) {
    throw 'The generated UCI fragment contains payload files; the ClawHUD build must not bundle UCI.'
}

$module = Get-ChildItem -LiteralPath $stagedUpstream -Filter 'PresentMonSharedService.msm' -Recurse | Sort-Object LastWriteTime -Descending | Select-Object -First 1
$loader = Get-ChildItem -LiteralPath $stagedUpstream -Filter 'PresentMonAPI2Loader.dll' -Recurse | Where-Object { $_.FullName -match "\\$Configuration\\" } | Select-Object -First 1
if (-not $module) { throw 'PresentMonSharedService.msm was not produced.' }
if (-not $loader) { throw 'PresentMonAPI2Loader.dll was not produced.' }

$wrapper = Join-Path $scriptRoot 'installer\ClawHUD.PresentMonRuntime.wixproj'
Invoke-MSBuild $wrapper @(
    '/p:Platform=x86'
    ('/p:PresentMonSharedServiceModule=' + $module.FullName)
    ('/p:PresentMonRuntimeVersion=' + $presentMonVersion)
    ('/p:OutputPath=' + "$BuildRoot/")
)

$msiPath = Join-Path $BuildRoot 'ClawHUD.PresentMonRuntime.msi'
$installer = New-Object -ComObject WindowsInstaller.Installer
$database = $installer.OpenDatabase($msiPath, 0)
$serviceView = $database.OpenView('SELECT `Name`, `Event`, `Wait` FROM `ServiceControl`')
$serviceView.Execute()
$serviceRows = @()
while ($record = $serviceView.Fetch()) {
    if ($record.StringData(1) -eq 'PresentMonSharedService') { $serviceRows += $record }
}
if ($serviceRows.Count -ne 1 -or $serviceRows[0].IntegerData(2) -ne 163 -or $serviceRows[0].IntegerData(3) -ne 1) {
    throw 'Final MSI ServiceControl table must contain one PresentMon service row with install Start, install+uninstall Stop, uninstall Remove, and Wait=yes.'
}
$sequenceView = $database.OpenView('SELECT `Action`, `Sequence` FROM `InstallExecuteSequence`')
$sequenceView.Execute()
$sequence = @{}
$requiredActions = @('StopServices', 'InstallFiles', 'InstallServices', 'StartServices', 'RemoveExistingProducts')
while ($record = $sequenceView.Fetch()) {
    if ($record.StringData(1) -in $requiredActions) {
        $sequence[$record.StringData(1)] = $record.IntegerData(2)
    }
}
if (@($requiredActions | Where-Object { -not $sequence.ContainsKey($_) }).Count -ne 0 -or
    -not ($sequence.StopServices -lt $sequence.InstallFiles -and
        $sequence.InstallFiles -lt $sequence.InstallServices -and
        $sequence.InstallServices -lt $sequence.StartServices -and
        $sequence.StartServices -lt $sequence.RemoveExistingProducts)) {
    throw "Final MSI action order is invalid: $($sequence | Out-String)"
}
$customActionView = $database.OpenView('SELECT `Action` FROM `CustomAction`')
$customActionView.Execute()
while ($record = $customActionView.Fetch()) {
    if ($record.StringData(1) -eq 'TryStartSharedService') {
        throw 'Final MSI retained the conflicting ignored-failure service start custom action.'
    }
}
Write-Output "MsiServiceControl=PresentMonSharedService Event=163 Wait=1"
Write-Output "MsiActionSequence=$($requiredActions -join ' < ')"

$smokeDir = Join-Path $BuildRoot 'smoke-test'
New-Item -ItemType Directory -Path $smokeDir -Force | Out-Null
$committedLoader = Join-Path $repoRoot 'third_party\presentmon\2.6.1\PresentMonAPI2Loader.dll'
if (-not (Test-Path -LiteralPath $committedLoader -PathType Leaf)) {
    throw "Committed app-local loader was not found: $committedLoader"
}
Copy-Item -LiteralPath $committedLoader -Destination (Join-Path $smokeDir 'PresentMonAPI2Loader.dll') -Force
$smokeLoaderHash = (Get-FileHash -LiteralPath (Join-Path $smokeDir 'PresentMonAPI2Loader.dll') -Algorithm SHA256).Hash
Write-Output "SmokeLoader=$committedLoader"
Write-Output "SmokeLoaderSha256=$smokeLoaderHash"
Copy-Item -LiteralPath (Join-Path $scriptRoot 'smoke-test\PresentMonApi2SmokeTest.cpp') -Destination $smokeDir -Force
Copy-Item -LiteralPath (Join-Path $scriptRoot 'smoke-test\PresentMonApi2SmokeTest.vcxproj') -Destination $smokeDir -Force
Invoke-MSBuild (Join-Path $smokeDir 'PresentMonApi2SmokeTest.vcxproj') @('/p:OutDir=' + "$smokeDir\")

$diagnosticDir = Join-Path $BuildRoot 'diagnostic'
New-Item -ItemType Directory -Path $diagnosticDir -Force | Out-Null
Copy-Item -LiteralPath $loader.FullName -Destination (Join-Path $diagnosticDir 'PresentMonAPI2Loader.dll') -Force
Copy-Item -LiteralPath (Join-Path $scriptRoot 'diagnostic\PresentMonApi2DesktopDiagnostic.cpp') -Destination $diagnosticDir -Force
Copy-Item -LiteralPath (Join-Path $scriptRoot 'diagnostic\PresentMonApi2DesktopDiagnostic.vcxproj') -Destination $diagnosticDir -Force
Invoke-MSBuild (Join-Path $diagnosticDir 'PresentMonApi2DesktopDiagnostic.vcxproj') @(
    ('/p:PresentMonRoot=' + $stagedUpstream)
    ('/p:OutDir=' + "$diagnosticDir\")
    '/p:VcpkgEnabled=false'
)

Write-Output "BuildRoot=$BuildRoot"
Write-Output "UpstreamCommit=$($upstream.Commit)"
Write-Output "UpstreamTag=$($upstream.Tag)"
Write-Output "UpstreamPackagingPatch=$patchPath"
Write-Output "MergeModule=$($module.FullName)"
Write-Output "Loader=$($loader.FullName)"
Write-Output "RuntimeMsi=$(Join-Path $BuildRoot 'ClawHUD.PresentMonRuntime.msi')"
Write-Output "Diagnostic=$(Join-Path $diagnosticDir 'PresentMonApi2DesktopDiagnostic.exe')"
