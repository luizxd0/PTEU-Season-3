# Adds the Premium Store to a client: its images and the 12, 24 and 48 hour versions of the timed
# items, which are entries in items.dat with a bag icon. Safe to run more than once. Close the game first.
[CmdletBinding()]
param([string]$Client)

$ErrorActionPreference = 'Stop'
if (!$Client) { $Client = Join-Path $PSScriptRoot '..\..\..\Client' }
$Client = (Resolve-Path -LiteralPath $Client).Path
$shop = Join-Path $Client 'game\images\coinshop'
$armor = Join-Path $Client 'image\Sinimage\Items\Defense'
$bags = Join-Path $Client 'image\Sinimage\Items\Premium'
$table = Join-Path $Client 'game\items\items.dat'
foreach ($path in $shop, $armor, $bags, $table) {
    if (!(Test-Path -LiteralPath $path)) { throw "Not a complete client, missing $path" }
}

# ID, code, name, and the ID and code of the item to copy. Keep in step with shared/item.h.
$items = @(
    @(0x080B1F00, 'BI701', 'EXP Potion 12H', 0x080B0D00, 'BI113'),
    @(0x080B2000, 'BI702', 'Third Eye 12H', 0x080B0C00, 'BI112'),
    @(0x080B2100, 'BI703', 'Vampire Teeth 24H', 0x080B1300, 'BI119'),
    @(0x080B2200, 'BI704', 'Vampire Teeth 48H', 0x080B1300, 'BI119'),
    @(0x080B2300, 'BI705', 'Mana Aura 24H', 0x080B1500, 'BI121'),
    @(0x080B2400, 'BI706', 'Mana Aura 48H', 0x080B1500, 'BI121'),
    @(0x080B2500, 'BI707', 'MP Down 24H', 0x080B1C00, 'BI128'),
    @(0x080B2600, 'BI708', 'MP Down 48H', 0x080B1C00, 'BI128'),
    @(0x080B2700, 'BI709', 'SP Down 24H', 0x080B1D00, 'BI129'),
    @(0x080B2800, 'BI710', 'SP Down 48H', 0x080B1D00, 'BI129'),
    @(0x080B2900, 'BI711', 'Auto Play 24H', 0x080B1E00, 'BI130'),
    @(0x080B3000, 'BI712', 'Auto Play 48H', 0x080B1E00, 'BI130'),
    @(0x080B3100, 'BI713', 'Gravity Stone 12H', 0x080B6400, 'BI184'),
    @(0x080B3200, 'BI714', 'Gravity Stone 24H', 0x080B6400, 'BI184'),
    @(0x080B3300, 'BI715', 'Gravity Stone 48H', 0x080B6400, 'BI184')
)

# CompressedItem in shared/item.h: 108 bytes, an ID of zero ends the table.
# The client does not read the last 128 bytes.
$size = 108
$bytes = [IO.File]::ReadAllBytes($table)
$found = @{}
$end = 0
while ($end + $size -le $bytes.Length - 128) {
    $id = [BitConverter]::ToUInt32($bytes, $end)
    if ($id -eq 0) { break }
    $found[$id] = $end
    $end += $size
}

$missing = @($items | Where-Object { !$found.ContainsKey([uint32]$_[0]) })
if ($end + $size * $missing.Count -gt $bytes.Length - 128) { throw 'items.dat has not enough free entries.' }
foreach ($item in $missing) {
    if (!$found.ContainsKey([uint32]$item[3])) {
        throw "$($item[4]) was not found in items.dat. For BI130, run game\assets\autoplay-item\Install.ps1 first."
    }
}

foreach ($item in $missing) {
    [Array]::Copy($bytes, $found[[uint32]$item[3]], $bytes, $end, $size)
    [BitConverter]::GetBytes([uint32]$item[0]).CopyTo($bytes, $end)
    foreach ($text in @(4, 32, $item[2]), @(36, 16, $item[1]), @(80, 16, $item[1])) {
        [Array]::Clear($bytes, $end + $text[0], $text[1])
        $value = [Text.Encoding]::ASCII.GetBytes($text[2])
        [Array]::Copy($value, 0, $bytes, $end + $text[0], $value.Length)
    }
    $end += $size
}
foreach ($item in $items) {
    Copy-Item -LiteralPath (Join-Path $bags "it$($item[4]).bmp") -Destination (Join-Path $bags "it$($item[1]).bmp") -Force
}
if ($missing.Count) {
    $backup = "$table.before-store-hours"
    if (!(Test-Path -LiteralPath $backup)) { Copy-Item -LiteralPath $table -Destination $backup }
    [IO.File]::WriteAllBytes($table, $bytes)
    Write-Host "Added $($missing.Count) items to items.dat. Backup: $backup"
} else {
    Write-Host 'items.dat already has the items.'
}

Copy-Item -Path (Join-Path $PSScriptRoot 'tabs\*.png') -Destination (Join-Path $shop 'tabs') -Force
foreach ($name in 'men', 'women', 'unisex') {
    Copy-Item -Path (Join-Path $PSScriptRoot "categories\$name*.png") -Destination (Join-Path $shop 'categories') -Force
}
Copy-Item -Path (Join-Path $PSScriptRoot 'pack_buffs.png') -Destination $shop -Force
Copy-Item -Path (Join-Path $PSScriptRoot 'hours*.png') -Destination $shop -Force
$icon = Join-Path $armor 'itda150.bmp'
if (!(Test-Path -LiteralPath $icon)) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'itda150.bmp') -Destination $icon }
Write-Host "Copied the Premium Store images to $Client."
