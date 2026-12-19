#pragma once

//bx261219 Windows PowerShell 5.1 worker. Only this fixed program goes in argv.
// The local job has an encrypted token and a separate public site snapshot.
namespace SiteDeploy {
static const char githubScript[] = R"gzps(
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2
$jobDir = (Get-Location).ProviderPath
[IO.File]::WriteAllText([IO.Path]::Combine($jobDir,'started.txt'),'1')
$clock = [Diagnostics.Stopwatch]::StartNew()

function Read-Token($request) {
    $plain = $null
    try {
        Add-Type -AssemblyName System.Security
        $scope = @('github',$request.owner,$request.repo,$request.branch,$request.parent,$request.url) -join [char]10
        $entropy = [Text.Encoding]::UTF8.GetBytes($scope)
        $cipher = [Convert]::FromBase64String($request.secret)
        $plain = [Security.Cryptography.ProtectedData]::Unprotect($cipher,$entropy,'CurrentUser')
        $value = [Text.Encoding]::UTF8.GetString($plain)
        if ($value -cnotmatch '\A[A-Za-z0-9_-]{1,1024}\z') { throw 'secret' }
        return $value
    } catch { throw 'secret' }
    finally { if ($null -ne $plain) { [Array]::Clear($plain,0,$plain.Length) } }
}

function Invoke-GitHub($method,$path,$body=$null) {
    $remaining = 300000 - $clock.ElapsedMilliseconds
    if ($remaining -le 0) { throw 'timeout' }
    $cancel = [Threading.CancellationTokenSource]::new([int]$remaining)
    $message = [Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::new($method),('https://api.github.com' + $path))
    $response = $null
    try {
        if ($null -ne $body) {
            if ($path.EndsWith('/blobs')) {
                # Keep large binary assets out of the legacy JSON serializer.
                # The content is generated base64 and cannot contain JSON escapes.
                $json = ConvertTo-Json -InputObject @{encoding='base64';content='DATA'} -Compress
                $json = $json.Replace('DATA',$body.content)
            } else { $json = ConvertTo-Json -InputObject $body -Compress -Depth 6 }
            $message.Content = [Net.Http.StringContent]::new($json,[Text.Encoding]::UTF8,'application/json')
        }
        try {
            $response = $client.SendAsync($message,$cancel.Token).GetAwaiter().GetResult()
        } catch {
            if ($cancel.IsCancellationRequested -or $_.Exception.GetBaseException() -is [OperationCanceledException]) { throw 'timeout' }
            throw 'ghnetwork'
        }
        $code = [int]$response.StatusCode
        if (!$response.IsSuccessStatusCode) {
            $headers = $response.Headers
            if ($code -eq 401) { throw 'ghauth' }
            if ($code -eq 429 -or ($code -eq 403 -and ($headers.Contains('Retry-After') -or
                ($headers.Contains('X-RateLimit-Remaining') -and $headers.GetValues('X-RateLimit-Remaining') -contains '0')))) { throw 'ghlimit' }
            if ($code -ge 500) { throw 'ghnetwork' }
            if ($method -eq 'GET' -and $path.Contains('/git/ref/') -and $code -in 404,409) { throw 'ghref' }
            if ($code -eq 409) { throw 'ghconflict' }
            if ($code -eq 413) { throw 'ghfile' }
            if ($method -ne 'GET' -and $code -ge 400) { throw 'ghwrite' }
            if ($code -in 403,404 -or $code -lt 400) { throw 'ghaccess' }
            throw 'ghnetwork'
        }
        return (ConvertFrom-Json -InputObject ($response.Content.ReadAsStringAsync().GetAwaiter().GetResult()))
    } finally {
        if ($null -ne $response) { $response.Dispose() }
        $message.Dispose()
        $cancel.Dispose()
    }
}

function Read-Sha($value) {
    if ($value -isnot [string] -or $value -cnotmatch '\A[0-9a-f]{40}\z') { throw 'ghnetwork' }
    return $value
}

function Read-Head {
    $ref = Invoke-GitHub 'GET' ($git + '/ref/heads/' + $branch)
    if ($ref.ref -cne ('refs/heads/' + $branch) -or $ref.object.type -cne 'commit') { throw 'ghref' }
    return (Read-Sha $ref.object.sha)
}

function Get-SiteFiles($stage,$id) {
    # AppSite has already built the public package. Reject links and any
    # unexpected non-package paths before creating the first Git object.
    $public = '\A(zayapp_(index|deck)\.json|index\.html|rebuild_zayapp_index\.bat|' +
        'apng/.+\.a?png|font/.+(\.(otf|ttf|ttc)|-LICENSE\.txt)|image/.+\.(png|jpe?g|webp|bmp|gif)|' +
        'sound/.+\.(wav|mp3|ogg|flac)|widget/.+\.(zay|json))\z'
    $files = @{}
    $dirs = [Collections.Generic.Stack[IO.DirectoryInfo]]::new()
    $dirs.Push([IO.DirectoryInfo]::new($stage))
    while ($dirs.Count) {
        $dir = $dirs.Pop()
        if ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'ghfile' }
        foreach ($item in $dir.GetFileSystemInfos()) {
            if ($item.Name.StartsWith('.')) { continue }
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'ghfile' }
            if ($item -is [IO.DirectoryInfo]) { $dirs.Push($item); continue }
            $rel = $item.FullName.Substring($stage.Length + 1).Replace('\','/')
            if ($item.Length -gt 100MB -or $rel -notmatch $public) { throw 'ghfile' }
            $files.Add($rel,$item.FullName)
        }
    }
    if (!$files.ContainsKey('zayapp_index.json') -or !$files.ContainsKey('widget/' + $id + '.zay')) { throw 'ghfile' }
    return $files
}

