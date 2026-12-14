# Assembles the playable Windows package, build\Kralle.zip, from the build outputs and the files
# in this repository. Run Build.cmd and Build.cmd engines first. See BUILD.md.
# Entries are written in a fixed order with one fixed timestamp, so that Windows PowerShell 5.1
# produces the same bytes on every run.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build\Kralle.zip'
$files = [ordered]@{
  'Launch-Kralle.cmd'                     = 'Launch-Kralle.cmd'
  'play/egdb.bin'                         = 'third_party\tal\data\egdb.bin'
  'play/Fairy.exe'                        = 'build\play\Fairy.exe'
  'play/Fairy-AUTHORS.txt'                = 'licenses\Fairy-AUTHORS.txt'
  'play/GPL-3.txt'                        = 'licenses\GPL-3.txt'
  'play/Kralle.exe'                       = 'build\play\Kralle.exe'
  'play/Kralle.png'                       = 'assets\Kralle.png'
  'play/Kralle-dialogue.txt'              = 'assets\Kralle-dialogue.txt'
  'play/LLVM-MinGW-LICENSE.txt'           = 'licenses\LLVM-MinGW-LICENSE.txt'
  'play/MinGW-w64-runtime-LICENSE.txt'    = 'licenses\MinGW-w64-runtime-LICENSE.txt'
  'play/nnue.bin'                         = 'third_party\tal\data\nnue.bin'
  'play/SOURCE-CODE.txt'                  = 'licenses\SOURCE-CODE.txt'
  'play/Stockfish.exe'                    = 'build\play\Stockfish.exe'
  'play/Stockfish-AUTHORS.txt'            = 'licenses\Stockfish-AUTHORS.txt'
  'play/Tal-LICENSE.txt'                  = 'third_party\tal\LICENSE'
  'play/Tal-NOTICE.txt'                   = 'third_party\tal\NOTICE'
  'play/Tal-THIRD-PARTY-NOTICES.txt'      = 'third_party\tal\THIRD-PARTY-NOTICES'
  'play/Translations.txt'                 = 'assets\Translations.txt'
  'play/winpthreads-LICENSE.txt'          = 'licenses\winpthreads-LICENSE.txt'
}
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
if (Test-Path $out) { Remove-Item -LiteralPath $out -Confirm:$false }
$fs = [System.IO.File]::Open($out, 'CreateNew')
$zip = New-Object System.IO.Compression.ZipArchive($fs, [System.IO.Compression.ZipArchiveMode]::Create)
$stamp = [DateTimeOffset]::new(2026, 12, 14, 0, 0, 0, [TimeSpan]::Zero)
foreach ($name in $files.Keys) {
  $bytes = [System.IO.File]::ReadAllBytes((Join-Path $root $files[$name]))
  $entry = $zip.CreateEntry($name, [System.IO.Compression.CompressionLevel]::Optimal)
  $entry.LastWriteTime = $stamp
  $stream = $entry.Open(); $stream.Write($bytes, 0, $bytes.Length); $stream.Dispose()
}
$zip.Dispose(); $fs.Dispose()
'{0}  {1} bytes  build\Kralle.zip' -f (Get-FileHash $out -Algorithm SHA256).Hash, (Get-Item $out).Length
