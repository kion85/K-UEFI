# Asks how many GB the AuroraOS virtual disk should have and grows (never shrinks) the image.
param([string]$Path, [string]$Gb = "", [string]$Direct = "")
$ErrorActionPreference = "Stop"
$GiB = 1GB
$exists = Test-Path -LiteralPath $Path -PathType Leaf
$cur = 0
if ($exists) { $cur = [math]::Floor((Get-Item -LiteralPath $Path).Length / $GiB) }
$req = $Gb
if ([string]::IsNullOrWhiteSpace($req)) {
  if ($exists) {
    $req = Read-Host "AuroraOS disk size in GB (currently $cur GB, Enter = keep)"
  } elseif ($Direct -ne "1") {
    $req = Read-Host "AuroraOS disk not found. Size of a new empty disk in GB (Enter = 4)"
    if ([string]::IsNullOrWhiteSpace($req)) { $req = "4" }
  }
}
if ([string]::IsNullOrWhiteSpace($req)) { exit 0 }
$req = $req.Trim()
if ($req -notmatch '^\d+$') { Write-Host "Not a whole number of GB: disk size left unchanged."; exit 0 }
if ([int64]$req -lt 1) { exit 0 }
$want = [int64]$req * $GiB
if (-not $exists) {
  New-Item -ItemType Directory -Force -Path (Split-Path -Parent $Path) | Out-Null
  $f = [IO.File]::Create($Path); $f.SetLength($want); $f.Close()
  Write-Host "Created an empty $req GB disk: $Path (enough for K-UEFI, AuroraOS needs its real image)."
  exit 0
}
$have = (Get-Item -LiteralPath $Path).Length
if ($want -gt $have) {
  $free = (Get-Item -LiteralPath $Path).PSDrive.Free
  if ($free -and (($want - $have) -gt $free)) {
    Write-Host "Not enough free disk space to grow the image to $req GB. Disk size left unchanged."
    exit 0
  }
  $f = [IO.File]::Open($Path, 'Open', 'Write')
  try { $f.SetLength($want) } finally { $f.Close() }
  Write-Host "Disk grown from $cur GB to $req GB."
  Write-Host "The filesystem inside is still $cur GB. To use the new space run this once inside AuroraOS: resize2fs /dev/vda"
} elseif ($want -lt $have) {
  Write-Host "Shrinking is not supported because it would destroy data. Keeping $cur GB."
}
