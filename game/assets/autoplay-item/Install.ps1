# Adds the Auto Play 12H item to a client: its icons and its entry in items.dat.
# Safe to run more than once. Close the game first.
[CmdletBinding()]
param([string]$Client = (Join-Path $PSScriptRoot '..\..\..\Client'))

$ErrorActionPreference = 'Stop'
$Client = (Resolve-Path -LiteralPath $Client).Path
$table = Join-Path $Client 'game\items\items.dat'
$bags = Join-Path $Client 'image\Sinimage\Items\Premium'
$timers = Join-Path $Client 'game\images\items\premium'
foreach ($path in $table, $bags, $timers) {
    if (!(Test-Path -LiteralPath $path)) { throw "Not a complete client, missing $path" }
}

# CompressedItem in shared/item.h: 108 bytes, an ID of zero ends the table.
# The client does not read the last 128 bytes.
$size = 108
$bytes = [IO.File]::ReadAllBytes($table)
$end = -1; $source = -1; $present = $false
for ($at = 0; $at + $size -le $bytes.Length - 128; $at += $size) {
    $id = [BitConverter]::ToUInt32($bytes, $at)
    if ($id -eq 0) { $end = $at; break }
    if ($id -eq 0x080B1300) { $source = $at }   # Vampire Teeth 12H
    if ($id -eq 0x080B1E00) { $present = $true }
}
if ($present) {
    Write-Host 'items.dat already has Auto Play 12H.'
} else {
    if ($end -lt 0) { throw 'items.dat has no free entry.' }
    if ($source -lt 0) { throw 'Vampire Teeth 12H was not found in items.dat.' }
    $entry = New-Object byte[] $size
    [Array]::Copy($bytes, $source, $entry, 0, $size)
    function Set-Text([int]$Offset, [int]$Length, [string]$Text) {
        [Array]::Clear($entry, $Offset, $Length)
        $value = [Text.Encoding]::ASCII.GetBytes($Text)
        [Array]::Copy($value, 0, $entry, $Offset, $value.Length)
    }
    [BitConverter]::GetBytes([uint32]0x080B1E00).CopyTo($entry, 0)
    Set-Text 4 32 'Auto Play 12H'
    Set-Text 36 16 'BI130'
    Set-Text 80 16 'BI130'
    $backup = "$table.before-autoplay"
    if (!(Test-Path -LiteralPath $backup)) { Copy-Item -LiteralPath $table -Destination $backup }
    [Array]::Copy($entry, 0, $bytes, $end, $size)
    [IO.File]::WriteAllBytes($table, $bytes)
    Write-Host "Added Auto Play 12H to items.dat. Backup: $backup"
}

Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'itBI130.bmp') -Destination $bags -Force
foreach ($name in 'AutoPlay.png', 'AutoPlay_.png') {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $timers -Force
}
Write-Host "Copied the icons to $Client."
