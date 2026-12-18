param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string] $Path
)

$resolvedPath = (Resolve-Path -LiteralPath $Path).Path
$stream = [System.IO.File]::OpenRead($resolvedPath)
try {
    $reader = [System.IO.BinaryReader]::new($stream)
    if ($reader.ReadUInt16() -ne 0x5a4d) {
        throw 'File does not have an MZ header.'
    }

    $stream.Position = 0x3c
    $peOffset = $reader.ReadInt32()
    if ($peOffset -lt 0 -or $peOffset -gt ($stream.Length - 26)) {
        throw 'PE header offset is outside the file.'
    }

    $stream.Position = $peOffset
    if ($reader.ReadUInt32() -ne 0x00004550) {
        throw 'File does not have a PE signature.'
    }

    $machine = $reader.ReadUInt16()
    $stream.Position += 18
    $optionalHeader = $stream.Position
    $magic = $reader.ReadUInt16()
    if ($magic -ne 0x10b) {
        throw ('Expected a PE32 image; optional header magic was 0x{0:x}.' -f $magic)
    }

    $stream.Position = $optionalHeader + 28
    $imageBase = $reader.ReadUInt32()
    $stream.Position = $optionalHeader + 56
    $imageSize = $reader.ReadUInt32()
} finally {
    $stream.Dispose()
}

$sha256 = (Get-FileHash -LiteralPath $resolvedPath -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Output '[executable]'
Write-Output ('machine={0:x4}' -f $machine)
Write-Output ('image_base={0:x8}' -f $imageBase)
Write-Output ('image_size={0:x8}' -f $imageSize)
Write-Output ('sha256={0}' -f $sha256)
