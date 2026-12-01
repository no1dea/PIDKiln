# Copy authorable UI from web/ into the LittleFS image (data/) and gzip it.
# Edit files under web/. data/ is what PlatformIO flashes; commit those outputs
# so a flash does not depend on this script.
# Large libs (uPlot): web/vendor/ is the uncompressed source; data/ keeps only *.gz.
# Curve editor: edit web/js/program_editor.src.js; terser writes data/js/program_editor.js.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Compress-GzipFile {
  param(
    [Parameter(Mandatory = $true)][string]$Path,
    [switch]$RemoveSource
  )
  if (-not (Test-Path $Path)) {
    Write-Warning "Skip missing: $Path"
    return $null
  }
  $out = "$Path.gz"
  $bytes = [System.IO.File]::ReadAllBytes((Resolve-Path $Path))
  $fs = [System.IO.File]::Create($out)
  try {
    $gz = New-Object System.IO.Compression.GZipStream($fs, [System.IO.Compression.CompressionLevel]::Optimal)
    try {
      $gz.Write($bytes, 0, $bytes.Length)
    } finally {
      $gz.Dispose()
    }
  } finally {
    $fs.Dispose()
  }
  $srcLen = $bytes.Length
  $dstLen = (Get-Item $out).Length
  Write-Host ("{0}  {1} -> {2} bytes ({3:P0})" -f $out, $srcLen, $dstLen, ($dstLen / [math]::Max($srcLen, 1)))
  if ($RemoveSource) {
    Remove-Item $Path -Force
    Write-Host "  removed uncompressed source (LittleFS keeps .gz only)"
  }
  return $out
}

function Copy-WebFile {
  param(
    [Parameter(Mandatory = $true)][string]$Relative
  )
  $from = Join-Path $root (Join-Path "web" $Relative)
  $to = Join-Path $root (Join-Path "data" $Relative)
  if (-not (Test-Path $from)) {
    throw "Missing web source: $Relative"
  }
  $destDir = Split-Path -Parent $to
  if (-not (Test-Path $destDir)) {
    New-Item -ItemType Directory -Force -Path $destDir | Out-Null
  }
  Copy-Item $from $to -Force
  Write-Host "copied $Relative"
}

$html = @(
  "index.html",
  "about.html",
  "debug_board.html",
  "delete.html",
  "flash_firmware.html",
  "preferences.html",
  "program_edit.html",
  "run_view.html",
  "programs\index.html",
  "runs\index.html"
)

$authoredCss = @(
  "css\main.css",
  "css\nav.css"
)

$authoredJs = @(
  "js\nav.js",
  "js\programs.js",
  "js\runs.js",
  "js\run_view.js",
  "js\json.js",
  "js\chart.js"
)

Write-Host "Copying web/ into data/ ..."
foreach ($rel in ($html + $authoredCss + $authoredJs)) {
  Copy-WebFile -Relative $rel
}

$editorSrc = Join-Path $root "web\js\program_editor.src.js"
$editorJs = Join-Path $root "data\js\program_editor.js"
if (Test-Path $editorSrc) {
  Write-Host "Minifying web/js/program_editor.src.js -> data/js/program_editor.js ..."
  $nmTerser = Join-Path $root "node_modules\terser\bin\terser"
  if (-not (Test-Path $nmTerser)) {
    Write-Host "Installing pinned terser from package.json ..."
    Push-Location $root
    try { npm install --no-fund --no-audit } finally { Pop-Location }
  }
  if (Test-Path $nmTerser) {
    node $nmTerser $editorSrc -c -m -o $editorJs
  } else {
    npx --no-install terser $editorSrc -c -m -o $editorJs
  }
  if ($LASTEXITCODE -ne 0) { throw "terser failed for program_editor" }
}

# Author source must not ship on the device.
$shippedEditorSrc = Join-Path $root "data\js\program_editor.src.js"
if (Test-Path $shippedEditorSrc) {
  Remove-Item $shippedEditorSrc -Force
  Write-Host "Removed data/js/program_editor.src.js (edit web/js/program_editor.src.js)"
}

$uplotJs = Join-Path $root "web\vendor\uPlot.iife.min.js"
$uplotCss = Join-Path $root "web\vendor\uPlot.min.css"
if (Test-Path $uplotJs) {
  Copy-Item $uplotJs (Join-Path $root "data\js\uPlot.iife.min.js") -Force
}
if (Test-Path $uplotCss) {
  Copy-Item $uplotCss (Join-Path $root "data\css\uPlot.min.css") -Force
}

$keepBoth = @(
  "data\css\main.css",
  "data\css\nav.css",
  "data\js\nav.js",
  "data\js\programs.js",
  "data\js\runs.js",
  "data\js\run_view.js",
  "data\js\json.js",
  "data\js\chart.js",
  "data\js\program_editor.js"
)

# Large libs: gzip then delete plain so send()/serveStatic serve Content-Encoding: gzip
$largeLibsOnlyGz = @(
  "data\js\uPlot.iife.min.js",
  "data\css\uPlot.min.css"
)

Write-Host "Compressing assets (keep plain + .gz)..."
foreach ($rel in $keepBoth) {
  Compress-GzipFile -Path (Join-Path $root $rel) | Out-Null
}

Write-Host "Compressing large JS/CSS libs (.gz only on LittleFS)..."
foreach ($rel in $largeLibsOnlyGz) {
  Compress-GzipFile -Path (Join-Path $root $rel) -RemoveSource | Out-Null
}

# Remove obsolete Chart.js / jQuery blobs if still present
$obsolete = @(
  "data\js\jquery-3.7.1.min.js",
  "data\js\jquery-3.7.1.min.js.gz",
  "data\js\Chart.2.9.4.bundle.min.js",
  "data\js\Chart.2.9.4.bundle.min.js.gz",
  "data\js\chartjs-datasource.min.js",
  "data\js\chartjs-datasource.min.js.gz"
)
foreach ($rel in $obsolete) {
  $p = Join-Path $root $rel
  if (Test-Path $p) {
    Remove-Item $p -Force
    Write-Host "Removed obsolete $rel"
  }
}

Write-Host "Done."