function Publish-Site {
    $request = [IO.File]::ReadAllText([IO.Path]::Combine($jobDir,'request.json')) | ConvertFrom-Json
    $owner = [string]$request.owner
    $repo = [string]$request.repo
    $branch = [string]$request.branch
    $parent = [string]$request.parent
    if ($request.protocol -cne 'github' -or $request.test -isnot [bool] -or
        $owner -cnotmatch '\A[A-Za-z0-9][A-Za-z0-9-]{0,38}\z' -or $owner.EndsWith('-') -or $owner.Contains('--') -or
        $repo -cnotmatch '\A[A-Za-z0-9._-]{1,100}\z' -or $repo -in '.','..' -or
        $branch -cnotmatch '\A[A-Za-z0-9_][A-Za-z0-9._/-]{0,254}\z' -or $branch.Contains('..') -or
        $branch -cmatch '(^HEAD$|/\.|//|/$|\.lock(/|$)|\.(/|$))' -or !$parent.StartsWith('/') -or $parent.Contains('//') -or
        $parent -match '/\.|[\x00-\x1f\\]') { throw 'invalid' }

    Add-Type -AssemblyName System.Net.Http
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $handler = [Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $false
    $handler.UseCookies = $false
    $client = [Net.Http.HttpClient]::new($handler)
    try {
        $headers = $client.DefaultRequestHeaders
        $headers.Add('User-Agent','GenZay/0.7.5')
        $headers.Add('Accept','application/vnd.github+json')
        $headers.Add('X-GitHub-Api-Version','2026-03-10')
        $headers.Authorization = [Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer',(Read-Token $request))
        $name = $owner + '/' + $repo
        $git = '/repos/' + $name + '/git'
        # Public repositories also allow anonymous reads. Check the PAT itself.
        $user = Invoke-GitHub 'GET' '/user'
        if (!$user.login) { throw 'ghauth' }
        $repository = Invoke-GitHub 'GET' ('/repos/' + $name)
        if ($repository.full_name -ne $name -or $repository.archived) { throw 'ghaccess' }
        $head = Read-Head
        if ($request.test) { return 'tested' }

        $id = [string]$request.id
        $rev = [string]$request.rev
        if ($id -cnotmatch '\A[A-Za-z][A-Za-z0-9_]{0,47}\z' -or $rev -cnotmatch '\A(0|[1-9][0-9]{0,8})\z') { throw 'invalid' }
        $prefix = ($parent.TrimEnd('/') + '/' + $id + '/').Substring(1)
        try { $files = Get-SiteFiles ([IO.Path]::Combine($jobDir,'site')) $id } catch { throw 'ghfile' }
        $base = Invoke-GitHub 'GET' ($git + '/commits/' + $head)
        $root = Read-Sha $base.tree.sha
        $entries = foreach ($rel in $files.Keys) {
            try { $content = [Convert]::ToBase64String([IO.File]::ReadAllBytes($files[$rel])) } catch { throw 'ghfile' }
            $blob = Invoke-GitHub 'POST' ($git + '/blobs') @{encoding='base64'; content=$content}
            @{path=($prefix + $rel); type='blob'; mode='100644'; sha=(Read-Sha $blob.sha)}
        }
        # Overlay only these files, retaining siblings and files outside the site.
        $tree = Invoke-GitHub 'POST' ($git + '/trees') @{base_tree=$root; tree=@($entries)}
        $next = Read-Sha $tree.sha
        if ((Read-Head) -cne $head) { throw 'ghconflict' }
        if ($next -ceq $root) { return 'ok' }
        $commit = Invoke-GitHub 'POST' ($git + '/commits') @{
            message=('GenZay: publish ' + $id + ' R' + $rev); tree=$next; parents=@($head)
        }
        $sha = Read-Sha $commit.sha
        $updated = Invoke-GitHub 'PATCH' ($git + '/refs/heads/' + $branch) @{sha=$sha; force=$false}
        if ($updated.ref -cne ('refs/heads/' + $branch) -or $updated.object.sha -cne $sha) { throw 'ghconflict' }
        return 'ok'
    } finally { $client.Dispose() }
}

try { $status = Publish-Site }
catch {
    $status = $_.Exception.Message
    if ($status -cnotin @('ghauth','ghaccess','ghref','ghconflict','ghlimit','ghwrite','ghfile','timeout','secret','invalid')) {
        $status = 'ghnetwork'
    }
}
$marker = [IO.Path]::Combine($jobDir,'result.tmp')
[IO.File]::WriteAllText($marker,$status,[Text.Encoding]::ASCII)
[IO.File]::Move($marker,[IO.Path]::Combine($jobDir,'result.txt'))
)gzps";
} // namespace SiteDeploy
