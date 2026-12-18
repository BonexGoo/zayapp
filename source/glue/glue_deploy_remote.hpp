#pragma once

// Windows PowerShell 5.1+. Run in a fresh, private job folder containing
// request.json and site/ (a public AppSite snapshot, never the project tree).
// Only a saved site's alias crosses this boundary. WinSCP handles all secrets,
// cached server keys and certificates using the signed-in Windows account.
namespace SiteDeploy {
static const char remoteScript[] = R"gzps(
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2
$jobDir = (Get-Location).ProviderPath
$q = [char]34
[IO.File]::WriteAllText([IO.Path]::Combine($jobDir,'started.txt'),'1')
$batchPath = [IO.Path]::Combine($jobDir, 'transfer.txt')
$clock = [Diagnostics.Stopwatch]::StartNew()

function Invoke-Transfer([string[]]$commands) {
    $utf8Bom = [Text.UTF8Encoding]::new($true)
    [IO.File]::WriteAllLines($batchPath, $commands, $utf8Bom)
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $client
    $info.WorkingDirectory = $jobDir
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.Arguments = '/nointeractiveinput /script=transfer.txt /rawconfig Logging\Logging=0 Logging\LogActions=0'
    $process = [Diagnostics.Process]::Start($info)
    try {
        # Drain both streams asynchronously. Do not retain or print the output.
        $stdout = $process.StandardOutput.BaseStream.CopyToAsync([IO.Stream]::Null)
        $stderr = $process.StandardError.BaseStream.CopyToAsync([IO.Stream]::Null)
        $remaining = 300000 - $clock.ElapsedMilliseconds
        if ($remaining -le 0 -or !$process.WaitForExit([int]$remaining)) {
            # The console launcher also owns a WinSCP.exe child.
            $killer = [Diagnostics.ProcessStartInfo]::new()
            $killer.FileName = [IO.Path]::Combine([Environment]::SystemDirectory, 'taskkill.exe')
            $killer.Arguments = '/T /F /PID ' + $process.Id
            $killer.UseShellExecute = $false
            $killer.CreateNoWindow = $true
            if (!$process.HasExited) {
                $stop = [Diagnostics.Process]::Start($killer)
                try { [void]$stop.WaitForExit(5000) } finally { $stop.Dispose() }
            }
            return 'timeout'
        }
        if ($process.ExitCode -eq 0) { return 'ok' }
        return 'transfer'
    } finally {
        $process.Dispose()
    }
}

function Publish-Site {
    $request = [IO.File]::ReadAllText([IO.Path]::Combine($jobDir, 'request.json')) | ConvertFrom-Json
    $protocol = [string]$request.protocol
    $aliasName = [string]$request.session
    $parent = [string]$request.parent
    $id = [string]$request.id
    if ($protocol -cnotin @('ftp','sftp') -or
        $aliasName -cnotmatch '\A[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}\z' -or
        $id -cnotmatch '\A[A-Za-z][A-Za-z0-9_]{0,47}\z' -or
        !$parent.StartsWith('/') -or $parent.Contains('//') -or $parent.Length -gt 2048) { return 'invalid' }
    $target = $parent.TrimEnd('/') + '/' + $id
    $mkdir = @()
    $dir = ''
    foreach ($part in $target.Substring(1).Split('/')) {
        if ($part -notmatch '\A[\p{L}\p{M}\p{N}_. -]{1,255}\z' -or
            $part.Trim() -cne $part -or $part.EndsWith('.') -or $part -eq '.genzay') { return 'invalid' }
        $dir += '/' + $part
        $mkdir += 'mkdir ' + $q + $dir + $q
    }

    # Exclude reparse points before recursive transfers. Explicitly list the
    # package root, so no sibling worker/config files can ever be uploaded.
    $stage = [IO.Path]::Combine($jobDir, 'site')
    if ($stage -match '[%\x22\x00-\x1f]' -or
        ![IO.File]::Exists([IO.Path]::Combine($stage, 'zayapp_index.json')) -or
        ![IO.File]::Exists([IO.Path]::Combine($stage, 'widget', ($id + '.zay')))) { return 'invalid' }
    $pending = [Collections.Generic.Stack[IO.DirectoryInfo]]::new()
    $pending.Push([IO.DirectoryInfo]::new($stage))
    $entries = @()
    while ($pending.Count -ne 0) {
        $current = $pending.Pop()
        if ($current.Attributes -band [IO.FileAttributes]::ReparsePoint) { return 'invalid' }
        foreach ($item in $current.GetFileSystemInfos()) {
            if ($item.Name -eq '.genzay') { continue }
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { return 'invalid' }
            if ($item -is [IO.DirectoryInfo]) { $pending.Push($item) }
            if ($current.FullName -eq $stage -and $item.Name -ne 'zayapp_index.json') {
                if ($item.Name -match '[%\x22\x00-\x1f]') { return 'invalid' }
                $entries += $q.ToString() + '.\' + $item.Name + $q
            }
        }
    }
    if (!$entries.Count) { return 'invalid' }

    $client = $null
    foreach ($base in @(${env:ProgramFiles(x86)}, $env:ProgramFiles, ($env:LOCALAPPDATA + '\Programs'))) {
        if (!$base) { continue }
        $candidate = [IO.Path]::Combine($base, 'WinSCP', 'WinSCP.com')
        if ([IO.File]::Exists($candidate)) { $client = $candidate; break }
    }
    if (!$client) { return 'missing' }

    # Only installed, registry-backed sites. Never let a misspelled site
    # silently become a DNS hostname or load a different portable INI site.
    $path = 'Software\Martin Prikryl\WinSCP 2'
    $reg = [Microsoft.Win32.Registry]::CurrentUser
    $key = $reg.OpenSubKey($path + '\Sessions\' + $aliasName)
    if (!$key) { return 'profile' }
    try {
        if (!$key.GetValue('HostName', '') -or $key.GetValue('Workspace', 0) -or
            $key.GetValue('SshHostKey', '') -match '(?i)\*|acceptnew') { return 'profile' }
        # WinSCP omits FSProtocol for its factory default (1 = SFTP/SCP).
        $mode = [int]$key.GetValue('FSProtocol', 1)
    } finally { $key.Dispose() }
    if ([IO.File]::Exists([IO.Path]::ChangeExtension($client, 'ini')) -or
        [IO.File]::Exists([IO.Path]::Combine($env:APPDATA, 'WinSCP.ini'))) { return 'profile' }
    foreach ($suffix in @('', '\Configuration', '\Configuration\Interface')) {
        $cfg = $reg.OpenSubKey($path + $suffix)
        if ($cfg) {
            try { if ($cfg.GetValue('CustomIniFile', '')) { return 'profile' } }
            finally { $cfg.Dispose() }
        }
    }
    if ($protocol -ceq 'ftp' -and $mode -eq 5) { $wire = 5 }
    elseif ($protocol -ceq 'sftp' -and $mode -in @(1,2)) { $wire = 2 }
    else { return 'protocol' }

    # FSProtocol=2 disables SCP fallback. No implicit host-key acceptance.
    $start = @(
        'option batch abort'
        'option confirm off'
        'option failonnomatch on'
        'option reconnecttime 15'
        ('open ' + $q + $aliasName + $q + ' -timeout=30 -rawsettings FSProtocol=' + $wire)
    )
    # Existing directories make mkdir return an error. Keep those attempts
    # separate so cd and EVERY put below must succeed for a successful job.
    $prep = Invoke-Transfer ($start + @('option batch continue') + $mkdir + @('exit'))
    if ($prep -eq 'timeout') { return $prep }
    $put = 'put -transfer=binary -nopreservetime -nopermissions -resumesupport=off '
    # A rollback to R1 must overwrite newer R2 files. Disable GUI rules
    # that can skip hidden files or silently change case or filename bytes.
    $exact = ' -rawtransfersettings NewerOnly=off FileNameCase=0 ReplaceInvalidChars=0 ExcludeHiddenFiles=off ExcludeEmptyDirectories=off'
    $upload = @(
        ('lcd ' + $q + $stage + $q)
        ('cd ' + $q + $target + $q)
        ($put + '-filemask=' + $q + '|.genzay/;.genzay' + $q + ' ' + ($entries -join ' ') + ' ./' + $exact)
        ($put + 'zayapp_index.json ./' + $exact)
        'exit'
    )
    return (Invoke-Transfer ($start + $upload))
}

try { $status = Publish-Site }
catch { $status = 'transfer' }
finally { try { [IO.File]::Delete($batchPath) } catch {} }
$marker = [IO.Path]::Combine($jobDir, 'result.tmp')
[IO.File]::WriteAllText($marker, $status, [Text.Encoding]::ASCII)
[IO.File]::Move($marker, [IO.Path]::Combine($jobDir, 'result.txt'))
)gzps";
} // namespace SiteDeploy
