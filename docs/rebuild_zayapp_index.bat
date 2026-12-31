@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem ZayApp WASM docs root: index main/ and public AppSite assets.
rem Usage: rebuild_zayapp_index.bat [--no-pause]
set "ZAYAPP_INDEX_SELF=%~f0"
set "ZAYAPP_INDEX_ROOT=%~dp0"
set "ZAYAPP_INDEX_NO_PAUSE="
if /i "%~1"=="--no-pause" set "ZAYAPP_INDEX_NO_PAUSE=1"

"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; try { $source=[IO.File]::ReadAllText($env:ZAYAPP_INDEX_SELF); $marker='#==ZAYAPP_INDEX_POWERSHELL=='; $offset=$source.LastIndexOf($marker, [StringComparison]::Ordinal); if ($offset -lt 0) { throw 'Embedded PowerShell script was not found.' }; & ([ScriptBlock]::Create($source.Substring($offset + $marker.Length))) } catch { [Console]::Error.WriteLine(('[ERROR] ' + $_.Exception.Message)); exit 1 }"
set "ZAYAPP_INDEX_EXIT=%ERRORLEVEL%"
if not "%ZAYAPP_INDEX_EXIT%"=="0" echo [ERROR] zayapp_index.json was not rebuilt.
if not defined ZAYAPP_INDEX_NO_PAUSE pause
exit /b %ZAYAPP_INDEX_EXIT%

#==ZAYAPP_INDEX_POWERSHELL==
# Requires Windows PowerShell 5.1. No separate PS1 or other dependency is needed.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0
$temporaryPath = $null
$exitCode = 1

