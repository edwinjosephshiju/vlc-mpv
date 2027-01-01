param(
    [string]$Version = "1.0.0",
    [switch]$SkipTest
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildExe    = Join-Path $ProjectRoot "build\vlc-mpv.exe"
$DistDir     = Join-Path $ProjectRoot "dist"
$AssetsDir   = Join-Path $PSScriptRoot "assets"
$OutDir      = Join-Path $PSScriptRoot "output"
$OutFile     = Join-Path $OutDir "vlc-mpv-$Version-win64.exe"
$MsysBin     = "C:\msys64\ucrt64\bin"
$QtPlugins   = "C:\msys64\ucrt64\share\qt5\plugins"
$LddExe      = "C:\msys64\usr\bin\ldd.exe"
$Makensis    = Join-Path $MsysBin "makensis.exe"
$IcoPath     = Join-Path $ProjectRoot "share\icons\vlc-mpv.ico"
$ConePng     = Join-Path $ProjectRoot "share\icons\256x256\vlc.png"

if (-not (Test-Path $BuildExe)) { throw "Missing $BuildExe. Build the project first." }
if (-not (Test-Path $Makensis)) { throw "Missing $Makensis. Install mingw-w64-ucrt-x86_64-nsis first." }

Write-Host "=== 1. Preparing clean dist directory ==="
if (Test-Path $DistDir) { Remove-Item -Recurse -Force $DistDir }
New-Item -ItemType Directory -Force -Path $DistDir, $AssetsDir, $OutDir, (Join-Path $DistDir "shaders") | Out-Null

Write-Host "=== 2. Copying vlc-mpv.exe and Qt5 plugins ==="
Copy-Item $BuildExe -Destination $DistDir -Force
$pluginMap = @{
    "platforms"    = @("qwindows.dll")
    "styles"       = @("qwindowsvistastyle.dll")
    "iconengines"  = @("qsvgicon.dll")
    "imageformats" = @("qgif.dll", "qico.dll", "qjpeg.dll", "qsvg.dll", "qwebp.dll")
}
$copiedPluginDlls = @()
foreach ($sub in $pluginMap.Keys) {
    $srcSub = Join-Path $QtPlugins $sub
    $dstSub = Join-Path $DistDir "plugins\$sub"
    New-Item -ItemType Directory -Force -Path $dstSub | Out-Null
    foreach ($dll in $pluginMap[$sub]) {
        $srcFile = Join-Path $srcSub $dll
        if (Test-Path $srcFile) {
            Copy-Item $srcFile -Destination $dstSub -Force
            $copiedPluginDlls += (Join-Path $dstSub $dll)
        }
    }
}

Write-Host "=== 3. Resolving all UCRT64 runtime DLL dependencies recursively ==="
$env:PATH = "$MsysBin;" + $env:PATH
$queue = [System.Collections.Generic.Queue[string]]::new()
$queue.Enqueue((Join-Path $DistDir "vlc-mpv.exe"))
foreach ($p in $copiedPluginDlls) { $queue.Enqueue($p) }

$seenDlls = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
while ($queue.Count -gt 0) {
    $target = $queue.Dequeue()
    $out = & $LddExe $target 2>$null
    foreach ($line in $out) {
        if ($line -match '=>\s+(/ucrt64/bin/[^\s]+\.dll)\s+\(') {
            $dllName = Split-Path -Leaf $Matches[1]
            if ($seenDlls.Add($dllName)) {
                $srcDll = Join-Path $MsysBin $dllName
                if (Test-Path $srcDll) {
                    Copy-Item $srcDll -Destination $DistDir -Force
                    $queue.Enqueue((Join-Path $DistDir $dllName))
                }
            }
        }
    }
}
Write-Host "Copied $($seenDlls.Count) UCRT64 runtime DLLs."

Write-Host "=== 4. Writing qt.conf, LICENSE.txt, and README.txt ==="
"[Paths]`r`nPlugins = plugins`r`n" | Set-Content -Path (Join-Path $DistDir "qt.conf") -Encoding Ascii -NoNewline

$licenseSrc = Join-Path $PSScriptRoot "LICENSE.txt"
$vlcCopying = Join-Path (Split-Path -Parent $ProjectRoot) "vlc-3.x\COPYING"
if (-not (Test-Path $licenseSrc) -and (Test-Path $vlcCopying)) {
    Copy-Item $vlcCopying -Destination $licenseSrc -Force
}
if (Test-Path $licenseSrc) { Copy-Item $licenseSrc -Destination (Join-Path $DistDir "LICENSE.txt") -Force }
Copy-Item (Join-Path $PSScriptRoot "README.txt") -Destination (Join-Path $DistDir "README.txt") -Force

Write-Host "=== 5. Generating branded MUI2 bitmaps (sidebar.bmp & header.bmp) ==="
Add-Type -AssemblyName System.Drawing

# Sidebar: 164 x 314 (24-bit BMP)
$sb = New-Object System.Drawing.Bitmap(164, 314, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$gs = [System.Drawing.Graphics]::FromImage($sb)
$gs.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
$gs.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$rectS = New-Object System.Drawing.Rectangle(0, 0, 164, 314)
$gradS = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rectS, [System.Drawing.Color]::FromArgb(46, 12, 52), [System.Drawing.Color]::FromArgb(18, 8, 22), 90)
$gs.FillRectangle($gradS, $rectS)
if (Test-Path $ConePng) {
    $cone = [System.Drawing.Image]::FromFile($ConePng)
    $gs.DrawImage($cone, 22, 65, 120, 120)
    $cone.Dispose()
}
$fontTitle = New-Object System.Drawing.Font("Segoe UI", 12, [System.Drawing.FontStyle]::Bold)
$fontSub   = New-Object System.Drawing.Font("Segoe UI", 8, [System.Drawing.FontStyle]::Regular)
$sfCenter  = New-Object System.Drawing.StringFormat
$sfCenter.Alignment = [System.Drawing.StringAlignment]::Center
$gs.DrawString("mpv for VideoLAN", $fontTitle, [System.Drawing.Brushes]::White, [System.Drawing.RectangleF]::new(6, 200, 152, 32), $sfCenter)
$gs.DrawString("VLC 3.x UI + libmpv`nVersion $Version", $fontSub, (New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(200, 175, 210))), [System.Drawing.RectangleF]::new(6, 232, 152, 42), $sfCenter)
$gradS.Dispose(); $fontTitle.Dispose(); $fontSub.Dispose(); $sfCenter.Dispose(); $gs.Dispose()
$sb.Save((Join-Path $AssetsDir "sidebar.bmp"), [System.Drawing.Imaging.ImageFormat]::Bmp)
$sb.Dispose()

