# Installs TrackNest with the installer in dist, checks the result, starts it, and removes it
# again, also when a check fails. The release workflow does this before it publishes anything.
#
# Installing for everyone needs an administrator's PowerShell. With -CurrentUser it does not, and
# TrackNest may be installed for everyone already: that installation is left alone.
param ([switch] $CurrentUser)

$ErrorActionPreference = 'Stop'

function Confirm-That ([bool] $isTrue, [string] $what)
{
    if (-not $isTrue) { throw "Failed: $what" }
    "  ok  $what"
}

$setup = @(Get-ChildItem "$PSScriptRoot\..\dist\TrackNest-Setup-*.exe")
if ($setup.Count -ne 1) { throw "There should be one installer in dist, but there are $($setup.Count)." }
$version = $setup[0].BaseName -replace '^TrackNest-Setup-', ''

if ($CurrentUser)
{
    $app = "$env:LOCALAPPDATA\Programs\TrackNest"
    $registry = 'HKCU:\Software'
    $otherRegistry = 'HKLM:\Software'
    $programs = [Environment]::GetFolderPath('Programs')
    $desktop = [Environment]::GetFolderPath('Desktop')
    $scope = '/CURRENTUSER'
}
else
{
    $app = "$env:ProgramFiles\TrackNest"
    $registry = 'HKLM:\Software'
    $otherRegistry = 'HKCU:\Software'
    $programs = [Environment]::GetFolderPath('CommonPrograms')
    $desktop = [Environment]::GetFolderPath('CommonDesktopDirectory')
    $scope = '/ALLUSERS'
}

# Found by the AppId in tracknest.iss, not by its name: if TrackNest is installed for everyone and
# for the user, setup calls the second one "TrackNest (Current user)".
function Get-Entry ([string] $root)
{
    $key = "$root\Microsoft\Windows\CurrentVersion\Uninstall\{79EB7626-0BEA-4B58-BBE2-376985EB6944}_is1"
    if (Test-Path -LiteralPath $key) { Get-ItemProperty -LiteralPath $key }
}

# The other installation, if there is one: its version, and what its .exe is.
function Get-Other
{
    $entry = Get-Entry $otherRegistry
    if ($entry) { "$($entry.DisplayVersion) $((Get-FileHash "$($entry.InstallLocation)TrackNest.exe" -ErrorAction SilentlyContinue).Hash)" }
}

# Everything that the test would replace or could not work with is a reason not to start.
if ((Test-Path $app) -or (Get-Entry $registry)) { throw "TrackNest is installed in $app already. Uninstall it first." }
if (Get-Process TrackNest -ErrorAction SilentlyContinue) { throw 'TrackNest is running. Close it first.' }

$shortcuts = "$programs\TrackNest.lnk", "$desktop\TrackNest.lnk"

foreach ($shortcut in $shortcuts)
{
    if (Test-Path $shortcut) { throw "The test would replace $shortcut. Move it first." }
}

$temp = [IO.Path]::GetTempPath()
$log = Join-Path $temp 'TrackNest-Setup.log'
$classes = "$registry\Classes"
$settings = "$env:APPDATA\TrackNest"

# Where somebody uses TrackNest, the test must not open their project or change their settings.
$testData = Join-Path $temp "TrackNest-Check-$PID"
$start = @{ FilePath = "$app\TrackNest.exe"; PassThru = $true }
if (Test-Path $settings) { $start.ArgumentList = "`"--data-folder=$testData`"" }

$other = Get-Other
if ($other) { "TrackNest $(($other -split ' ')[0]) is installed as well, and stays as it is." }

$running = $null

try
{
    "Installing $($setup[0].Name)"
    $process = Start-Process $setup[0].FullName "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART $scope /TASKS=`"desktopicon,projectfiles`" /LOG=`"$log`"" -Wait -PassThru
    Confirm-That ($process.ExitCode -eq 0) "setup finished with $($process.ExitCode)"

    foreach ($file in 'TrackNest.exe', 'LICENSE.txt', 'THIRD-PARTY-NOTICES.txt', 'unins000.exe')
    {
        Confirm-That (Test-Path "$app\$file") $file
    }

    Confirm-That ((Get-Item "$app\TrackNest.exe").VersionInfo.ProductVersion -eq $version) "the app is version $version"

    $shell = New-Object -ComObject WScript.Shell

    foreach ($shortcut in $shortcuts)
    {
        Confirm-That ((Test-Path $shortcut) -and $shell.CreateShortcut($shortcut).TargetPath -eq "$app\TrackNest.exe") $shortcut
    }

    $entry = Get-Entry $registry
    Confirm-That ($entry.DisplayVersion -eq $version -and $entry.Publisher -eq 'TrackNest') "'$($entry.DisplayName)' in the list of installed apps"
    Confirm-That ((Get-Item "$classes\TrackNest.Project\shell\open\command").GetValue('') -eq "`"$app\TrackNest.exe`" `"%1`"") 'opens projects'
    Confirm-That ((Get-Item "$classes\.tracktionedit\OpenWithProgids").GetValueNames() -contains 'TrackNest.Project') 'is offered for .tracktionedit'

    $running = Start-Process @start
    $null = $running.Handle     # Without this, there is no exit code to read later.

    for ($i = 0; $i -lt 120 -and -not $running.HasExited -and $running.MainWindowHandle -eq 0; ++$i)
    {
        Start-Sleep -Milliseconds 500
        $running.Refresh()
    }

    Confirm-That (-not $running.HasExited -and $running.MainWindowHandle -ne 0) 'the installed app starts'
    Start-Sleep -Seconds 3
    [void] $running.CloseMainWindow()
    Confirm-That ($running.WaitForExit(30000) -and $running.ExitCode -eq 0) 'and closes again'
}
catch
{
    if (Test-Path $log) { Get-Content $log -Tail 40 }
    throw
}
finally
{
    # There was nothing in this folder before, so what is there now is the test's.
    'Uninstalling'

    if ($running -and -not $running.HasExited)
    {
        $running.Kill()
        [void] $running.WaitForExit(10000)
    }

    if (Test-Path "$app\unins000.exe") { Start-Process "$app\unins000.exe" '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait }

    # The uninstaller deletes itself last, from a copy that outlives it.
    for ($i = 0; $i -lt 60 -and (Test-Path $app); ++$i) { Start-Sleep -Milliseconds 500 }

    if (Test-Path $app) { Write-Warning "The test's copy is still in $app." }
    if (Test-Path $testData) { Remove-Item $testData -Recurse -Force -ErrorAction Continue }
}

Confirm-That (-not (Test-Path $app)) 'the app is gone'
Confirm-That (-not ($shortcuts | Where-Object { Test-Path $_ })) 'so are its shortcuts'
Confirm-That (-not (Get-Entry $registry) -and -not (Test-Path "$classes\TrackNest.Project")) 'and its registry entries'
Confirm-That (Test-Path $settings) 'the settings are still there'
if ($other) { Confirm-That ((Get-Other) -eq $other) 'and so is the other installation, unchanged' }
