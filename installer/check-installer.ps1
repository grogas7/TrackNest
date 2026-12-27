# Installs TrackNest with the installer in dist, checks the result, starts it, and removes it
# again. The release workflow does this before it publishes anything.
#
# Installing for everyone needs an administrator's PowerShell. With -CurrentUser it does not.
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
    $programs = [Environment]::GetFolderPath('Programs')
    $desktop = [Environment]::GetFolderPath('Desktop')
    $scope = '/CURRENTUSER'
}
else
{
    $app = "$env:ProgramFiles\TrackNest"
    $registry = 'HKLM:\Software'
    $programs = [Environment]::GetFolderPath('CommonPrograms')
    $desktop = [Environment]::GetFolderPath('CommonDesktopDirectory')
    $scope = '/ALLUSERS'
}

function Get-Entry
{
    Get-ItemProperty "$registry\Microsoft\Windows\CurrentVersion\Uninstall\*" -ErrorAction SilentlyContinue |
        Where-Object { $_.PSObject.Properties['DisplayName'] -and $_.DisplayName -eq 'TrackNest' }
}

# Whoever has the app installed would lose it at the end.
if ((Test-Path $app) -or (Get-Entry)) { throw 'TrackNest is installed already. Uninstall it first.' }

$log = Join-Path ([IO.Path]::GetTempPath()) 'TrackNest-Setup.log'
$classes = "$registry\Classes"
$settings = "$env:APPDATA\TrackNest"

"Installing $($setup[0].Name)"
$process = Start-Process $setup[0].FullName "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART $scope /TASKS=`"desktopicon,projectfiles`" /LOG=`"$log`"" -Wait -PassThru

try
{
    Confirm-That ($process.ExitCode -eq 0) "setup finished with $($process.ExitCode)"

    foreach ($file in 'TrackNest.exe', 'LICENSE.txt', 'THIRD-PARTY-NOTICES.txt', 'unins000.exe')
    {
        Confirm-That (Test-Path "$app\$file") $file
    }

    Confirm-That ((Get-Item "$app\TrackNest.exe").VersionInfo.ProductVersion -eq $version) "the app is version $version"

    $shell = New-Object -ComObject WScript.Shell

    foreach ($folder in $programs, $desktop)
    {
        Confirm-That ($shell.CreateShortcut("$folder\TrackNest.lnk").TargetPath -eq "$app\TrackNest.exe") "shortcut in $folder"
    }

    $entry = Get-Entry
    Confirm-That ($entry.DisplayVersion -eq $version -and $entry.Publisher -eq 'TrackNest') 'entry in the list of installed apps'
    Confirm-That ((Get-Item "$classes\TrackNest.Project\shell\open\command").GetValue('') -eq "`"$app\TrackNest.exe`" `"%1`"") 'opens projects'
    Confirm-That ((Get-Item "$classes\.tracktionedit\OpenWithProgids").GetValueNames() -contains 'TrackNest.Project') 'is offered for .tracktionedit'

    $running = Start-Process "$app\TrackNest.exe" -PassThru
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

'Uninstalling'
Start-Process "$app\unins000.exe" '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART' -Wait

# The uninstaller deletes itself last, from a copy that outlives it.
for ($i = 0; $i -lt 60 -and (Test-Path $app); ++$i) { Start-Sleep -Milliseconds 500 }

Confirm-That (-not (Test-Path $app)) 'the app is gone'
Confirm-That (-not (Test-Path "$programs\TrackNest.lnk") -and -not (Test-Path "$desktop\TrackNest.lnk")) 'so are its shortcuts'
Confirm-That (-not (Get-Entry) -and -not (Test-Path "$classes\TrackNest.Project")) 'and its registry entries'
Confirm-That (Test-Path $settings) 'the settings are still there'
