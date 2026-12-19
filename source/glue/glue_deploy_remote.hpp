#pragma once

//bx261219 Windows PowerShell 5.1+. Run in a fresh, private job folder containing
// request.json and site/ (a public AppSite snapshot, never the project tree).
// Legacy profiles still use WinSCP's vault. For direct connections the secret
// remains DPAPI-protected on disk and is passed via a private named pipe.
// WinSCP 6.3.2+ supports the open command's -passwordsfromfiles option.
namespace SiteDeploy {
static const char remoteScript[] = R"gzps(
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2
$jobDir = (Get-Location).ProviderPath
$q = [char]34
[IO.File]::WriteAllText([IO.Path]::Combine($jobDir,'started.txt'),'1')
$batchPath = [IO.Path]::Combine($jobDir, 'transfer.txt')
$clock = [Diagnostics.Stopwatch]::StartNew()

function Stop-Transfer($process) {
    if (!$process -or $process.HasExited) { return }
    $killer = [Diagnostics.ProcessStartInfo]::new()
    $killer.FileName = [IO.Path]::Combine([Environment]::SystemDirectory, 'taskkill.exe')
    $killer.Arguments = '/T /F /PID ' + $process.Id
    $killer.UseShellExecute = $false
    $killer.CreateNoWindow = $true
    $stop = [Diagnostics.Process]::Start($killer)
    try { [void]$stop.WaitForExit(5000) } finally { $stop.Dispose() }
}

function Invoke-Transfer([string[]]$commands) {
    $info = [Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $client
    $info.WorkingDirectory = $jobDir
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.Arguments = '/nointeractiveinput /script=transfer.txt /rawconfig Logging\Logging=0 Logging\LogActions=0'
    $pipe = $null
    $process = $null
    try {
        if ($direct) {
            $info.Arguments = '/ini=nul ' + $info.Arguments
            # Only the child receives the unique pipe name. No password in
            # argv, environment, transfer.txt, stdout logs or temporary files.
            $pipeName = 'GenZay-' + [Guid]::NewGuid().ToString('N')
            $info.EnvironmentVariables['GZ_LOGIN_PIPE'] = '\\.\pipe\' + $pipeName
            $acl = [IO.Pipes.PipeSecurity]::new()
            $acl.SetAccessRuleProtection($true,$false)
            $net = [Security.Principal.SecurityIdentifier]::new('S-1-5-2')
            $me = [Security.Principal.WindowsIdentity]::GetCurrent().User
            $acl.AddAccessRule([IO.Pipes.PipeAccessRule]::new($net,'FullControl','Deny'))
            $acl.AddAccessRule([IO.Pipes.PipeAccessRule]::new($me,'FullControl','Allow'))
            $pipe = [IO.Pipes.NamedPipeServerStream]::new($pipeName,'Out',1,'Byte','Asynchronous',0,16384,$acl)
            $pendingPipe = $pipe.BeginWaitForConnection($null,$null)
            # Expand the two script placeholders independently, so a literal
            # percent or environment reference inside a username stays data.
            $info.EnvironmentVariables['GZ_URL_USER'] = $urlUser
        }
        [IO.File]::WriteAllLines($batchPath,$commands,[Text.UTF8Encoding]::new($true))
        $process = [Diagnostics.Process]::Start($info)
        $stdout = $process.StandardOutput.BaseStream.CopyToAsync([IO.Stream]::Null)
        $stderr = $process.StandardError.BaseStream.CopyToAsync([IO.Stream]::Null)
        if ($direct) {
            $until = [Math]::Min([long]300000,[long]($clock.ElapsedMilliseconds+30000))
            while (!$pendingPipe.AsyncWaitHandle.WaitOne(100)) {
                if ($process.HasExited) { return 'transfer' }
                if ($clock.ElapsedMilliseconds -ge $until) { Stop-Transfer $process; return 'timeout' }
            }
            $pipe.EndWaitForConnection($pendingPipe)
            $plain = $null
            try {
                $plain = [Security.Cryptography.ProtectedData]::Unprotect($encrypted,$entropy,'CurrentUser')
                if (!$plain.Length -or $plain.Length -gt 8192 -or $plain -contains 0 -or
                    $plain -contains 10 -or $plain -contains 13) { throw 'invalid secret' }
                $pipe.Write($plain,0,$plain.Length)
                $pipe.Flush()
            } catch {
                Stop-Transfer $process
                return 'secret'
            } finally {
                if ($null -ne $plain) { [Array]::Clear($plain,0,$plain.Length) }
                $pipe.Dispose()
                $pipe = $null
            }
        }
        $remaining = 300000 - $clock.ElapsedMilliseconds
        if ($remaining -le 0 -or !$process.WaitForExit([int]$remaining)) {
            Stop-Transfer $process
            return 'timeout'
        }
        if ($process.ExitCode -eq 0) { return 'ok' }
        return 'transfer'
    } catch {
        Stop-Transfer $process
        return 'transfer'
    } finally {
        if ($pipe) { $pipe.Dispose() }
        if ($process) { $process.Dispose() }
    }
}

function Publish-Site {
    $request = [IO.File]::ReadAllText([IO.Path]::Combine($jobDir, 'request.json')) | ConvertFrom-Json
    $protocol = [string]$request.protocol
    $aliasName = [string]$request.session
    $direct = ($aliasName.Length -eq 0)
    $parent = [string]$request.parent
    $id = [string]$request.id
    if ($protocol -cnotin @('ftp','sftp') -or
        (!$direct -and $aliasName -cnotmatch '\A[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}\z') -or
        $id -cnotmatch '\A[A-Za-z][A-Za-z0-9_]{0,47}\z' -or
        !$parent.StartsWith('/') -or $parent.Contains('//') -or $parent.Length -gt 2048) { return 'invalid' }
    $target = $parent.TrimEnd('/') + '/' + $id
    $mkdir = @()
    $dir = ''
    foreach ($part in $target.Substring(1).Split('/')) {
        # A Windows SFTP drive is an existing root. Never issue mkdir /C:.
        if ($protocol -ceq 'sftp' -and $dir.Length -eq 0 -and $part -cmatch '\A[A-Za-z]:\z') {
            $dir = '/' + $part
            continue
        }
        if ($part -notmatch '\A[\p{L}\p{M}\p{N}_. -]{1,255}\z' -or
            $part.Trim() -cne $part -or $part.EndsWith('.') -or $part -eq '.genzay') { return 'invalid' }
        $dir += '/' + $part
        $mkdir += 'mkdir ' + $q + $dir + $q
    }

    if ($protocol -ceq 'sftp') { $target += '/' }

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

    if ($direct) {
        $exe = [IO.Path]::ChangeExtension($client,'exe')
        if (![IO.File]::Exists($exe)) { return 'missing' }
        $ver = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe)
        if ($ver.FileMajorPart -lt 6 -or ($ver.FileMajorPart -eq 6 -and
            ($ver.FileMinorPart -lt 3 -or ($ver.FileMinorPart -eq 3 -and $ver.FileBuildPart -lt 2)))) {
            return 'version'
        }
        $server = [string]$request.host
        $port = [string]$request.port
        $login = [string]$request.user
        $keyHash = [string]$request.fingerprint
        if (!$server -or $server.Length -gt 253 -or $port -cnotmatch '\A[1-9][0-9]{0,4}\z' -or
            [int]$port -gt 65535 -or !$login -or $login -match '[\x00-\x1f\x7f]') { return 'invalid' }
        foreach ($label in $server.Split('.')) {
            if ($label -cnotmatch '\A[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?\z') { return 'invalid' }
        }
        $hostKey = ''
        if ($protocol -ceq 'sftp') {
            if ($keyHash -cnotmatch '\A(?:ssh-(?:ed25519|ed448|rsa|dss)|ecdsa-sha2-nistp(?:256|384|521)) [0-9]{1,5} [A-Za-z0-9+/]{43}=?\z') { return 'invalid' }
            $hostKey = ' -hostkey=' + $q + $keyHash + $q
            $wire = 2
        } else {
            if ($keyHash) { return 'invalid' }
            $wire = 5
        }
        try {
            Add-Type -AssemblyName System.Security
            $encrypted = [Convert]::FromBase64String([string]$request.secret)
            $context = @($protocol,$server,$port,$login,$parent,$keyHash) -join [char]10
            $entropy = [Text.Encoding]::UTF8.GetBytes($context)
        } catch { return 'secret' }
        $urlUser = ([Text.Encoding]::UTF8.GetBytes($login) | ForEach-Object { '%' + $_.ToString('X2') }) -join ''
        $url = $protocol + '://%GZ_URL_USER%@' + $server + ':' + $port + '/'
        $open = 'open ' + $q + $url + $q + $hostKey + ' -passwordsfromfiles -password=%GZ_LOGIN_PIPE%'
    } else {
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

        $open = 'open ' + $q + $aliasName + $q
    }

    # FSProtocol=2 disables SCP fallback. No implicit host-key acceptance.
    $start = @(
        'option batch abort'
        'option confirm off'
        'option failonnomatch on'
        'option reconnecttime 15'
        ($open + ' -timeout=30 -rawsettings FSProtocol=' + $wire)
    )
    # Existing directories make mkdir return an error. Keep those attempts
    # separate so cd and EVERY put below must succeed for a successful job.
    $prep = Invoke-Transfer ($start + @('option batch continue') + $mkdir + @('exit'))
    if ($prep -in @('timeout','secret')) { return $prep }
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