try {
    $root = [IO.Path]::GetFullPath($env:ZAYAPP_INDEX_ROOT)
    $rootInfo = [IO.DirectoryInfo]::new($root)
    if (-not $rootInfo.Exists) {
        throw ('The BAT folder does not exist: ' + $root)
    }

    $rootPrefix = $rootInfo.FullName
    $separator = [string][IO.Path]::DirectorySeparatorChar
    if (-not $rootPrefix.EndsWith($separator, [StringComparison]::Ordinal)) {
        $rootPrefix += $separator
    }

    $targetPath = [IO.Path]::Combine($root, 'zayapp_index.json')
    $invariant = [Globalization.CultureInfo]::InvariantCulture
    $reparsePoint = [IO.FileAttributes]::ReparsePoint
    $pending = [Collections.Generic.Stack[IO.DirectoryInfo]]::new()
    $byPath = [Collections.Generic.SortedDictionary[string,object]]::new([StringComparer]::Ordinal)
    $folderCount = 0
    $skippedLinks = 0
    $skippedDotFolders = 0
    $skippedIndexRoots = 0
    $indexBuilderName = 'rebuild_zayapp_index.bat'

    # Include the runtime assets as well as the five AppSite folders.
    $publicDirs = @('main', 'apng', 'font', 'image', 'sound', 'widget')
    foreach ($folder in $rootInfo.GetDirectories()) {
        if ($publicDirs -cnotcontains $folder.Name) { continue }
        if (($folder.Attributes -band $reparsePoint) -ne 0) {
            $skippedLinks++
            continue
        }
        # Skip dot-prefixed folders and independent index roots entirely.
        if ($folder.Name.StartsWith('.', [StringComparison]::Ordinal)) {
            $skippedDotFolders++
            continue
        }
        if ([IO.File]::Exists([IO.Path]::Combine($folder.FullName, $indexBuilderName))) {
            $skippedIndexRoots++
            continue
        }
        $pending.Push($folder)
        $folderCount++
    }

    [Console]::WriteLine(('Scanning {0} folder(s) in: {1}' -f $folderCount, $root))

    while ($pending.Count -gt 0) {
        $directory = $pending.Pop()
        foreach ($item in $directory.GetFileSystemInfos()) {
            if ($item.Name.StartsWith('.', [StringComparison]::Ordinal)) { continue }
            $item.Refresh()
            if (-not $item.Exists) {
                throw ('An item disappeared during the scan: ' + $item.FullName)
            }
            # Do not follow links or junctions outside the asset tree or in loops.
            if (($item.Attributes -band $reparsePoint) -ne 0) {
                $skippedLinks++
                continue
            }
            if ($item -is [IO.DirectoryInfo]) {
                # Apply the same exclusions at every directory depth.
                if ($item.Name.StartsWith('.', [StringComparison]::Ordinal)) {
                    $skippedDotFolders++
                    continue
                }
                if ([IO.File]::Exists([IO.Path]::Combine($item.FullName, $indexBuilderName))) {
                    $skippedIndexRoots++
                    continue
                }
                $pending.Push($item)
                continue
            }

            $relativePath = $item.FullName.Substring($rootPrefix.Length).Replace('\', '/')
            $byPath.Add($relativePath, [ordered]@{
                atime = $item.LastAccessTimeUtc.ToFileTimeUtc().ToString($invariant)
                ctime = $item.CreationTimeUtc.ToFileTimeUtc().ToString($invariant)
                mtime = $item.LastWriteTimeUtc.ToFileTimeUtc().ToString($invariant)
                path  = $relativePath
                size  = $item.Length.ToString($invariant)
            })
        }
    }

    # Check the scanned entries before touching the last working manifest.
    if ($byPath.Count -eq 0) {
        throw 'No assets found. The previous index was not changed.'
    }
    if ([IO.File]::Exists([IO.Path]::Combine($root, 'zayapp.wasm')) -or
        [IO.Directory]::Exists([IO.Path]::Combine($root, 'main'))) {
        foreach ($path in @('main/widget/main.zay', 'main/widget/main.json')) {
            if (-not $byPath.ContainsKey($path) -or $byPath[$path].size -eq '0') {
                throw ('Missing or empty WASM runtime asset: ' + $path)
            }
        }
    }

    # Keep the list an array even with one file. Paths use ordinal sorting.
    $entries = [Collections.Generic.List[object]]::new()
    foreach ($entry in $byPath.Values) {
        $entries.Add($entry)
    }
    $document = [ordered]@{
        list = $entries.ToArray()
        version = 'zayapp_index_v1'
    }
    $json = ConvertTo-Json -InputObject $document -Depth 4

    # Write completely before replacing the old index; leave it intact on failure.
    $temporaryPath = [IO.Path]::Combine($root, ('.zayapp_index.' + [Guid]::NewGuid().ToString('N') + '.tmp'))
    $encoding = [Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText($temporaryPath, ($json + [Environment]::NewLine), $encoding)

    if ([IO.File]::Exists($targetPath)) {
        if (([IO.File]::GetAttributes($targetPath) -band $reparsePoint) -ne 0) {
            throw 'The output index is a link. Use a regular zayapp_index.json file.'
        }
        [IO.File]::Replace($temporaryPath, $targetPath, [System.Management.Automation.Language.NullString]::Value)
    }
    else {
        [IO.File]::Move($temporaryPath, $targetPath)
    }
    $temporaryPath = $null
    $exitCode = 0

    [Console]::WriteLine(('OK: {0} folder(s), {1} file(s).' -f $folderCount, $entries.Count))
    [Console]::WriteLine(('Written: ' + $targetPath))
    if ($skippedLinks -gt 0) {
        [Console]::WriteLine(('Skipped {0} symbolic link / junction item(s).' -f $skippedLinks))
    }
    if ($skippedDotFolders -gt 0) {
        [Console]::WriteLine(('Skipped {0} dot-prefixed folder(s).' -f $skippedDotFolders))
    }
    if ($skippedIndexRoots -gt 0) {
        [Console]::WriteLine(('Skipped {0} independent index root(s).' -f $skippedIndexRoots))
    }
}
catch {
    [Console]::Error.WriteLine(('[ERROR] ' + $_.Exception.Message))
}
finally {
    if ($temporaryPath -and [IO.File]::Exists($temporaryPath)) {
        try {
            [IO.File]::Delete($temporaryPath)
        }
        catch {
            [Console]::Error.WriteLine(('[WARNING] Could not remove temporary file: ' + $temporaryPath))
        }
    }
}

exit $exitCode