# Header: 150 x 57 (24-bit BMP)
$hb = New-Object System.Drawing.Bitmap(150, 57, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$gh = [System.Drawing.Graphics]::FromImage($hb)
$gh.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
$gh.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$gh.Clear([System.Drawing.Color]::White)
$stripe = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(87, 11, 87))
$gh.FillRectangle($stripe, 0, 54, 150, 3)
if (Test-Path $ConePng) {
    $cone = [System.Drawing.Image]::FromFile($ConePng)
    $gh.DrawImage($cone, 96, 4, 46, 46)
    $cone.Dispose()
}
$stripe.Dispose(); $gh.Dispose()
$hb.Save((Join-Path $AssetsDir "header.bmp"), [System.Drawing.Imaging.ImageFormat]::Bmp)
$hb.Dispose()

if (-not $SkipTest) {
    Write-Host "=== 6. Smoke-testing standalone dist\vlc-mpv.exe WITHOUT MSYS2 on PATH ==="
    $origPath = $env:PATH
    $origQt   = $env:QT_PLUGIN_PATH
    try {
        $env:PATH = "C:\Windows\System32;C:\Windows"
        Remove-Item Env:QT_PLUGIN_PATH -ErrorAction SilentlyContinue
        $p = Start-Process -FilePath (Join-Path $DistDir "vlc-mpv.exe") -PassThru
        Start-Sleep -Seconds 3
        if ($p.HasExited) { throw "Standalone vlc-mpv.exe exited prematurely with code $($p.ExitCode)!" }
        Write-Host "Standalone OK: PID=$($p.Id) Title='$($p.MainWindowTitle)'"
        $null = $p.CloseMainWindow()
        Start-Sleep -Seconds 2
        if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
    } finally {
        $env:PATH = $origPath
        if ($origQt) { $env:QT_PLUGIN_PATH = $origQt }
    }
}

Write-Host "=== 7. Compiling NSIS installer ==="
& $Makensis /DPRODUCT_VERSION="$Version" /DDIST_DIR="$DistDir" /DOUT_FILE="$OutFile" (Join-Path $PSScriptRoot "vlc-mpv.nsi")
if ($LASTEXITCODE -ne 0) { throw "makensis failed with exit code $LASTEXITCODE" }

$distMB = [math]::Round(((Get-ChildItem $DistDir -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1)
$instInfo = Get-Item $OutFile
$instMB = [math]::Round(($instInfo.Length / 1MB), 1)
Write-Host "=== DONE ==="
Write-Host "Standalone bundle: $DistDir ($distMB MB)"
Write-Host "Installer:         $($instInfo.FullName) ($instMB MB)"
